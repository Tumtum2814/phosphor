#if defined(BOARD_TOUCH349) || defined(PROVIDER_HOST_TEST)
#include "NetworkApps.h"
#include "ProviderMemory.h"
#include "ProviderHttpExchange.h"
#include <Arduino.h>
#include <cstring>
#include <cstdio>
#include <new>
#include <time.h>
#include <memory>
#ifdef PROVIDER_HOST_TEST
#include <mutex>
#include <deque>
static std::mutex gate;
struct Guard {std::lock_guard<std::mutex> lock;Guard():lock(gate){}};
static std::deque<providers::Job> jobs;
static int64_t fixtureEpoch=1704067250;
#else
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/idf_additions.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
static SemaphoreHandle_t gate;
struct Guard {Guard(){xSemaphoreTake(gate,portMAX_DELAY);}~Guard(){xSemaphoreGive(gate);}};
static QueueHandle_t jobs;
static TaskHandle_t worker;
#endif
using namespace providers;
namespace {
struct Slot {uint32_t generation=0;bool active=false,busy=false,available=false;Snapshot result;};
#ifdef PROVIDER_HOST_TEST
Slot hostSlots[2];Slot* slots=hostSlots;
#else
Slot* slots=nullptr;
#endif
bool started=false,healthy=false;
const char* startupError="Network worker unavailable";
template<class T,class... A>T* externalNew(A&&...args){void*p=provider_memory::external(sizeof(T));return p?new(p)T(static_cast<A&&>(args)...):nullptr;}
int index(Service s){return s==Service::Spotify?0:1;}
uint32_t revision(Service s){return s==Service::Spotify?integrations::spotifyRevision():integrations::stockRevision();}
uint64_t clockMs(){
#ifdef PROVIDER_HOST_TEST
 return millis();
#else
 return uint64_t(esp_timer_get_time())/1000;
#endif
}
class Env final:public Environment {
public:
 uint64_t monotonicMs()override{return clockMs();} int64_t epoch()override{return NetworkApps_Epoch();}
 bool spotify(integrations::SpotifyConfig &c)override{return integrations::spotify(c);}
 bool stocks(integrations::StockConfig &c)override{return integrations::stocks(c);}
 bool current(const Job &j)override{bool live;{Guard lock;const auto&s=slots[index(j.service)];live=s.active&&s.generation==j.generation;}return live&&revision(j.service)==j.revision;}
 bool rotate(const char*t,uint32_t r)override{
#ifdef PROVIDER_HOST_TEST
  return integrations::updateSpotifyRefresh(t,r);
#else
  // NVS/cache-disable paths must run on an INTERNAL stack, never our PSRAM HTTPS stack.
  struct Save {const char*token;uint32_t revision;bool ok;SemaphoreHandle_t done;};
  Save save{t,r,false,xSemaphoreCreateBinary()};if(!save.done)return false;
  auto persist=[](void*arg){auto*s=static_cast<Save*>(arg);s->ok=integrations::updateSpotifyRefresh(s->token,s->revision);SemaphoreHandle_t done=s->done;xSemaphoreGive(done);vTaskDelete(nullptr);};
  if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<provider_memory::INTERNAL_RESERVE+6144||
     xTaskCreatePinnedToCore(persist,"provider-save",6144,&save,1,nullptr,0)!=pdPASS){vSemaphoreDelete(save.done);return false;}
  xSemaphoreTake(save.done,portMAX_DELAY);vSemaphoreDelete(save.done);return save.ok;
#endif
 }
} env;
#ifndef PROVIDER_HOST_TEST
// This adapter never reads before the request. TLS is fresh and CA/hostname
// verified; the exchange owns all bounded HTTP parsing and partial-write loops.
class ExchangeSource final:public provider_http::ExchangeSource {
 NetworkClientSecure& client;const Request& request;
public:
 ExchangeSource(NetworkClientSecure& c,const Request& r):client(c),request(r){}
 uint64_t nowMs()override{return clockMs();}
 bool permitted()override{return !request.permitted||request.permitted();}
 int available()override{return client.available();}
 int read(uint8_t* bytes,size_t count)override{return client.read(bytes,count);}
 size_t write(const uint8_t* bytes,size_t count)override{return client.write(bytes,count);}
 bool connected()override{return client.connected();}
 void waitOneMs()override{delay(1);}
};
class Https final:public Transport {
public: Response send(const Request &r)override{
  Response out;
  if(WiFi.status()!=WL_CONNECTED||time(nullptr)<1700000000)return out;
  if(!provider_memory::tlsReady()){out.code=-3;return out;}
  if(!provider_http::validRequest(r)||(r.permitted&&!r.permitted()))return out;
  NetworkClientSecure tls;
  // Stop before releasing response storage or destroying the TLS object on EVERY
  // exit, including connect failures/cancellation. No HTTPClient cleanup/predrain.
  struct Stop {NetworkClientSecure& client;~Stop(){client.stop();}};
  std::unique_ptr<char,decltype(&provider_memory::release)> body{
   static_cast<char*>(provider_memory::external(BODY_LIMIT+1)),&provider_memory::release};
  Stop stop{tls};
  if(!body){out.code=-2;return out;}
  tls.useBuiltinCACertBundle();tls.setHandshakeTimeout(8);tls.setTimeout(7000);
  if(!tls.connect(r.host.c_str(),443,7000))return out;
  // SDK connect sets its millisecond socket timeout; keep the explicit read/write
  // setting too. These are SDK idle timeouts, NOT an absolute bound on ssl_write.
  tls.setTimeout(7000);
  if(r.permitted&&!r.permitted())return out;
  ExchangeSource source(tls,r);
  auto result=provider_http::exchange(source,r,body.get(),BODY_LIMIT,clockMs());
  tls.stop(); // before copying/publishing or freeing any response storage
  if(result.error!=provider_http::Error::None){out.code=-2;return out;}
  out.code=result.status;out.retryAfter=result.retryAfter;
  out.body.assign(body.get(),result.size);return out;
 }
} transport;
#else
Transport *testTransport=nullptr;
#endif
Engine *engine=nullptr;
void process(const Job &job){
 if(!env.current(job)){Guard lock;auto&s=slots[index(job.service)];if(s.generation==job.generation)s.busy=false;return;}
 auto result=std::unique_ptr<Snapshot,provider_memory::Deleter>(externalNew<Snapshot>());
 if(!result){Guard lock;auto&s=slots[index(job.service)];if(!s.active||s.generation!=job.generation)return;s.busy=false;s.result.service=job.service;s.result.revision=job.revision;s.result.generation=job.generation;s.result.ready=false;snprintf(s.result.status,sizeof(s.result.status),"Worker memory unavailable");s.available=true;return;}
 bool ok;
#ifndef PROVIDER_HOST_TEST
 if(!provider_memory::tlsReady()){
  result->service=job.service;result->revision=job.revision;result->generation=job.generation;
  snprintf(result->status,sizeof(result->status),"TLS memory reserve/wrapper unavailable");ok=true;
 }else
#endif
 ok=engine&&engine->execute(job,*result);
 // Check revision outside lock; config never takes this lock. Rechecked by UI before adoption.
 bool current=ok&&revision(job.service)==result->revision;
 Guard lock;auto&s=slots[index(job.service)];if(s.generation!=job.generation||!s.active)return;
 s.busy=false;if(current){s.result=*result;s.available=true;}
}
#ifndef PROVIDER_HOST_TEST
void run(void*){provider_memory::bindTlsWorker();Job job;for(;;){if(xQueueReceive(jobs,&job,portMAX_DELAY)==pdTRUE)process(job);}}
#endif
}
int64_t NetworkApps_Epoch(){
#ifdef PROVIDER_HOST_TEST
 return fixtureEpoch;
#else
 return time(nullptr);
#endif
}
void NetworkApps_Begin(){
 if(started)return;started=true;
#ifndef PROVIDER_HOST_TEST
 gate=xSemaphoreCreateMutex();if(!gate){startupError="Network mutex unavailable";return;}
 slots=static_cast<Slot*>(provider_memory::external(sizeof(Slot)*2));
 if(!slots){startupError="Provider PSRAM unavailable";vSemaphoreDelete(gate);gate=nullptr;return;}
 for(int i=0;i<2;++i)new(&slots[i])Slot{};
 jobs=xQueueCreate(4,sizeof(Job));
 if(jobs)engine=externalNew<Engine>(transport,env);
 if(engine)healthy=xTaskCreatePinnedToCoreWithCaps(run,"provider-https",16384,nullptr,1,&worker,0,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)==pdPASS;
 if(!healthy){
  startupError="Provider memory/task unavailable";
  if(engine){engine->~Engine();provider_memory::release(engine);engine=nullptr;}
  if(jobs){vQueueDelete(jobs);jobs=nullptr;}
  for(int i=0;i<2;++i)slots[i].~Slot();provider_memory::release(slots);slots=nullptr;
  vSemaphoreDelete(gate);gate=nullptr;
 }
#else
 healthy=true;if(testTransport)engine=new Engine(*testTransport,env);
#endif
}
void NetworkApps_Enter(Service service){
 NetworkApps_Begin();
#ifndef PROVIDER_HOST_TEST
 if(!gate||!slots)return;
#endif
 Guard lock;auto&s=slots[index(service)];++s.generation;s.active=true;s.busy=false;s.available=true;s.result=Snapshot{};s.result.service=service;s.result.generation=s.generation;s.result.revision=revision(service);snprintf(s.result.status,sizeof(s.result.status),"%s",healthy?"Loading - setup needed if not configured":startupError);
}
void NetworkApps_Exit(Service service){
#ifndef PROVIDER_HOST_TEST
 if(!gate||!slots)return;
#endif
 Guard lock;auto&s=slots[index(service)];++s.generation;s.active=false;s.busy=false;s.available=false;s.result=Snapshot{};
}
bool NetworkApps_Submit(Service service,Action action,const char*target,const char*device){
#ifndef PROVIDER_HOST_TEST
 if(!gate||!slots||!healthy)return false;
#endif
 Job job;job.service=service;job.action=action;job.revision=revision(service);
 snprintf(job.target,sizeof(job.target),"%s",target?target:"");snprintf(job.device,sizeof(job.device),"%s",device?device:"");
 Guard lock;auto&s=slots[index(service)];if(!s.active||s.busy||!healthy)return false;job.generation=s.generation;
#ifdef PROVIDER_HOST_TEST
 if(jobs.size()>=4)return false;jobs.push_back(job);
#else
 if(xQueueSend(jobs,&job,0)!=pdTRUE){snprintf(s.result.status,sizeof(s.result.status),"Network queue busy - retry");s.available=true;return false;}
#endif
 s.busy=true;return true;
}
bool NetworkApps_Read(Service service,Snapshot &out){
#ifndef PROVIDER_HOST_TEST
 if(!gate||!slots){out=Snapshot{};out.service=service;snprintf(out.status,sizeof(out.status),"%s",startupError);return true;}
#endif
 uint32_t rev=revision(service);Guard lock;auto&s=slots[index(service)];if(!s.active)return false;
 if(s.result.revision!=rev){s.result=Snapshot{};s.result.service=service;s.result.revision=rev;s.result.generation=s.generation;snprintf(s.result.status,sizeof(s.result.status),"Configuration changed - refresh");s.available=true;}
 if(!s.available)return false;out=s.result;s.available=false;return true;
}
bool NetworkApps_Busy(Service service){
#ifndef PROVIDER_HOST_TEST
 if(!gate||!slots)return false;
#endif
 Guard lock;return slots[index(service)].busy;
}
#ifdef PROVIDER_HOST_TEST
void NetworkApps_TestEpoch(int64_t value){fixtureEpoch=value;}
void NetworkApps_TestTransport(Transport*t){delete engine;engine=nullptr;testTransport=t;started=false;NetworkApps_Begin();}
void NetworkApps_TestStep(){Job j;{Guard lock;if(jobs.empty())return;j=jobs.front();jobs.pop_front();}process(j);}
void NetworkApps_TestSeed(Service service,const Snapshot &snapshot){Guard lock;auto&s=slots[index(service)];s.result=snapshot;s.result.service=service;s.result.revision=revision(service);s.result.generation=s.generation;s.available=true;}
#endif
#endif
