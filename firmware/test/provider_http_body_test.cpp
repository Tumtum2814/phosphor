#include "ProviderHttpBody.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
using namespace provider_http;
struct Fake final: Source {
 std::string bytes; size_t pos=0, split=0; uint64_t clock=0, start=0, cancelAt=UINT64_MAX;
 bool open=true, zeroRead=false, drip=false; unsigned wait=0;uint64_t lastRead=UINT64_MAX;
 size_t maxRead=SIZE_MAX;uint64_t readCost=0;
 explicit Fake(std::string s=""):bytes(s){}
 uint64_t nowMs()override{return clock;}
 bool permitted()override{return clock-start<cancelAt;}
 int available()override {if(drip&&lastRead==clock)return 0;size_t end=split&&clock==start?split:bytes.size();return int(end>pos?end-pos:0);}
 int read(uint8_t*b,size_t n)override {if(zeroRead)return 0;n=std::min(n,size_t(available()));n=std::min(n,maxRead);memcpy(b,bytes.data()+pos,n);pos+=n;lastRead=clock;clock+=readCost;return int(n);}
 bool connected()override{return open||pos<bytes.size();}
 void waitOneMs()override {++clock;++wait;assert(wait<=15001);}
};
int main(){char out[65]={};Fake f;auto r=readBody(f,Framing::Length,1,out,64,0);
 assert(r.error==Error::Timeout);assert(f.clock==15000);puts("body absolute deadline PASS");
 for(size_t split=0;split<=5;++split){Fake v("hello");v.split=split;
  auto got=readBody(v,Framing::Length,5,out,64,0);assert(got.error==Error::None);assert(got.size==5);assert(std::string(out)=="hello");}
 Fake closed("hello");closed.open=false;r=readBody(closed,Framing::Close,0,out,64,0);assert(r.error==Error::None&&r.size==5);
 Fake truncated("hi");truncated.open=false;r=readBody(truncated,Framing::Length,3,out,64,0);assert(r.error==Error::Truncated);
 Fake cancel;cancel.cancelAt=10;r=readBody(cancel,Framing::Length,1,out,64,0);assert(r.error==Error::Cancelled&&cancel.clock==10);
 Fake overflow;r=readBody(overflow,Framing::Length,65,out,64,0);assert(r.error==Error::Overflow);
 puts("length/close/split/cancel/overflow PASS");
 const std::string chunk="2;foo=bar;quoted=\"a\\\"b\"\r\nhe\r\n3\r\nllo\r\n0\r\nX-Foo: bar\r\n\r\n";
 for(size_t split=0;split<=chunk.size();++split){for(size_t quantum:{size_t(1),SIZE_MAX}){Fake v(chunk);v.split=split;v.maxRead=quantum;auto got=readBody(v,Framing::Chunked,0,out,64,0);assert(got.error==Error::None&&got.size==5&&std::string(out)=="hello");}}
 for(size_t split=0;split<=5;++split){Fake v("hello");v.split=split;v.open=false;r=readBody(v,Framing::Close,0,out,64,0);assert(r.error==Error::None&&r.size==5&&std::string(out)=="hello");}
 for(const auto& text: {"", "1", "1\r", "1\r\nx", "1\r\nx\r\n0\r\nX: y"}){Fake v(text);auto got=readBody(v,Framing::Chunked,0,out,64,0);assert(got.error==Error::Timeout&&v.clock==15000);}
 for(const auto& text: {"Z\r\n", "1\nx", "1\r\nxX", "0\r\nBad\r\n\r\n", "1;=x\r\nx\r\n0\r\n\r\n", "1;x=\"bad\r\n", "0\r\nContent-Length: 1\r\n\r\n"}){Fake v(text);v.open=false;auto got=readBody(v,Framing::Chunked,0,out,64,0);assert(got.error==Error::Malformed);}
 Fake huge("FFFFFFFFFFFFFFFFF\r\n");r=readBody(huge,Framing::Chunked,0,out,64,0);assert(r.error==Error::Overflow);
 Fake full("41\r\n");r=readBody(full,Framing::Chunked,0,out,64,0);assert(r.error==Error::Overflow);
 Fake line(std::string(1100,'1'));r=readBody(line,Framing::Chunked,0,out,64,0);assert(r.error==Error::Malformed);
 puts("chunked splits/extensions/trailers/stalls/malformed/limits PASS");
 Framing mode;uint64_t length=99;
 assert(framing("chunked","",mode,length)&&mode==Framing::Chunked);
 assert(framing(" ChUnKeD\t","",mode,length)&&mode==Framing::Chunked);
 assert(framing(""," 42\t",mode,length)&&mode==Framing::Length&&length==42);
 assert(framing("","0",mode,length)&&mode==Framing::Length&&length==0);
 assert(framing("","",mode,length)&&mode==Framing::Close);
 for(const auto& te:{"gzip", "gzip, chunked", "chunked, chunked", "chunked;foo", "identity"})assert(!framing(te,"",mode,length));
 for(const auto& cl:{"-1", "+1", "1x", "1, 1", "18446744073709551616", " "})assert(!framing("",cl,mode,length));
 assert(!framing("chunked","3",mode,length));
 puts("strict HTTPClient-collected framing headers PASS");
 for(Framing kind:{Framing::Length,Framing::Close,Framing::Chunked}){
  Fake idle;auto got=readBody(idle,kind,1,out,64,0);assert(got.error==Error::Timeout&&idle.clock==15000);
  Fake zero("a");zero.zeroRead=true;got=readBody(zero,kind,1,out,64,0);assert(got.error==Error::Timeout&&zero.clock==15000);
  Fake stopped;stopped.cancelAt=7;got=readBody(stopped,kind,1,out,64,0);assert(got.error==Error::Cancelled&&stopped.clock==7);
 }
 for(const auto& prefix:{"", "1", "1\r\na", "1\r\na\r\n0\r\nX: y"}){
  Fake v(prefix);v.cancelAt=11;r=readBody(v,Framing::Chunked,0,out,64,0);assert(r.error==Error::Cancelled&&v.clock==11);
  Fake eof(prefix);eof.open=false;r=readBody(eof,Framing::Chunked,0,out,64,0);assert(r.error==Error::Truncated);
 }
 for(uint64_t start:{uint64_t(UINT32_MAX)-3,UINT64_MAX-3}){Fake v;v.clock=v.start=start;r=readBody(v,Framing::Close,0,out,64,start);assert(r.error==Error::Timeout&&v.clock-start==15000);}
 Fake slow(std::string(20000,'x'));slow.drip=true;slow.maxRead=1;char large[49153];r=readBody(slow,Framing::Length,20000,large,49152,0);assert(r.error==Error::Timeout&&slow.clock==15000);
 Fake exact(std::string(49152,'x'));exact.open=false;r=readBody(exact,Framing::Close,0,large,49152,0);assert(r.error==Error::None&&r.size==49152&&large[49152]==0);
 Fake excess(std::string(49153,'x'));excess.open=false;r=readBody(excess,Framing::Close,0,large,49152,0);assert(r.error==Error::Overflow);
 std::string trailers="0\r\n";for(int i=0;i<3000;++i)trailers+="X: foo\r\n";trailers+="\r\n";Fake many(trailers);r=readBody(many,Framing::Chunked,0,out,64,0);assert(r.error==Error::Malformed);
 Fake finishing("x");finishing.readCost=15000;r=readBody(finishing,Framing::Length,1,out,64,0);assert(r.error==Error::Timeout);
 Fake cancelledLast("x");cancelledLast.readCost=1;cancelledLast.cancelAt=1;r=readBody(cancelledLast,Framing::Length,1,out,64,0);assert(r.error==Error::Cancelled);
 puts("all framing stalls/zero reads/cancellation/EOF/clock wrap/trickle/49KB PASS");
}
