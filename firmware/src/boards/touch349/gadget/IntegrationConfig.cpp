#ifdef BOARD_TOUCH349
#include "IntegrationConfig.h"
#ifndef PHOSPHOR_INTEGRATION_HOST_TEST
#include <Arduino.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <sys/socket.h>
// NetworkClient::write retries select/send internally, beyond our deadline.
// Use its public socket with a single nonblocking send instead.
static int integrationClientWrite(WebServer &s,const uint8_t *p,size_t n) {
 return ::send(s.client().fd(),p,n,MSG_DONTWAIT);
}
static void *integrationAlloc(size_t n) { return heap_caps_malloc(n,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
static void integrationFree(void *p) { heap_caps_free(p); }
#include "../../../core/net.h"
#include "../../../core/state.h"
static String integrationLocalIP() { return Net_Ip(); }
static String integrationDeviceName() { return state.name; }
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#endif
#include <ArduinoJson.h>
#include <cstring>
#include <string>
#include <initializer_list>
#include <cstddef>
#include <cstdio>
namespace integrations {
namespace {
// Every JSON document has a hard PSRAM-only allocation ceiling, including
// allocator metadata. Failed allocations propagate through overflow/error.
class JsonBudget final : public ArduinoJson::Allocator {
 struct alignas(std::max_align_t) Header {size_t size;};
 size_t live=0;
 static constexpr size_t LIMIT=12288;
public:
 void *allocate(size_t n) override {
  if(n>LIMIT-sizeof(Header)||n+sizeof(Header)>LIMIT-live)return nullptr;
  auto *h=static_cast<Header *>(integrationAlloc(n+sizeof(Header)));if(!h)return nullptr;
  h->size=n+sizeof(Header);live+=h->size;return h+1;
 }
 void deallocate(void *p) override {if(p){auto *h=static_cast<Header *>(p)-1;live-=h->size;integrationFree(h);}}
 void *reallocate(void *p,size_t n) override {
  if(!p)return allocate(n);
  auto *h=static_cast<Header *>(p)-1;
  if(n<=h->size-sizeof(Header))return p;
  // Conservatively count old and replacement simultaneously; never exceed cap.
  void *out=allocate(n);if(!out)return nullptr;
  memcpy(out,p,h->size-sizeof(Header));deallocate(p);return out;
 }
};
struct State { SpotifyConfig sp; StockConfig st; };
// Large snapshots live only in PSRAM, never on internal worker stacks.
State *current=nullptr, *pending=nullptr;
bool ready=false;
StaticSemaphore_t mutexStorage;
SemaphoreHandle_t mutexHandle() { static SemaphoreHandle_t m = xSemaphoreCreateMutexStatic(&mutexStorage); return m; }
struct Lock { Lock() { xSemaphoreTake(mutexHandle(), portMAX_DELAY); } ~Lock() { xSemaphoreGive(mutexHandle()); } };
const char *defaults[] = {"DIS","GOOGL","NVDA","TSLA","AAPL","MSFT","AMZN","META"};
void stockDefaults(StockConfig &s) { s.count=8; for(size_t i=0;i<8;++i) strcpy(s.symbols[i],defaults[i]); }
bool statusJson(std::string &result) {
 JsonBudget budget;JsonDocument d(&budget);
 { Lock lock; if(!current||!ready){
 d["has_spotify_client"]=false;d["has_spotify_refresh"]=false;d["has_alpaca_key"]=false;d["has_alpaca_secret"]=false;
 d["spotify_configured"]=false;d["stocks_configured"]=false;d["spotify_revision"]=0;d["stock_revision"]=0;
 auto a=d["stock_symbols"].to<JsonArray>();for(const char *v:defaults)a.add(v);
 }else{d["has_spotify_client"]=bool(current->sp.client_id[0]); d["has_spotify_refresh"]=bool(current->sp.refresh_token[0]);
 d["has_alpaca_key"]=bool(current->st.key[0]); d["has_alpaca_secret"]=bool(current->st.secret[0]);
 d["spotify_configured"]=bool(current->sp.client_id[0] && current->sp.refresh_token[0]);
 d["stocks_configured"]=bool(current->st.key[0] && current->st.secret[0]);
 d["spotify_revision"]=current->sp.revision; d["stock_revision"]=current->st.revision;
 JsonArray a=d["stock_symbols"].to<JsonArray>(); for(size_t i=0;i<current->st.count;++i)a.add(current->st.symbols[i]); }}
 if(d.overflowed())return false;
 serializeJson(d,result);return result.size()<=1024;
}
constexpr const char *ERROR_JSON="{\"error\":\"integration request failed\"}";
void status(WebServer &s) {
 std::string result;bool ok=statusJson(result);
 s.sendHeader("Cache-Control","no-store");
 s.send(ok?200:503,"application/json",ok?result.c_str():ERROR_JSON);
}
// Early route selection precedes WebServer's response-state reset. Never call
// its response API here: stale length/chunking/header fields belong to prior GETs.
void rawResponse(WebServer &s,int code,const char *body) {
 constexpr unsigned long WRITE_MS=1000;
 constexpr size_t MAX_RESPONSE=1024;
 size_t length=strnlen(body,MAX_RESPONSE+1);
 if(length>MAX_RESPONSE){s.client().stop();return;}
 char header[192];
 int n=snprintf(header,sizeof(header),
  "HTTP/1.1 %d %s\r\nContent-Type: application/json\r\nCache-Control: no-store\r\nConnection: close\r\nContent-Length: %u\r\n\r\n",
  code,code==200?"OK":"Error",unsigned(length));
 if(n<=0||size_t(n)>=sizeof(header)){s.client().stop();return;}
 unsigned long start=millis();
 auto write=[&](const char *p,size_t size) {
  size_t sent=0;
  while(sent<size&&s.client().connected()&&millis()-start<WRITE_MS) {
   int count=integrationClientWrite(s,reinterpret_cast<const uint8_t *>(p+sent),size-sent);
   if(count>0&&size_t(count)<=size-sent)sent+=size_t(count);
   else delay(1); // Includes EAGAIN/zero/error; the absolute budget still applies.
  }
  return sent==size;
 };
 if(write(header,size_t(n)))write(body,length);
 s.client().stop();
}
}
namespace {
bool bounded(JsonVariantConst v,char *out,size_t cap,bool empty=false) {
 if(!v.is<const char *>())return false;
 JsonString str=v.as<JsonString>();size_t n=str.size();if((!n&&!empty)||n>=cap)return false;
 for(size_t i=0;i<n;++i)if((unsigned char)str.c_str()[i]<33||(unsigned char)str.c_str()[i]>126)return false;
 memcpy(out,str.c_str(),n);out[n]=0;return true;
}
bool symbols(JsonVariantConst v,StockConfig &st) {
 if(!v.is<JsonArrayConst>())return false;
 auto a=v.as<JsonArrayConst>();if(a.size()<1||a.size()>MAX_SYMBOLS)return false;st.count=0;
 for(JsonVariantConst item:a) {
  char *out=st.symbols[st.count];if(!bounded(item,out,SYMBOL_SIZE))return false;
  for(const char *p=out;*p;++p)if(!((*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='.'||*p=='-'))return false;
  ++st.count;
 }return true;
}
bool fields(JsonObjectConst o,State &p,bool &sp,bool &st,bool load=false) {
 struct F {const char *k;char *dest;size_t cap;bool *edited;};
 F fs[]={{"spotify_client_id",p.sp.client_id,sizeof(p.sp.client_id),&sp},{"spotify_refresh_token",p.sp.refresh_token,sizeof(p.sp.refresh_token),&sp},{"alpaca_key",p.st.key,sizeof(p.st.key),&st},{"alpaca_secret",p.st.secret,sizeof(p.st.secret),&st}};
 for(auto &f:fs)if(load||!o[f.k].isUnbound()){if(!bounded(o[f.k],f.dest,f.cap,load))return false;*f.edited=true;}
 if(load||!o["stock_symbols"].isUnbound()){if(!symbols(o["stock_symbols"],p.st))return false;st=true;}
 return true;
}
bool apply(JsonObjectConst o,State &p,bool &sp,bool &st) {
 for(JsonPairConst kv:o) {
  const char *k=kv.key().c_str();
  if(strcmp(k,"spotify_client_id")&&strcmp(k,"spotify_refresh_token")&&strcmp(k,"alpaca_key")&&strcmp(k,"alpaca_secret")&&strcmp(k,"stock_symbols")&&strcmp(k,"clear_spotify")&&strcmp(k,"clear_stocks"))return false;
 }
 for(const char *k:{"clear_spotify","clear_stocks"})if(!o[k].isUnbound()&&!o[k].is<bool>())return false;
 bool a=o["clear_spotify"]|false,b=o["clear_stocks"]|false;
 if(a&&(!o["spotify_client_id"].isUnbound()||!o["spotify_refresh_token"].isUnbound()))return false;
 if(b&&(!o["alpaca_key"].isUnbound()||!o["alpaca_secret"].isUnbound()||!o["stock_symbols"].isUnbound()))return false;
 if(a){p.sp.client_id[0]=0;p.sp.refresh_token[0]=0;sp=true;}
 if(b){p.st.key[0]=0;p.st.secret[0]=0;stockDefaults(p.st);st=true;}
 return fields(o,p,sp,st);
}
bool persist(const State &p) {
 JsonBudget budget;JsonDocument d(&budget);d["version"]=1;d["spotify_revision"]=p.sp.revision;d["stock_revision"]=p.st.revision;
 d["spotify_client_id"]=p.sp.client_id;d["spotify_refresh_token"]=p.sp.refresh_token;d["alpaca_key"]=p.st.key;d["alpaca_secret"]=p.st.secret;
 auto a=d["stock_symbols"].to<JsonArray>();for(size_t i=0;i<p.st.count;++i)a.add(p.st.symbols[i]);
 std::string blob;serializeJson(d,blob);if(d.overflowed()||blob.size()>8192)return false;
 Preferences nvs;if(!nvs.begin("integrations",false))return false;
 bool ok=nvs.putBytes("credentials",blob.data(),blob.size())==blob.size();nvs.end();return ok;
}
int post(const char *body,size_t length){
 JsonBudget budget;JsonDocument d(&budget);if(deserializeJson(d,body,length,DeserializationOption::NestingLimit(4))||!d.is<JsonObject>())return 400;
 int result=200;
 {Lock lock;if(!current||!pending||!ready)return 503;*pending=*current;bool sp=false,st=false;
  if(!apply(d.as<JsonObjectConst>(),*pending,sp,st))result=400;
  else if(sp||st){
   d.clear(); // Release parse pools before allocating the persistence document.
   if(sp)++pending->sp.revision;
   if(st)++pending->st.revision;
   if(!persist(*pending))result=500;else *current=*pending;
  }
 }
 return result;
}
}
void begin(){
 Lock lock;ready=false;integrationFree(current);integrationFree(pending);
 current=static_cast<State *>(integrationAlloc(sizeof(State)));pending=static_cast<State *>(integrationAlloc(sizeof(State)));
 if(!current||!pending){integrationFree(current);integrationFree(pending);current=pending=nullptr;return;}
 *current={};*pending={};stockDefaults(current->st);ready=true;Preferences nvs;if(!nvs.begin("integrations",true))return;
 size_t n=nvs.getBytesLength("credentials");
 if(n)ready=false;
 if(n>0&&n<=8192){std::string blob(n,'\0');if(nvs.getBytes("credentials",&blob[0],n)==n){
  JsonBudget budget;JsonDocument d(&budget);if(!deserializeJson(d,blob)&&d["version"].is<int>()&&d["version"].as<int>()==1&&d["spotify_revision"].is<uint32_t>()&&d["stock_revision"].is<uint32_t>()){
   *pending={};bool sp=false,st=false;
   if(fields(d.as<JsonObjectConst>(),*pending,sp,st,true)){
    pending->sp.revision=d["spotify_revision"];pending->st.revision=d["stock_revision"];*current=*pending;ready=true;
   }
  }
 }}nvs.end();
}
bool spotify(SpotifyConfig &out){Lock lock;if(!current||!ready){out={};return false;}out=current->sp;return out.client_id[0]&&out.refresh_token[0];}
bool stocks(StockConfig &out){Lock lock;if(!current||!ready){out={};stockDefaults(out);return false;}out=current->st;return out.key[0]&&out.secret[0];}
uint32_t spotifyRevision(){Lock lock;return current&&ready?current->sp.revision:0;}
uint32_t stockRevision(){Lock lock;return current&&ready?current->st.revision:0;}
bool updateSpotifyRefresh(const char *token,uint32_t expected){
 if(!token)return false;
 size_t n=strnlen(token,2049);if(!n||n>2048)return false;
 for(size_t i=0;i<n;++i)if((unsigned char)token[i]<33||(unsigned char)token[i]>126)return false;
 Lock lock;if(!current||!pending||!ready)return false;if(current->sp.revision!=expected||!current->sp.client_id[0]||!current->sp.refresh_token[0])return false;
 *pending=*current;memcpy(pending->sp.refresh_token,token,n+1);++pending->sp.revision;
 if(!persist(*pending))return false;
 *current=*pending;return true;
}
namespace {
// Core 3.3.12 calls canHandle before reading headers. Its canRaw path excludes
// multipart entirely, and its raw readBytes has only a per-read idle timeout.
// Own this route's bounded header/body pump here, before either SDK branch can
// buffer/log credentials. Reuse the public HTTPRaw lifecycle, never arg("plain").
class CredentialRequest final : public RequestHandler {
 static constexpr size_t LIMIT=8192;
 static constexpr unsigned long DEADLINE_MS=5000;
 char *payload=nullptr;
 char line[513]{};
 HTTPRaw chunk{};
 size_t used=0,declared=0;
 unsigned long started=0;
 bool accepted=false,failed=false;
 std::string host,origin,type,length,marker;
 unsigned seen=0;
 void close(WebServer &s) {s.client().setTimeout(1);s.client().stop();}
 void reject(WebServer &s,int code) {failed=true;accepted=false;rawResponse(s,code,ERROR_JSON);close(s);}
 int read(WebServer &s) {
  while(millis()-started<DEADLINE_MS) {
   int c=s.client().read(); if(c>=0)return c;
   if(!s.client().connected())return -1;
   delay(1);
  }
  return -1;
 }
 bool headers(WebServer &s) {
  host.clear();origin.clear();type.clear();length.clear();marker.clear();seen=0;
  size_t total=0;
  while(true) {
   size_t n=0;
   while(true) {
    int c=read(s);if(c<0){reject(s,408);return false;}
    if(++total>2048){reject(s,431);return false;}
    if(c=='\r') {if(read(s)!='\n'){reject(s,400);return false;}if(++total>2048){reject(s,431);return false;}break;}
    if(n>=sizeof(line)-1){reject(s,431);return false;}
    if(c<32||c>126){reject(s,400);return false;}
    line[n++]=char(c);
   }
   line[n]=0;if(!n)break;
   char *colon=strchr(line,':');if(!colon||colon==line){reject(s,400);return false;}
   *colon=0;for(char *p=line;*p;++p){if(*p>='A'&&*p<='Z')*p+=32;}
   char *v=colon+1;while(*v==' ')++v;
   char *end=v+strlen(v);while(end>v&&end[-1]==' ')*--end=0;
   std::string *dest=nullptr;unsigned bit=0;
   if(!strcmp(line,"host")){dest=&host;bit=1;}
   else if(!strcmp(line,"origin")){dest=&origin;bit=2;}
   else if(!strcmp(line,"content-type")){dest=&type;bit=4;}
   else if(!strcmp(line,"content-length")){dest=&length;bit=8;}
   else if(!strcmp(line,"x-phosphor")){dest=&marker;bit=16;}
   else if(!strcmp(line,"transfer-encoding")){reject(s,400);return false;}
   if(dest){if(seen&bit){reject(s,400);return false;}seen|=bit;*dest=v;}
  }
  return true;
 }
public:
 CredentialRequest():payload(static_cast<char *>(integrationAlloc(LIMIT+1))) {}
 ~CredentialRequest() override {if(payload){memset(payload,0,LIMIT+1);integrationFree(payload);}}
 bool canRaw(WebServer &,const String &uri) override {return uri=="/api/integrations";}
 void raw(WebServer &s,const String &,HTTPRaw &r) override {
  if(r.status==RAW_START) {
   used=0;accepted=false;
   // Validate length strictly (not the SDK's permissive signed String::toInt).
   if(!(seen&8)||length.empty()){reject(s,411);return;}
   declared=0;
   for(char c:length){if(c<'0'||c>'9'){reject(s,400);return;}if(declared>LIMIT){reject(s,413);return;}declared=declared*10+size_t(c-'0');}
   if(declared>LIMIT){reject(s,413);return;}
   String ip=integrationLocalIP(),name=integrationDeviceName();name+=".local";
   if(host!=ip.c_str()&&host!=name.c_str()){reject(s,403);return;}
   if(marker!="1"||(!origin.empty()&&origin!="http://"+host)){reject(s,403);return;}
   if(type!="application/json"&&type!="application/json; charset=utf-8"){reject(s,415);return;}
   if(!payload){reject(s,503);return;}
   accepted=true;
  } else if(r.status==RAW_ABORTED) {used=0;accepted=false;if(!failed)reject(s,408);}
  else if(r.status==RAW_WRITE&&accepted) {
   if(millis()-started>=DEADLINE_MS){reject(s,408);return;}
   if(r.currentSize>LIMIT-used||r.currentSize>declared-used){reject(s,413);return;}
   memcpy(payload+used,r.buf,r.currentSize);used+=r.currentSize;
  } else if(r.status==RAW_END&&accepted) {
   if(used!=declared||millis()-started>=DEADLINE_MS){reject(s,400);return;}
   payload[used]=0;int code=post(payload,used);accepted=false;
   std::string result;
   if(code==200&&!statusJson(result))code=503;
   rawResponse(s,code,code==200?result.c_str():ERROR_JSON);
  }
 }
 bool canHandle(WebServer &s,HTTPMethod method,const String &uri) override {
  if(method!=HTTP_POST||uri!="/api/integrations")return false;
  started=millis();failed=false;used=0;
  if(headers(s)&&canRaw(s,uri)) {
   chunk.status=RAW_START;chunk.totalSize=chunk.currentSize=0;raw(s,uri,chunk);
   while(accepted&&used<declared) {
    chunk.currentSize=0;
    while(chunk.currentSize<sizeof(chunk.buf)&&used+chunk.currentSize<declared) {
     int c=read(s);if(c<0)break;
     chunk.buf[chunk.currentSize++]=uint8_t(c);
    }
    if(!chunk.currentSize){chunk.status=RAW_ABORTED;raw(s,uri,chunk);break;}
    chunk.status=RAW_WRITE;chunk.totalSize+=chunk.currentSize;raw(s,uri,chunk);
   }
   if(accepted){chunk.status=RAW_END;raw(s,uri,chunk);}
  }
  // No SDK form/plain parse, body log, keepalive reuse or unbounded draining.
  if(payload)memset(payload,0,LIMIT+1);
  memset(chunk.buf,0,sizeof(chunk.buf));close(s);
  return true;
 }
 bool handle(WebServer &,HTTPMethod,const String &) override {return true;}
};
}
void registerRoutes(WebServer &s){
 s.on("/api/integrations",HTTP_GET,[&s]{status(s);});
 s.addHandler(new CredentialRequest());
}
}
#endif
