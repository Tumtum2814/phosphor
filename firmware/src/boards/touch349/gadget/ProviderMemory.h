#pragma once
#include <stddef.h>
namespace provider_memory {
constexpr size_t INTERNAL_RESERVE=24576;
struct Hooks {void*(*calloc)(size_t,size_t,bool);void(*free)(void*);size_t(*available)(bool largest);};
inline void* allocate(const Hooks& h,size_t n,size_t size,bool fallback){
 if(!n||!size||n>size_t(-1)/size)return nullptr;
 if(void*p=h.calloc(n,size,true))return p;
 const size_t bytes=n*size;
 if(!fallback||h.available(false)<INTERNAL_RESERVE||bytes>h.available(false)-INTERNAL_RESERVE||bytes>h.available(true))return nullptr;
 return h.calloc(n,size,false);
}
void* external(size_t bytes);
void release(void*);
// Bind once from the serialized worker. Only this task's mbedTLS allocations move.
bool bindTlsWorker();
bool tlsReady();
struct Deleter {template<class T>void operator()(T*p)const{if(p){p->~T();release(p);}}};
}
