#include "ProviderMemory.h"
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <limits>
static size_t freeInternal=35672,largestInternal=20000;static int extCalls,intCalls,live;static bool failExternal=false;
static void* alloc(size_t n,size_t s,bool ext){if(ext){++extCalls;if(failExternal)return nullptr;}else ++intCalls;void*p=calloc(n,s);if(p)++live;return p;}
static void fixtureRelease(void*p){if(p){--live;free(p);}}
static size_t available(bool largest){return largest?largestInternal:freeInternal;}
int main(){using namespace provider_memory;Hooks h{alloc,fixtureRelease,available};
 void*p=allocate(h,1,49153,false);assert(p&&extCalls==1&&intCalls==0);fixtureRelease(p);
 failExternal=false;p=allocate(h,1,16384,false);assert(p&&extCalls==2&&intCalls==0);fixtureRelease(p);
 failExternal=true;p=allocate(h,1,49153,false);assert(!p&&intCalls==0);
 p=allocate(h,1,16384,true);assert(!p&&intCalls==0); // Preserve 24 KiB internal reserve at observed heap.
 freeInternal=100000;largestInternal=70000;p=allocate(h,1,16384,true);assert(p&&intCalls==1);fixtureRelease(p);
 largestInternal=8000;p=allocate(h,1,16384,true);assert(!p);
 int calls=extCalls+intCalls;p=allocate(h,std::numeric_limits<size_t>::max(),2,true);assert(!p&&calls==extCalls+intCalls);
 assert(!allocate(h,0,10,true));assert(live==0);puts("provider memory policy: observed heap, external failure, fallback, fragmentation, overflow, no leaks PASS");}
