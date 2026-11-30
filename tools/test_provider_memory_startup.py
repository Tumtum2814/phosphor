#!/usr/bin/env python3
"""Execute actual embedded startup/failure paths with hardware-only doubles."""
import pathlib,subprocess
root=pathlib.Path(__file__).resolve().parents[1]
g=root/'firmware/src/boards/touch349/gadget'
out=pathlib.Path.home()/'.hermes/cache/scratch/provider-memory-host';out.mkdir(exist_ok=True)
common=r'''#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <cassert>
using std::size_t;
using String=std::string;
class Stream{public:virtual ~Stream()=default;virtual size_t write(uint8_t)=0;virtual size_t write(const uint8_t*,size_t)=0;virtual int available()=0;virtual int read()=0;virtual int peek()=0;virtual void flush()=0;};
inline bool online=false,tlsAlive=false,allow=true,cancelOnConnect=false,connectOk=true;
inline int connects=0,stops=0;inline std::string tlsSent;inline std::string tlsReply="HTTP/1.1 204 No Content\r\n\r\n";inline size_t tlsPos=0;
constexpr int WL_CONNECTED=3;struct Wifi{int status(){return online?WL_CONNECTED:0;}};inline Wifi WiFi;
class NetworkClient{public:int available(){return 0;}int read(uint8_t*,size_t){return 0;}bool connected(){return false;}};
inline void delay(unsigned){}
class NetworkClientSecure:public NetworkClient{bool ca=false;public:
 void useBuiltinCACertBundle(){ca=true;}void setHandshakeTimeout(int t){assert(t==8);}void setTimeout(int t){assert(t==7000);}
 bool connect(const char* host,int port,int timeout){assert(ca&&port==443&&timeout==7000);assert(!strcmp(host,"api.spotify.com"));++connects;if(cancelOnConnect)allow=false;tlsAlive=connectOk;return connectOk;}
 size_t write(const uint8_t* b,size_t n){assert(tlsAlive&&allow);tlsSent.append((const char*)b,n);return n;}
 int available(){return int(tlsReply.size()-tlsPos);}int read(uint8_t* b,size_t n){assert(!tlsSent.empty());n=std::min(n,tlsReply.size()-tlsPos);memcpy(b,tlsReply.data()+tlsPos,n);tlsPos+=n;return int(n);}
 bool connected(){return tlsAlive;}void stop(){++stops;tlsAlive=false;}};
using SemaphoreHandle_t=void*;using TaskHandle_t=void*;using QueueHandle_t=void*;
inline int live=0,taskCalls=0;inline bool failMutex=false;inline bool failExternal=false;inline bool taskSuccess=false;inline unsigned taskCaps=0;
inline void* resource(){++live;return malloc(1);}inline void destroy(void*p){if(p){--live;free(p);}}
inline SemaphoreHandle_t xSemaphoreCreateMutex(){return failMutex?nullptr:resource();}
inline SemaphoreHandle_t xSemaphoreCreateBinary(){return resource();}
inline void vSemaphoreDelete(void*p){destroy(p);}inline int xSemaphoreTake(void*p,int){assert(p);return 1;}inline void xSemaphoreGive(void*p){assert(p);}
inline void* xQueueCreate(int,int){return resource();}inline void vQueueDelete(void*p){destroy(p);}inline int xQueueReceive(void*,void*,int){return 0;}inline int xQueueSend(void*,void*,int){return 0;}
constexpr int pdPASS=1,pdTRUE=1,portMAX_DELAY=100;
constexpr unsigned MALLOC_CAP_SPIRAM=1,MALLOC_CAP_INTERNAL=2,MALLOC_CAP_8BIT=4;
inline int xTaskCreatePinnedToCoreWithCaps(void(*)(void*),const char*,int bytes,void*,int,void**,int,unsigned caps){assert(bytes==16384);++taskCalls;taskCaps=caps;return taskSuccess?1:0;}
inline int xTaskCreatePinnedToCore(void(*)(void*),const char*,int,void*,int,void**,int){return 0;}inline void vTaskDelete(void*){}
inline size_t heap_caps_get_free_size(unsigned){return 35672;}inline int64_t esp_timer_get_time(){return 0;}
'''
# std::string lacks Arduino String::toInt.
common=common.replace('using String=std::string;','struct String:std::string{using std::string::string;long toInt()const{return 0;}};')
(out/'stubs.h').write_text(common)
(out/'HTTPClient.h').unlink(missing_ok=True)  # Never mask an accidental SDK HTTP dependency.
for header in ['Arduino.h','WiFi.h','NetworkClientSecure.h','esp_heap_caps.h','esp_timer.h','freertos/FreeRTOS.h','freertos/task.h','freertos/idf_additions.h','freertos/queue.h','freertos/semphr.h']:
 p=out/header;p.parent.mkdir(exist_ok=True);p.write_text('#include "stubs.h"\n')
