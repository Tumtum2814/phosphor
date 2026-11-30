#include <cassert>
#include <cstring>
#include <string>
#include <map>
#include <functional>
#include <mutex>
#include <vector>
#include <iostream>
#include <cstdlib>
static bool failAlloc=false;static int allocationsUntilFailure=-1;
[[maybe_unused]] static void *integrationAlloc(size_t n) {
 if(failAlloc||allocationsUntilFailure==0)return nullptr;
 if(allocationsUntilFailure>0)--allocationsUntilFailure;
 return std::malloc(n);
}
[[maybe_unused]] static void integrationFree(void *p) {std::free(p);}
using String = std::string;
static String integrationLocalIP() { return "192.168.25.47"; }
static String integrationDeviceName() { return "phosphor"; }
using SemaphoreHandle_t = std::mutex*;
using StaticSemaphore_t = std::mutex;
#define portMAX_DELAY 0
inline SemaphoreHandle_t xSemaphoreCreateMutexStatic(StaticSemaphore_t *m) { return m; }
inline void xSemaphoreTake(SemaphoreHandle_t m, int) { m->lock(); }
inline void xSemaphoreGive(SemaphoreHandle_t m) { m->unlock(); }
static std::string disk;
static bool failWrite = false;static size_t nvsWrites=0;
struct Preferences {
 bool begin(const char *s, bool) { assert(std::string(s)=="integrations"); return true; }
 size_t getBytesLength(const char *) { return disk.size(); }
 size_t getBytes(const char *, void *p, size_t n) { memcpy(p,disk.data(),n); return n; }
 size_t putBytes(const char *, const void *p, size_t n) { if(failWrite)return 0; ++nvsWrites;disk.assign((const char*)p,n); return n; }
 void end() {}
};
enum HTTPMethod { HTTP_GET, HTTP_POST };
enum HTTPRawStatus { RAW_START, RAW_WRITE, RAW_END, RAW_ABORTED };
struct HTTPRaw { HTTPRawStatus status; size_t totalSize=0,currentSize=0; uint8_t buf[1436]; };
static unsigned long clockMs=0;
[[maybe_unused]] static unsigned long millis() { return clockMs; }
[[maybe_unused]] static void delay(unsigned long n) { clockMs+=n; }
struct Client {
 std::string wire;size_t maxWrite=size_t(-1);unsigned long writeDelay=0;bool writeError=false,disconnectWrite=false;
 int write(const uint8_t *p,size_t n) {
  if(!open)return 0;
  clockMs+=writeDelay;
  if(disconnectWrite){stop();return -1;}
  if(writeError)return -1;
  n=std::min(n,maxWrite);wire.append(reinterpret_cast<const char *>(p),n);return int(n);
 }
 std::string prefix; const std::string *payload=nullptr; size_t pos=0, generated=0, bodyRead=0;
 bool open=true; unsigned long byteDelay=0;
 int read() {
  if(!open)return -1;
  if(pos<prefix.size())return (unsigned char)prefix[pos++];
  size_t n=payload?payload->size():generated;
  if(bodyRead>=n)return -1;
  clockMs+=byteDelay; return payload?(unsigned char)(*payload)[bodyRead++]: (++bodyRead,'x');
 }
 bool connected() {return open;}
 void stop() {open=false;}
 void setTimeout(unsigned long) {}
};
class WebServer;
struct RequestHandler {
 virtual ~RequestHandler()=default;
 virtual bool canHandle(WebServer &,HTTPMethod,const String &) {return false;}
 virtual bool canRaw(WebServer &,const String &) {return false;}
 virtual void raw(WebServer &,const String &,HTTPRaw &) {}
 virtual bool handle(WebServer &,HTTPMethod,const String &) {return false;}
};
class WebServer {
public:
 std::map<int,std::function<void()>> routes;
 std::map<std::string,std::string> headers;
 std::string response; int code=0; Client peer; RequestHandler *handler=nullptr,*currentHandler=nullptr;
 bool bufferedFallback=false;unsigned long nextByteDelay=0;std::string extraHeaders,lengthOverride;bool omitLength=false;
 size_t nextMaxWrite=size_t(-1);unsigned long nextWriteDelay=0;bool nextWriteError=false,nextDisconnectWrite=false,allowIncomplete=false;
 ~WebServer(){delete handler;}
 void addHandler(RequestHandler *h) {handler=h;}
 Client &client() {return peer;}
 void collectHeaders(const char **, size_t) {}
 template<class F> void on(const char *, int method, F fn) { routes[method]=fn; }
 String header(const char *k) { return headers[k]; }
 String hostHeader() { return headers.count("Host") ? headers["Host"] : "192.168.25.47"; }
 String arg(const char *) { bufferedFallback=true; return "{}"; }
 // Explicit faithful *response-state/lifecycle* model of ESP32 3.3.12,
 // not the SDK TCP parser: response fields reset ONLY after successful parse.
 size_t contentLength=size_t(-1), sdkCalls=0, closedWrites=0;
 std::vector<std::pair<std::string,std::string>> responseHeaders;
 void sendHeader(const char *k,const char *v) {++sdkCalls;responseHeaders.emplace_back(k,v);}
 void send(int c,const char *,const String &s) {
  ++sdkCalls;code=c;response=s;
  sendHeader("Content-Type","application/json");
  sendHeader("Content-Length",std::to_string(contentLength==size_t(-1)?s.size():contentLength).c_str());
  sendHeader("Connection","close");
 }
 void normalGet(bool screen=false) {
  peer={};
  // _parseRequest overwrites the stale _currentHandler before dispatch.
  assert(!handler->canHandle(*this,HTTP_GET,screen?"/screen":"/api/integrations"));
  // nullptr stands for this double's separately stored normal FunctionRequestHandler.
  currentHandler=nullptr;
  contentLength=size_t(-1);responseHeaders.clear();
  if(screen){contentLength=640*172*2;send(200,"image/bmp","fixture-framebuffer");}
  else routes[HTTP_GET]();
 }
 void decodeWire() {
  const auto split=peer.wire.find("\r\n\r\n");
  if(allowIncomplete)return;
  assert(split!=std::string::npos);
  code=std::stoi(peer.wire.substr(9,3));response=peer.wire.substr(split+4);
  std::string h=peer.wire.substr(0,split+2);
  for(const char *key:{"Content-Length: ","Content-Type: ","Cache-Control: ","Connection: "}) {
   auto pos=h.find(key);assert(pos!=std::string::npos&&h.find(key,pos+1)==std::string::npos);
  }
  auto pos=h.find("Content-Length: ");assert(std::stoul(h.substr(pos+16))==response.size());
  assert(h.find("Cache-Control: no-store\r\n")!=std::string::npos);
  assert(h.find("Connection: close\r\n")!=std::string::npos);
  assert(h.find("Transfer-Encoding")==std::string::npos);
  assert(peer.wire.find("HTTP/1.1",1)==std::string::npos);
 }
 void request(const std::string *b,size_t declared,const std::string &type="application/json",bool abort=false) {
  peer={};peer.byteDelay=nextByteDelay;code=0; bufferedFallback=false;
  peer.maxWrite=nextMaxWrite;peer.writeDelay=nextWriteDelay;peer.writeError=nextWriteError;peer.disconnectWrite=nextDisconnectWrite;
  const auto beforeHeaders=responseHeaders;const auto beforeLength=contentLength;const auto beforeCalls=sdkCalls;
  peer.payload=b; peer.generated=b?0:declared; if(abort)peer.generated=0;
  peer.prefix="Host: "+hostHeader()+"\r\nX-Phosphor: "+(headers.count("X-Phosphor")?headers["X-Phosphor"]:"1")+"\r\nContent-Type: "+type+"\r\n";
  if(!omitLength)peer.prefix+="Content-Length: "+(lengthOverride.empty()?std::to_string(declared):lengthOverride)+"\r\n";
  if(headers.count("Origin"))peer.prefix+="Origin: "+headers["Origin"]+"\r\n";
  peer.prefix+=extraHeaders+"\r\n";
  if(handler && handler->canHandle(*this,HTTP_POST,"/api/integrations")) {
   currentHandler=handler; // Selection survives failed parse, but is not dispatched.
   // Core continues into header parsing after selection. Only a closed client
   // prevents its multipart/plain branches from reading/logging a body.
   if(peer.open){bufferedFallback=true;code=598;}
   assert(responseHeaders==beforeHeaders&&contentLength==beforeLength&&sdkCalls==beforeCalls);
   // Parser fails on the stopped client: no response reset or handle dispatch.
   // Its sendErrorResponse attempts a raw 408 then drains for at most 50 ms.
   assert(!peer.open);const auto wire=peer.wire;
   assert(peer.write(reinterpret_cast<const uint8_t *>("HTTP/1.1 408 Request Timeout\r\n\r\n"),32)==0);
   ++closedWrites;assert(peer.wire==wire);delay(50);decodeWire();
   return;
  }
  bufferedFallback=true;
  if(routes.count(HTTP_POST))routes[HTTP_POST]();
 }
 void post(const std::string &b) { request(&b,b.size()); }
};
static int integrationClientWrite(WebServer &s,const uint8_t *p,size_t n) {return s.client().write(p,n);}
#define PHOSPHOR_INTEGRATION_HOST_TEST
#include "../src/boards/touch349/gadget/IntegrationConfig.cpp"
int main() {
 integrations::begin(); WebServer s; integrations::registerRoutes(s);
 s.normalGet(true);
 const auto retained=s.responseHeaders;const auto calls=s.sdkCalls;
 s.post("{}");assert(s.code==200);
 assert(s.sdkCalls==calls && s.responseHeaders==retained && s.contentLength==640*172*2);
 for(int i=0;i<64;++i) {
  const auto writes=nvsWrites;
  s.post(i%2?R"({"clear_spotify":true})":R"({"spotify_client_id":"fixture-client","spotify_refresh_token":"fixture-refresh"})");
  assert(s.code==200&&nvsWrites==writes+1&&s.currentHandler==s.handler);
  assert(s.response.find(i%2?"\"spotify_configured\":false":"\"spotify_configured\":true")!=std::string::npos);
  const auto postStatus=s.response;
  s.post(R"({"unknown":true})");assert(s.code==400&&nvsWrites==writes+1);
  s.request(nullptr,1024*1024);assert(s.code==413&&nvsWrites==writes+1);
  s.normalGet();assert(s.code==200&&s.response==postStatus&&nvsWrites==writes+1&&s.currentHandler==nullptr);
  assert(s.response.find("fixture-")==std::string::npos);
  s.normalGet(true);
 }
 std::cout<<"integration repeated screen GET / success+error POST / status GET lifecycle passed (explicit SDK-state model)\n";
 s.request(nullptr,1024*1024); assert(s.code==413 && s.peer.bodyRead==0 && !s.peer.open && !s.bufferedFallback);
 s.headers["X-Phosphor"]="0";s.request(nullptr,1024*1024);assert(s.code==413 && !s.peer.bodyRead && !s.peer.open);s.headers.clear();
 s.routes[HTTP_GET]();
 assert(s.code==200);
 assert(s.response.find("DIS")!=std::string::npos);
 assert(s.response.find("has_spotify_refresh")!=std::string::npos);
 std::cout << "integration defaults/status passed\n";
 s.headers["Host"]="attacker.example"; s.headers["Origin"]="http://attacker.example";
 s.post("{}"); assert(s.code==403);
 s.headers.erase("Host"); s.headers.erase("Origin");
 s.post(R"({"spotify_client_id":"client","spotify_refresh_token":"fixture-refresh","alpaca_key":"fixture-key","alpaca_secret":"fixture-secret"})");
 assert(s.code==200);
 static integrations::SpotifyConfig sp;
 assert(integrations::spotify(sp) && std::string(sp.refresh_token)=="fixture-refresh");
 auto revision=sp.revision;
 s.routes[HTTP_GET](); assert(s.response.find("fixture-")==std::string::npos);
 failWrite=true; s.post(R"({"spotify_refresh_token":"replacement","alpaca_key":"other"})");
 assert(s.code==500); integrations::spotify(sp); assert(sp.revision==revision && std::string(sp.refresh_token)=="fixture-refresh");
 failWrite=false;
 assert(integrations::updateSpotifyRefresh("rotated",revision));
 assert(!integrations::updateSpotifyRefresh("late",revision));
 s.post(R"({"clear_spotify":true})"); assert(s.code==200);
 assert(!integrations::updateSpotifyRefresh("late",revision+1));
 assert(!integrations::spotify(sp));
 integrations::begin(); assert(!integrations::spotify(sp));
 static integrations::StockConfig st; assert(integrations::stocks(st));
 for(const auto &bad : {R"({"alpaca_key":""})",R"({"unknown":true})",R"({"clear_stocks":1})",R"({"stock_symbols":["https://bad"]})",R"({"stock_symbols":["aapl"]})",R"({"stock_symbols":[]})",R"({"alpaca_key":null})",R"({"clear_spotify":true,"spotify_client_id":"conflict"})"}) {
  auto before=integrations::stockRevision(); s.post(bad); assert(s.code==400); assert(integrations::stockRevision()==before);
 }
 s.headers["Origin"]="http://evil.example"; s.post("{}"); assert(s.code==403); s.headers.erase("Origin");
 s.post(std::string(8193,'x')); assert(s.code==413);
 s.headers["X-Phosphor"]="0"; s.post("{}"); assert(s.code==403);s.headers.erase("X-Phosphor");
 std::cout << "integration transaction/CAS/validation/security passed\n";
 auto stockRev=integrations::stockRevision();
 s.post(std::string("{\"spotify_client_id\":\"")+std::string(64,'C')+"\",\"spotify_refresh_token\":\""+std::string(2048,'R')+"\"}");assert(s.code==200);
 assert(integrations::stockRevision()==stockRev);
 s.post(std::string("{\"spotify_client_id\":\"")+std::string(65,'C')+"\"}");assert(s.code==400);
 s.post(std::string("{\"spotify_refresh_token\":\"")+std::string(2049,'R')+"\"}");assert(s.code==400);
 s.post(std::string("{\"alpaca_key\":\"")+std::string(128,'K')+"\",\"alpaca_secret\":\""+std::string(128,'S')+"\",\"stock_symbols\":[\"BRK.B\",\"TEST-123456\"]}");assert(s.code==200);
 s.post(std::string("{\"alpaca_key\":\"")+std::string(129,'K')+"\"}");assert(s.code==400);
 s.post(R"({"stock_symbols":["123456789012"]})");assert(s.code==400);
 s.post(R"({"spotify_refresh_token":"bad\u0000token"})");assert(s.code==400);
 s.post(R"({"spotify_refresh_token":"bad token"})");assert(s.code==400);
 integrations::spotify(sp);revision=sp.revision;failWrite=true;
 assert(!integrations::updateSpotifyRefresh("fixture-rotation",revision));failWrite=false;
 integrations::spotify(sp);assert(sp.revision==revision && strlen(sp.refresh_token)==2048);
 integrations::begin();assert(integrations::spotify(sp) && strlen(sp.refresh_token)==2048);
 s.post(R"({"clear_stocks":true})");assert(s.code==200 && !integrations::stocks(st));
 assert(st.count==8 && std::string(st.symbols[0])=="DIS");
 std::cout << "integration limits/restart/revision independence passed\n";
 failAlloc=true;integrations::begin();
 assert(!integrations::spotify(sp));
 s.post("{}");assert(s.code==503);
 failAlloc=false;integrations::begin();assert(integrations::spotify(sp));
 auto before=integrations::spotifyRevision();failAlloc=true;
 s.post(R"({"spotify_refresh_token":"must-not-save"})");assert(s.code==400);
 assert(integrations::spotifyRevision()==before);failAlloc=false;
 const auto saved=disk;
 for(const char *type:{"multipart/form-data; boundary=fixture","application/x-www-form-urlencoded","text/plain"}) {
  s.request(nullptr,1024*1024,type);assert(s.code==413 && s.peer.bodyRead==0 && !s.bufferedFallback);
  s.request(nullptr,128,type);assert(s.code==415 && s.peer.bodyRead==0 && !s.peer.open);
 }
 s.headers["Host"]="phosphor.local";s.headers["Origin"]="http://phosphor.local";
 s.post("{}");assert(s.code==200);s.headers.clear();
 s.headers["Host"]="192.168.25.48";s.headers["Origin"]="http://192.168.25.48";
 s.post("{}");assert(s.code==403 && s.peer.bodyRead==0);s.headers.clear();
 s.request(nullptr,128,"application/json",true);assert(s.code==408 && disk==saved);
 s.nextByteDelay=1000;auto start=clockMs;
 s.post(R"({"spotify_refresh_token":"slow"})");assert(s.code==408 && clockMs-start<=5050 && disk==saved);s.nextByteDelay=0;
 for(const char *h:{"Content-Length: 2\r\n","Host: evil.example\r\n","Transfer-Encoding: chunked\r\n"}) {
  s.extraHeaders=h;s.post("{}");assert(s.code==400 && s.peer.bodyRead==0 && disk==saved);
 }s.extraHeaders.clear();
 s.extraHeaders="Padding: "+std::string(2100,'x')+"\r\n";s.post("{}");assert(s.code==431 && s.peer.bodyRead==0);s.extraHeaders.clear();
 std::string keys="{";for(int i=0;i<600;++i){if(i)keys+=',';keys+='\"'+std::to_string(i)+"\":0";}keys+='}';
 s.post(keys);assert(s.code==400 && disk==saved);
 integrations::JsonBudget budget;
 void *a=budget.allocate(4096),*b=budget.allocate(4096);assert(a&&b&&!budget.allocate(4096));budget.deallocate(a);budget.deallocate(b);
 std::cout << "integration streaming/form bypass/deadline/PSRAM budget failures passed\n";
 for(const char *n:{"-1","2x","+2","0x2"}) {s.lengthOverride=n;s.post("{}");assert(s.code==400 && !s.peer.bodyRead);}
 s.lengthOverride="999999999999999999999999";s.post("{}");assert(s.code==413 && !s.peer.bodyRead);s.lengthOverride.clear();
 s.omitLength=true;s.post("{}");assert(s.code==411 && !s.peer.bodyRead);s.omitLength=false;
 std::string atLimit="{}";atLimit.resize(8192,' ');s.post(atLimit);assert(s.code==200 && s.peer.bodyRead==8192 && !s.bufferedFallback);
 failAlloc=true;WebServer missingPayload;integrations::registerRoutes(missingPayload);failAlloc=false;
 missingPayload.post("{}");assert(missingPayload.code==503 && disk==saved);
 failAlloc=true;integrations::begin();failAlloc=false;s.routes[HTTP_GET]();
 assert(s.code==200 && s.response.find("\"spotify_configured\":false")!=std::string::npos);
 integrations::begin();
 allocationsUntilFailure=2;integrations::begin();allocationsUntilFailure=-1;
 s.post("{}");assert(s.code==503 && disk==saved);
 integrations::begin();
 s.nextMaxWrite=7;s.post("{}");assert(s.code==200&&!s.peer.open);
 s.allowIncomplete=true;
 for(int mode=0;mode<4;++mode) {
  s.nextMaxWrite=mode==0?0:7;s.nextWriteError=mode==1;
  s.nextDisconnectWrite=mode==2;s.nextWriteDelay=mode==3?20:0;
  auto writeStart=clockMs;s.post("{}");
  assert(!s.peer.open&&clockMs-writeStart<=1070);
  if(mode!=2)assert(clockMs-writeStart>=1000);
 }
 s.nextMaxWrite=size_t(-1);s.nextWriteError=s.nextDisconnectWrite=s.allowIncomplete=false;s.nextWriteDelay=0;
 s.normalGet();assert(s.code==200);
 std::cout << "integration bounded partial/zero/error/disconnect response writes passed\n";
 std::cout << "integration length framing/setup failure status passed\n";
}
