#include "ProviderModels.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <deque>
using namespace providers;
struct Fake : Transport,Environment {
 uint64_t ms=1000; uint32_t rev=1; bool live=true,configured=true; std::string refreshValue="fixture refresh&"; std::deque<Response> responses; std::vector<Request> sent;
 uint64_t monotonicMs()override{return ms;} int64_t epoch()override{return 1704067250;}
 bool spotify(integrations::SpotifyConfig &c)override{c={};strcpy(c.client_id,"fixture client+");strcpy(c.refresh_token,refreshValue.c_str());c.revision=rev;return configured;}
 bool stocks(integrations::StockConfig &c)override{c={};strcpy(c.key,"fixture-key");strcpy(c.secret,"fixture-secret");c.revision=rev;c.count=8;const char *s[]={"DIS","GOOGL","NVDA","TSLA","AAPL","MSFT","AMZN","META"};for(int i=0;i<8;++i)strcpy(c.symbols[i],s[i]);return configured;}
 bool current(const Job &j)override{return live&&j.revision==rev;}
 bool rotate(const char *s,uint32_t r)override{assert(!strcmp(s,"rotated-fixture"));if(r!=rev||!live)return false;refreshValue=s;++rev;return true;}
 Response send(const Request&r)override{sent.push_back(r);assert(!responses.empty());auto v=responses.front();responses.pop_front();return v;}
};
int main(){
 Fake f;Engine e(f,f);Job j;j.service=Service::Stocks;j.revision=1;Snapshot s;
 std::string b="{";const char *symbols[]={"DIS","GOOGL","NVDA","TSLA","AAPL","MSFT","AMZN","META"};for(auto sym:symbols){if(b.size()>1)b+=",";b+="\""+std::string(sym)+"\":{\"latestTrade\":{\"p\":110,\"t\":\"2024-01-01T00:00:00Z\"},\"prevDailyBar\":{\"c\":100}}";}b+="}";
 f.responses.push_back({200,b,0});assert(e.execute(j,s));assert(s.count==8&&s.quotes[7].valid&&s.quotes[7].hasChange);assert(s.quotes[7].change==10);assert(f.sent[0].host=="data.alpaca.markets");assert(f.sent[0].path=="/v2/stocks/snapshots?symbols=DIS,GOOGL,NVDA,TSLA,AAPL,MSFT,AMZN,META&feed=iex");assert(f.sent[0].headers[0].first=="APCA-API-KEY-ID");
 for(int i=0;i<8;++i){assert(s.quotes[i].valid&&s.quotes[i].hasChange&&s.quotes[i].price==110&&s.quotes[i].change==10&&s.quotes[i].time==1704067200&&!strcmp(s.quotes[i].symbol,symbols[i]));}assert(f.sent[0].headers[1].first=="APCA-API-SECRET-KEY");
 Fake sp;Engine player(sp,sp);Job sj;sj.revision=1;Snapshot ps;
 sp.responses.push_back({200,R"({"access_token":"access-fixture","expires_in":3600,"refresh_token":"rotated-fixture"})",0});
 sp.responses.push_back({200,R"({"is_playing":true,"device":{"id":"device-fixture","name":"Existing speaker"},"item":{"name":"Fixture song","artists":[{"name":"Fixture artist"}]}})",0});
 assert(player.execute(sj,ps));assert(ps.ready&&ps.playing&&ps.revision==2);assert(!strcmp(ps.title,"Fixture song"));
 assert(sp.sent[0].host=="accounts.spotify.com"&&sp.sent[0].path=="/api/token");
 assert(sp.sent[0].body=="grant_type=refresh_token&client_id=fixture%20client%2B&refresh_token=fixture%20refresh%26");
 assert(sp.sent[1].path=="/v1/me/player");assert(sp.sent[1].headers[0].second=="Bearer access-fixture");
 sj.revision=2;sj.action=Action::Next;sp.responses.push_back({204,"",0});sp.responses.push_back({204,"",0});
 // First verify there is an active device before issuing a control.
 assert(player.execute(sj,ps));assert(ps.noDevice&&!ps.ready);assert(sp.sent.back().path=="/v1/me/player");sp.responses.clear();
 sj.action=Action::Playlists;sp.responses.push_back({200,R"({"items":[{"name":"Fixture playlist","uri":"spotify:playlist:abc"}],"next":null})",0});
 assert(player.execute(sj,ps));assert(ps.ready&&ps.count==1&&!strcmp(ps.entries[0].id,"spotify:playlist:abc"));
 sj.action=Action::Playlist;strcpy(sj.target,"spotify:playlist:abc");strcpy(sj.device,"device-fixture");sp.responses.push_back({204,"",0});
 assert(player.execute(sj,ps));assert(ps.ready);assert(sp.sent.back().method=="PUT"&&sp.sent.back().path=="/v1/me/player/play?device_id=device-fixture");assert(sp.sent.back().body==R"({"context_uri":"spotify:playlist:abc"})");
 // Failures preserve eight last-good quotes, but never report success.
 f.responses.push_back({-1,"",0});assert(e.execute(j,s)&&!s.ready&&s.quotes[7].valid);
 f.responses.push_back({200,std::string(BODY_LIMIT+1,'x'),0});assert(e.execute(j,s)&&strstr(s.status,"large")&&s.quotes[7].price==110);
 f.responses.push_back({200,"{broken",0});assert(e.execute(j,s)&&strstr(s.status,"Malformed"));
 f.responses.push_back({429,"",30});assert(e.execute(j,s)&&s.retryAfter==30);size_t before=f.sent.size();assert(e.execute(j,s)&&f.sent.size()==before);f.ms+=30001;
 f.responses.push_back({200,R"({"DIS":{"latestTrade":{"p":200,"t":"2024-01-01T00:00:00Z"},"prevDailyBar":{"c":0}}})",0});assert(e.execute(j,s));assert(!s.quotes[0].hasChange&&s.quotes[1].price==110&&!s.ready);
 sj.action=Action::Poll;sj.device[0]=0;sp.responses.push_back({401,"",0});sp.responses.push_back({200,R"({"access_token":"new-access-fixture","expires_in":30})",0});sp.responses.push_back({204,"",0});
 assert(player.execute(sj,ps)&&ps.noDevice);assert(sp.sent.back().headers[0].second=="Bearer new-access-fixture");
 sp.responses.push_back({403,"",0});assert(player.execute(sj,ps)&&!ps.ready&&strstr(ps.status,"Premium"));
 sp.responses.push_back({429,"",9});assert(player.execute(sj,ps)&&ps.retryAfter==9);before=sp.sent.size();assert(player.execute(sj,ps)&&sp.sent.size()==before);sp.ms+=9001;
 sp.responses.push_back({200,"{}",0});assert(player.execute(sj,ps)&&!ps.ready&&strstr(ps.status,"Malformed"));
 sp.ms+=30000;sp.responses.push_back({200,R"({"access_token":"bad-expiry","expires_in":-1})",0});assert(player.execute(sj,ps)&&!ps.ready&&strstr(ps.status,"expiry"));
 sp.live=false;before=sp.sent.size();assert(!player.execute(sj,ps)&&sp.sent.size()==before);
 // First stock failure must keep service+revision on later failures too.
 Fake cold;Engine ce(cold,cold);cold.responses.push_back({-1,"",0});cold.responses.push_back({-1,"",0});assert(ce.execute(j,s));assert(ce.execute(j,s));assert(s.service==Service::Stocks&&s.revision==1);
 f.responses.push_back({403,"",0});assert(e.execute(j,s)&&!s.ready&&strstr(s.status,"Alpaca"));
 // Bounded lists: keep eight, never follow provider-supplied URL; restricted devices excluded.
 Fake lists;Engine le(lists,lists);Job lj;lj.revision=1;lj.action=Action::Playlists;Snapshot ls;
 lists.responses.push_back({200,R"({"access_token":"fixture-token","expires_in":3600})",0});
 lists.responses.push_back({200,R"({"items":[null],"next":"https://untrusted.invalid/ignore"})",0});
 std::string many="{\"items\":[";for(int i=0;i<20;++i){if(i)many+=",";many+="{\"name\":\"Fixture\",\"uri\":\"spotify:playlist:"+std::to_string(i)+"\"}";}many+="],\"next\":\"https://untrusted.invalid/ignore\"}";
 lists.responses.push_back({200,many,0});assert(le.execute(lj,ls)&&ls.count==8);assert(lists.sent.size()==3&&lists.sent.back().path=="/v1/me/playlists?limit=20&offset=20");
 lj.action=Action::Devices;lists.responses.push_back({200,R"({"devices":[{"name":"Restricted fixture","id":"bad","is_restricted":true},{"name":"Existing fixture","id":"good","is_active":true}]})",0});assert(le.execute(lj,ls)&&ls.count==1&&ls.entries[0].active&&!strcmp(ls.entries[0].id,"good"));
 // Every direct control maps to the real method/path and 401 is retried ONCE.
 strcpy(lj.device,"fixture-device");const Action actions[]={Action::Play,Action::Pause,Action::Next,Action::Previous};const char*commands[]={"play","pause","next","previous"};
 for(int i=0;i<4;++i){lj.action=actions[i];lists.responses.push_back({204,"",0});assert(le.execute(lj,ls)&&ls.ready);assert(lists.sent.back().path=="/v1/me/player/"+std::string(commands[i])+"?device_id=fixture-device");assert(lists.sent.back().method==(i<2?"PUT":"POST"));}
 lj.action=Action::Poll;lists.responses.push_back({401,"",0});lists.responses.push_back({200,R"({"access_token":"fixture-retry","expires_in":3600})",0});lists.responses.push_back({401,"",0});before=lists.sent.size();assert(le.execute(lj,ls)&&!ls.ready&&lists.sent.size()==before+3&&strstr(ls.status,"401"));
 // List request pages are capped even when all entries are unusable.
 lists.responses.push_back({200,R"({"access_token":"fixture-token","expires_in":3600})",0});for(int i=0;i<20;++i)lists.responses.push_back({200,R"({"items":[null],"next":"not-followed"})",0});lj.action=Action::Playlists;before=lists.sent.size();assert(le.execute(lj,ls)&&ls.count==0&&lists.sent.size()==before+21);
 Fake empty;Engine ee(empty,empty);Job ej;ej.revision=1;Snapshot es;empty.responses.push_back({200,R"({"access_token":"fixture-token","expires_in":3600})",0});empty.responses.push_back({200,R"({"is_playing":true,"device":{"id":""},"item":{"name":"untrusted"}})",0});assert(ee.execute(ej,es)&&!es.ready&&es.noDevice);
 Fake denied;Engine de(denied,denied);Job dj;dj.revision=1;Snapshot ds;denied.responses.push_back({200,R"({"access_token":"fixture-token","expires_in":3600})",0});denied.responses.push_back({204,"",0});assert(de.execute(dj,ds));denied.responses.push_back({401,"",0});denied.responses.push_back({429,"",25});assert(de.execute(dj,ds)&&ds.retryAfter==25&&strstr(ds.status,"Rate limited"));
 // Device IDs must fit the actual selected/job buffer; never silently truncate.
 Fake wide;Engine we(wide,wide);Job wj;wj.revision=1;wj.action=Action::Devices;Snapshot ws;
 wide.responses.push_back({200,R"({"access_token":"fixture-token","expires_in":3600})",0});
 const std::string wideId(80,'z');
 wide.responses.push_back({200,"{\"devices\":[{\"name\":\"oversized\",\"id\":\""+wideId+"\"}]}",0});
 assert(we.execute(wj,ws)&&ws.count==0);
 wj.action=Action::Poll;wide.responses.push_back({200,"{\"is_playing\":true,\"device\":{\"id\":\""+wideId+"\"}}",0});
 assert(we.execute(wj,ws)&&!ws.ready);
 puts("provider engine request/parser/error/expiry/pagination/device/control tests passed (fixtures, not live)");
}
