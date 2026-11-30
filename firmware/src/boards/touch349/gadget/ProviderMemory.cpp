#if defined(BOARD_TOUCH349) || defined(PROVIDER_HOST_TEST)
#include "ProviderMemory.h"
#ifdef PROVIDER_HOST_TEST
#include <cstdlib>
namespace provider_memory {
void* external(size_t bytes){return calloc(1,bytes);}
void release(void*p){free(p);}
bool bindTlsWorker(){return true;}
bool tlsReady(){return true;}
}
#else
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
extern "C" void* __real_esp_mbedtls_mem_calloc(size_t,size_t);
extern "C" void* esp_mbedtls_mem_calloc(size_t,size_t);
namespace {
std::atomic<TaskHandle_t> tlsOwner{nullptr};
std::atomic<bool> wrapped{false};
void* capsCalloc(size_t n,size_t size,bool ext){return heap_caps_calloc(n,size,(ext?MALLOC_CAP_SPIRAM:MALLOC_CAP_INTERNAL)|MALLOC_CAP_8BIT);}
size_t available(bool largest){return largest?heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT):heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);}
const provider_memory::Hooks hooks{capsCalloc,heap_caps_free,available};
}
extern "C" void* __wrap_esp_mbedtls_mem_calloc(size_t n,size_t size){
 if(tlsOwner.load()&&xTaskGetCurrentTaskHandle()==tlsOwner.load()){wrapped.store(true);return provider_memory::allocate(hooks,n,size,true);}
 return __real_esp_mbedtls_mem_calloc(n,size);
}
namespace provider_memory {
void* external(size_t bytes){return allocate(hooks,1,bytes,false);}
void release(void*p){heap_caps_free(p);}
bool bindTlsWorker(){
 tlsOwner=xTaskGetCurrentTaskHandle();
 wrapped.store(false);void*p=esp_mbedtls_mem_calloc(1,1);bool ok=p&&wrapped.load();release(p);return ok;
}
bool tlsReady(){return tlsOwner.load()==xTaskGetCurrentTaskHandle()&&wrapped.load()&&available(false)>=INTERNAL_RESERVE;}
}
#endif
#endif
