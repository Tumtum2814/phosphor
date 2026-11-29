#include "Assets.h"
#include <esp_partition.h>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <vector>
HostSerial Serial;
static esp_partition_t partition={4096,4096};
static std::vector<uint8_t> flash(4096,255);
static uint8_t *mapping=nullptr;
static bool fail_map=false,fail_write=false;
static unsigned unmaps=0;
static uint32_t borrowed_generation=0;
const esp_partition_t *esp_partition_find_first(int,esp_partition_subtype_t,const char*){return &partition;}
esp_err_t esp_partition_read(const esp_partition_t*,size_t off,void *p,size_t n){assert(off+n<=flash.size());memcpy(p,flash.data()+off,n);return ESP_OK;}
esp_err_t esp_partition_mmap(const esp_partition_t*,size_t off,size_t n,int,const void **p,esp_partition_mmap_handle_t *h){
  if(fail_map)return -1;
  assert(!mapping);mapping=static_cast<uint8_t*>(std::malloc(n));assert(mapping);memcpy(mapping,flash.data()+off,n);*p=mapping;*h=1;return ESP_OK;
}
void esp_partition_munmap(esp_partition_mmap_handle_t){
  // Invalidation must already be observable while the platform releases memory.
  assert(!assets::ok());assert(assets::generation()!=borrowed_generation);
  assert(!assets::find("p004"));assert(!strcmp(assets::version(),""));
  std::free(mapping);mapping=nullptr;++unmaps;
}
esp_err_t esp_partition_erase_range(const esp_partition_t*,size_t off,size_t n){assert(off+n<=flash.size());memset(flash.data()+off,255,n);return ESP_OK;}
esp_err_t esp_partition_write(const esp_partition_t*,size_t off,const void *p,size_t n){if(fail_write)return -1;assert(off+n<=flash.size());memcpy(flash.data()+off,p,n);return ESP_OK;}
static std::vector<uint8_t> pack(){
  std::vector<uint8_t> b(64,0);memcpy(b.data(),"PHPK",4);b[4]=1;b[6]=1;b[8]=64;memcpy(b.data()+12,"test",4);
  memcpy(b.data()+28,"p004",4);b[52]=60;b[56]=4;b[60]=42;return b;
}
int main(){
  auto bytes=pack();memcpy(flash.data(),bytes.data(),bytes.size());
  uint32_t initial=assets::generation();assert(!assets::ok());assert(assets::begin());
  assert(assets::generation()!=initial);borrowed_generation=assets::generation();
  assert(assets::begin()&&assets::generation()==borrowed_generation);
  uint32_t size=0;const uint8_t *borrowed=assets::find("p004",&size);assert(size==4&&borrowed[0]==42);
  assert(assets::writeBegin());assert(unmaps==1&&!assets::ok());
  uint32_t invalidated=assets::generation();assert(invalidated!=borrowed_generation);
  fail_write=true;assert(!assets::write(bytes.data(),bytes.size()));assert(!assets::writeEnd());
  assert(!assets::ok()&&!assets::find("p004")&&assets::generation()==invalidated);
  assert(!assets::begin());assert(assets::generation()==invalidated); // erased/failed replacement
  fail_write=false;assert(assets::writeBegin());assert(assets::write(bytes.data(),bytes.size()));assert(assets::writeEnd());
  assert(!assets::ok()&&assets::generation()==invalidated);
  fail_map=true;assert(!assets::begin());assert(!assets::ok()&&assets::generation()==invalidated);
  fail_map=false;assert(assets::begin());assert(assets::generation()!=invalidated);
  borrowed_generation=assets::generation();assert(assets::find("p004",&size)[0]==42);
  assert(assets::writeBegin());assert(unmaps==2&&!assets::ok());
  assert(assets::writeBegin());assert(unmaps==2); // no live mapping to invalidate twice
  std::cout<<"Actual Assets.cpp mapping generation, pre-munmap invalidation, failed upload/map, replacement recovery PASS\n";
}