source=r'''
#include "NetworkApps.cpp"
#include <cstdio>
namespace provider_memory {void* external(size_t n){if(failExternal)return nullptr;void*p=calloc(1,n);if(p)++live;return p;}void release(void*p){assert(!tlsAlive);destroy(p);}bool bindTlsWorker(){return true;}bool tlsReady(){return true;}}
namespace integrations {bool spotify(SpotifyConfig&){return false;}bool stocks(StockConfig&){return false;}uint32_t spotifyRevision(){return 1;}uint32_t stockRevision(){return 1;}bool updateSpotifyRefresh(const char*,uint32_t){return false;}}
namespace providers {bool Engine::execute(Job,Snapshot&){return false;}}
int main(int argc,char**argv){int mode=argc>1?atoi(argv[1]):0;failMutex=mode==1;failExternal=mode==2;taskSuccess=mode==3;
 if(mode==4){
  online=true;Request r;r.host="api.spotify.com";r.path="/v1/me/player/pause";r.method="PUT";r.permitted=[](){return allow;};
  auto response=transport.send(r);assert(response.code==204&&!tlsAlive&&live==0&&connects==1&&stops>=1);assert(tlsSent.find("Connection: close\r\n")!=std::string::npos);
  tlsSent.clear();tlsPos=0;cancelOnConnect=true;allow=true;int prior=stops;
  response=transport.send(r);assert(response.code<0&&tlsSent.empty()&&!tlsAlive&&live==0&&stops>prior&&connects==2);
  cancelOnConnect=false;allow=true;r.path="/x\r\nInjected: x";response=transport.send(r);assert(response.code<0&&connects==2&&live==0);
  r.path="/v1/me/player";connectOk=false;prior=stops;response=transport.send(r);assert(response.code<0&&connects==3&&stops>prior&&!tlsAlive&&live==0);
  puts("actual HTTPS adapter CA setup/pre-command cancellation/stop-before-free PASS (TLS double)");return 0;
 }
 if(mode==3){
  NetworkApps_Enter(Service::Spotify);assert(healthy&&slots&&engine&&jobs&&gate);
  Job j;j.service=Service::Spotify;j.revision=1;j.generation=slots[0].generation;
  NetworkApps_Exit(Service::Spotify);int before=live;process(j);assert(live==before); // cancelled: no allocation/send
  NetworkApps_Enter(Service::Spotify);j.generation=slots[0].generation;slots[0].busy=true;failExternal=true;process(j);
  Snapshot s;assert(NetworkApps_Read(Service::Spotify,s));assert(strstr(s.status,"Worker memory unavailable"));assert(!NetworkApps_Busy(Service::Spotify));assert(live==before);
  engine->~Engine();provider_memory::release(engine);vQueueDelete(jobs);for(int i=0;i<2;++i)slots[i].~Slot();provider_memory::release(slots);vSemaphoreDelete(gate);assert(live==0);
  puts("actual embedded cancellation/per-job PSRAM failure/no leaks PASS");return 0;
 }
 NetworkApps_Enter(Service::Spotify);assert(!NetworkApps_Busy(Service::Spotify));assert(!NetworkApps_Submit(Service::Spotify,Action::Poll));
 Snapshot s;assert(NetworkApps_Read(Service::Spotify,s));assert(strstr(s.status,mode==1?"mutex":mode==2?"PSRAM":"memory/task"));
 NetworkApps_Exit(Service::Spotify);assert(!slots&&!engine&&!jobs);assert(live==0);
 assert(!env.rotate("fixture-refresh",1));assert(live==0); // Save-task failure releases its semaphore.
 if(mode==0){assert(taskCalls==1);assert(taskCaps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));}
 puts("actual embedded startup cleanup/null-gate/task-failure PASS");}
'''
(out/'test.cpp').write_text(source)
subprocess.run(['c++','-std=c++17','-DBOARD_TOUCH349','-fsanitize=address,undefined','-I'+str(out),'-I'+str(g),str(out/'test.cpp'),str(g/'ProviderHttpBody.cpp'),str(g/'ProviderHttpExchange.cpp'),'-o',str(out/'test')],check=True)
for mode in range(5):subprocess.run([str(out/'test'),str(mode)],check=True,env={**__import__('os').environ,'ASAN_OPTIONS':'detect_leaks=0'})
