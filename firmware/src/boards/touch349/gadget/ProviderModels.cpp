#include "ProviderModels.h"
#include <cstring>
#include <cstdio>
#include <cctype>
#include <cmath>
#include <memory>
#include <ArduinoJson.h>
namespace providers {
namespace {
class JsonBudget final:public ArduinoJson::Allocator {
 struct alignas(max_align_t) Header{size_t size;};size_t used=0;
public:
 void *allocate(size_t n)override{if(n>98304-used)return nullptr;auto*p=static_cast<Header*>(malloc(sizeof(Header)+n));if(!p)return nullptr;p->size=n;used+=n;return p+1;}
 void deallocate(void*p)override{if(!p)return;auto*h=static_cast<Header*>(p)-1;used-=h->size;free(h);}
 void *reallocate(void*p,size_t n)override{if(!p)return allocate(n);auto*h=static_cast<Header*>(p)-1;size_t old=h->size;if(n>98304-(used-old))return nullptr;auto*q=static_cast<Header*>(realloc(h,sizeof(Header)+n));if(!q)return nullptr;q->size=n;used=used-old+n;return q+1;}
};
template<size_t N> void copy(char (&dst)[N],const char *src){snprintf(dst,N,"%s",src?src:"");}
void status(Snapshot &s,const char *v){copy(s.status,v);}
bool decode(JsonDocument &doc,const Response&r,Snapshot&s){
 if(r.body.size()>BODY_LIMIT){status(s,"Response too large");return false;}
 if(deserializeJson(doc,r.body,DeserializationOption::NestingLimit(12))||!doc.is<JsonObject>()){status(s,"Malformed provider response");return false;}return true;
}
std::string escape(const char*s){const char*h="0123456789ABCDEF";std::string out;for(;*s;++s){unsigned char c=*s;if(isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~')out+=char(c);else{out+='%';out+=h[c>>4];out+=h[c&15];}}return out;}
constexpr int REFRESH_FAILED=-1000; // Keep the refresh endpoint's precise error in the snapshot.
bool httpError(const Response&r,Snapshot&s){if(r.code==REFRESH_FAILED)return true;if(r.code>=200&&r.code<300)return false;
 if(r.code==401)status(s,"Reconnect credentials (401)");else if(r.code==403)status(s,s.service==Service::Spotify?"403: Premium / scope / reconnect":"403: Alpaca credentials / data access");else if(r.code==429){status(s,"Rate limited - Retry-After");s.retryAfter=r.retryAfter?r.retryAfter:60;}else if(r.code<0)status(s,"Network / TLS / timeout failure");else status(s,"Provider request failed");return true;}
}
bool Engine::refresh(Job &job,Snapshot &out){
 auto c=std::unique_ptr<integrations::SpotifyConfig>(new(std::nothrow) integrations::SpotifyConfig{});
 if(!c){status(out,"Worker memory unavailable");return false;}
 if(!env.spotify(*c)||c->revision!=job.revision){status(out,"Setup Spotify in web settings");return false;}
 Request r;r.host="accounts.spotify.com";r.path="/api/token";r.method="POST";r.headers={{"Content-Type","application/x-www-form-urlencoded"}};
 r.body="grant_type=refresh_token&client_id="+escape(c->client_id)+"&refresh_token="+escape(c->refresh_token);
 if(!env.current(job))return false;
 r.permitted=[this,job](){return env.current(job);};
 auto response=transport.send(r);if(!env.current(job))return false;
 if(httpError(response,out)){if(response.code==429)spotifyRetry=env.monotonicMs()+uint64_t(out.retryAfter)*1000;return false;}
 JsonBudget budget;JsonDocument doc(&budget);if(!decode(doc,response,out))return false;
 const char*token=doc["access_token"]|"";int seconds=doc["expires_in"]|0;
 if(!*token||strlen(token)>2048||seconds<1||seconds>86400){status(out,"Invalid token response / expiry");return false;}
 for(const char*p=token;*p;++p){unsigned char ch=*p;if(!isalnum(ch)&&!strchr("-._~+/=",ch)){status(out,"Invalid bearer token");return false;}}
 if(!doc["refresh_token"].isNull()){
  const char*rotated=doc["refresh_token"]|"";
  std::string originalClient=c->client_id;
  if(!*rotated||strlen(rotated)>2048||!env.current(job)||!env.rotate(rotated,job.revision)){status(out,"Credentials changed - reconnect");return false;}
  if(!env.spotify(*c)||strcmp(c->refresh_token,rotated)||originalClient!=c->client_id){access.clear();return false;}job.revision=c->revision;out.revision=job.revision;
 }
 if(!env.current(job))return false;
 access=token;tokenRevision=job.revision;expires=env.monotonicMs()+uint64_t(seconds)*1000;return true;
}
Response Engine::request(Job &job,Request &r,Snapshot &out){
 if(!env.current(job))return {};
 r.headers.insert(r.headers.begin(),{"Authorization","Bearer "+access});
 r.permitted=[this,job](){return env.current(job);};
 Response response=transport.send(r);if(!env.current(job))return {};
 if(response.code==401){access.clear();if(!refresh(job,out))return {REFRESH_FAILED,"",0};if(!env.current(job))return {};r.headers[0].second="Bearer "+access;r.permitted=[this,job](){return env.current(job);};response=transport.send(r);}
 if(response.code==429){out.retryAfter=response.retryAfter?response.retryAfter:60;spotifyRetry=env.monotonicMs()+uint64_t(out.retryAfter)*1000;}
 if(response.code==401)access.clear();return response;
}
bool Engine::execute(Job job,Snapshot &out) {
 out=Snapshot{};out.service=job.service;out.generation=job.generation;out.revision=job.revision;
 if(!env.current(job))return false;
 if(job.service==Service::Spotify){
  if(env.monotonicMs()<spotifyRetry){status(out,"Rate limited - waiting");return true;}
  if(access.empty()||tokenRevision!=job.revision||env.monotonicMs()>=expires){access.clear();if(!refresh(job,out))return env.current(job);}
  Request r;r.host="api.spotify.com";r.path="/v1/me/player";
  if(job.action==Action::Playlists||job.action==Action::Devices){
   bool lists=job.action==Action::Playlists;
   // At most 20 pages of 20, retain at most eight playable entries. Never follow an arbitrary next URL.
   for(unsigned page=0;page<(lists?20u:1u)&&out.count<8;++page){
    r.path=lists?"/v1/me/playlists?limit=20&offset="+std::to_string(page*20):"/v1/me/player/devices";
    auto response=request(job,r,out);r.headers.clear();out.revision=job.revision;
    if(!env.current(job))return false;if(httpError(response,out)){out.count=0;return true;}
    JsonBudget budget;JsonDocument doc(&budget);if(!decode(doc,response,out)){out.count=0;return true;}
    auto entries=doc[lists?"items":"devices"].as<JsonArray>();if(entries.isNull()){status(out,"Malformed list response");out.count=0;return true;}
    for(auto item:entries){const char*id=item[lists?"uri":"id"]|"";const char*name=item["name"]|"";if(!*id||!*name||(!lists&&(item["is_restricted"]|false)))continue;
     if(strlen(id)>=(lists?sizeof(out.entries[0].id):sizeof(job.device)))continue;auto&e=out.entries[out.count++];copy(e.name,name);copy(e.id,id);e.active=item["is_active"]|false;if(out.count==8)break;}
    if(!lists||doc["next"].isNull()||entries.size()==0)break;
   }
   out.ready=true;status(out,lists?"PLAYLISTS - up to 8":"DEVICES - select an existing device");return true;
  }
  if(job.action!=Action::Poll){
   if(!job.device[0]){
    auto active=request(job,r,out);r.headers.clear();out.revision=job.revision;
    if(!env.current(job))return false;if(httpError(active,out))return true;
    if(active.code==204){out.noDevice=true;status(out,"No active Spotify device - open Spotify");return true;}
    JsonBudget budget;JsonDocument doc(&budget);if(!decode(doc,active,out))return true;const char*d=doc["device"]["id"]|"";
    if(!*d||strlen(d)>=sizeof(job.device)||(doc["device"]["is_restricted"]|false)){out.noDevice=true;status(out,"No controllable active device");return true;}copy(job.device,d);
   }
   const char*command=job.action==Action::Pause?"pause":job.action==Action::Next?"next":job.action==Action::Previous?"previous":"play";
   r.path="/v1/me/player/"+std::string(command)+"?device_id="+escape(job.device);r.method=(job.action==Action::Next||job.action==Action::Previous)?"POST":"PUT";
   if(job.action==Action::Playlist){
    if(strncmp(job.target,"spotify:playlist:",17)){status(out,"Invalid playlist URI");return true;}
    JsonDocument body;body["context_uri"]=job.target;serializeJson(body,r.body);r.headers={{"Content-Type","application/json"}};
   }
   auto response=request(job,r,out);out.revision=job.revision;if(!env.current(job))return false;
   if(httpError(response,out))return true;out.ready=true;status(out,"Command accepted - refresh for playback state");return true;
  }
  Response response=request(job,r,out);out.revision=job.revision;
  if(!env.current(job))return false;
  if(httpError(response,out))return true;
  if(response.code==204){out.noDevice=true;status(out,"No active Spotify device - open Spotify");return true;}
  JsonBudget budget;JsonDocument doc(&budget);if(!decode(doc,response,out))return true;
  if(!doc["is_playing"].is<bool>()||!doc["device"]["id"].is<const char*>()||strlen(doc["device"]["id"].as<const char*>())>=sizeof(out.device)){status(out,"Malformed player response");return true;}
  if(!*(doc["device"]["id"]|"")){out.noDevice=true;status(out,"No active Spotify device - open Spotify");return true;}
  out.ready=true;out.playing=doc["is_playing"].as<bool>();copy(out.device,doc["device"]["id"]|"");
  copy(out.title,doc["item"]["name"]|"No current track");copy(out.artist,doc["item"]["artists"][0]["name"]|"");status(out,out.playing?"Playing on existing Spotify device":"Paused on existing Spotify device");return true;
 }
 auto config=std::unique_ptr<integrations::StockConfig>(new(std::nothrow) integrations::StockConfig{});
 if(!config){status(out,"Worker memory unavailable");return true;}
 if(!env.stocks(*config)||config->revision!=job.revision){status(out,"Setup Alpaca in web settings");return true;}
 if(stocksRevision==job.revision&&lastStocks.revision==job.revision){out=lastStocks;out.generation=job.generation;out.ready=false;out.retryAfter=0;}
 else if(stocksRevision!=job.revision){lastStocks=Snapshot{};stocksRevision=job.revision;}
 if(env.monotonicMs()<stocksRetry){status(out,"Rate limited - waiting");return true;}
 if(config->count<1||config->count>8){status(out,"Invalid symbol configuration");return true;}
 Request r;r.host="data.alpaca.markets";r.path="/v2/stocks/snapshots?symbols=";
 for(unsigned i=0;i<config->count;++i){if(i)r.path+=",";r.path+=escape(config->symbols[i]);}
 r.path+="&feed=iex";r.headers={{"APCA-API-KEY-ID",config->key},{"APCA-API-SECRET-KEY",config->secret}};
 if(!env.current(job))return false;
 r.permitted=[this,job](){return env.current(job);};
 Response response=transport.send(r);
 if(!env.current(job))return false;
 if(httpError(response,out)){if(response.code==429)stocksRetry=env.monotonicMs()+uint64_t(out.retryAfter)*1000;return true;}
 JsonBudget budget;JsonDocument doc(&budget);if(!decode(doc,response,out))return true;
 Snapshot next;next.service=Service::Stocks;next.generation=job.generation;next.revision=job.revision;next.count=config->count;
 unsigned good=0;
 for(unsigned i=0;i<config->count;++i){auto &q=next.quotes[i];copy(q.symbol,config->symbols[i]);auto item=doc[q.symbol];
 double p=item["latestTrade"]["p"]|0.0;const char*t=item["latestTrade"]["t"]|"";
 if(!std::isfinite(p)||p<=0){p=item["dailyBar"]["c"]|0.0;t=item["dailyBar"]["t"]|"";}
 int64_t ts=timestamp(t);if(std::isfinite(p)&&p>0&&ts>0){q.price=p;q.time=ts;q.valid=true;++good;double prev=item["prevDailyBar"]["c"]|0.0;if(std::isfinite(prev)&&prev>0){q.hasChange=true;q.change=(p-prev)/prev*100;}}
 else if(i<lastStocks.count&&!strcmp(lastStocks.quotes[i].symbol,q.symbol))q=lastStocks.quotes[i];
 }
 next.ready=good==config->count;status(next,next.ready?"ALPACA IEX - real-time venue feed":"Missing quotes - last good retained");
 if(!env.current(job))return false;
 out=next;lastStocks=next;return true;
}
int64_t timestamp(const char *s) {
 if(!s || strlen(s)<20) return -1;
 auto number=[&](size_t p,size_t n)->int {int v=0;for(size_t i=0;i<n;++i){if(!isdigit(static_cast<unsigned char>(s[p+i])))return -1;v=v*10+s[p+i]-'0';}return v;};
 int y=number(0,4),m=number(5,2),d=number(8,2),h=number(11,2),mi=number(14,2),sec=number(17,2);
 if(s[4]!='-'||s[7]!='-'||(s[10]!='T'&&s[10]!='t')||s[13]!=':'||s[16]!=':'||y<1970||m<1||m>12||h<0||h>23||mi<0||mi>59||sec<0||sec>59) return -1;
 const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
 bool leap=(y%4==0&&(y%100!=0||y%400==0));
 if(d<1||d>days[m-1]+(m==2&&leap)) return -1;
 size_t p=19;
 if(s[p]=='.'){size_t start=++p;while(isdigit(static_cast<unsigned char>(s[p])))++p;if(p==start||p-start>9)return -1;}
 int offset=0;
 if(s[p]=='Z'||s[p]=='z'){if(s[p+1])return -1;}
 else if(s[p]=='+'||s[p]=='-') {if(strlen(s+p)!=6||s[p+3]!=':')return -1;int oh=number(p+1,2),om=number(p+4,2);if(oh<0||oh>23||om<0||om>59)return -1;offset=(oh*60+om)*60*(s[p]=='+'?1:-1);}
 else return -1;
 int64_t n=0;for(int a=1970;a<y;++a)n+=365+(a%4==0&&(a%100!=0||a%400==0));
 for(int a=1;a<m;++a)n+=days[a-1]+(a==2&&leap);
 return (n+d-1)*86400+h*3600+mi*60+sec-offset;
}
}
