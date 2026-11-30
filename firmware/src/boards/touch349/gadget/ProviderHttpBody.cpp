#include "ProviderHttpBody.h"
#include <algorithm>
#include <cstring>
namespace provider_http {
namespace {
bool token(unsigned char c){return (c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c&&std::strchr("!#$%&'*+-.^_`|~",c));}
char lower(char c){return c>='A'&&c<='Z'?char(c+('a'-'A')):c;}
bool equal(const char* a,const char* b){while(*a&&*b){if(lower(*a++)!=lower(*b++))return false;}return !*a&&!*b;}
bool extensions(const char* p){
 while(*p){
  while(*p==' '||*p=='\t')++p;
  if(*p++!=';')return false;
  while(*p==' '||*p=='\t')++p;
  const char* begin=p;while(token(*p))++p;if(p==begin)return false;
  while(*p==' '||*p=='\t')++p;
  if(*p=='='){
   ++p;while(*p==' '||*p=='\t')++p;
   if(*p=='"'){
    ++p;
    while(*p&&*p!='"'){unsigned char c=*p++;if(c=='\\'){if(!*p)return false;c=*p++;}if((c<32&&c!='\t')||c==127)return false;}
    if(*p++!='"')return false;
   }else{begin=p;while(token(*p))++p;if(p==begin)return false;}
  }
 }
 return true;
}
struct Reader {
 Source& s; char* out; size_t cap, size=0; uint64_t start; Error error=Error::None;
 size_t metadata=0;
 bool bad(){error=Error::Malformed;return false;}
 bool byte(uint8_t& b){int n=receive(&b,1);if(!n)error=Error::Truncated;return n>0;}
 bool line(char* text,size_t limit){
  size_t n=0;uint8_t c;
  while(byte(c)){
   if(++metadata>16384)return bad();
   if(c=='\r'){if(!byte(c))return false;if(++metadata>16384||c!='\n')return bad();text[n]=0;return true;}
   if(c=='\n'||c==0||c==127||(c<32&&c!='\t')||n+1>=limit)return bad();
   text[n++]=char(c);
  }
  return false;
 }
 bool chunked(){
  char text[1025];
  for(;;){
   if(!line(text,sizeof(text)))return false;
   const char* p=text;uint64_t count=0;bool digits=false;
   while((*p>='0'&&*p<='9')||(lower(*p)>='a'&&lower(*p)<='f')){
    unsigned v=*p<='9'?unsigned(*p-'0'):unsigned(lower(*p)-'a'+10);
    if(count>(UINT64_MAX-v)/16){error=Error::Overflow;return false;}
    count=count*16+v;++p;digits=true;
   }
   if(!digits||!extensions(p))return bad();
   if(!count){
    while(line(text,sizeof(text))){
     if(!*text)return true;
     char* colon=std::strchr(text,':');if(!colon||colon==text)return bad();
     for(char* q=text;q<colon;++q)if(!token(*q))return bad();
     *colon=0;
     if(equal(text,"Content-Length")||equal(text,"Transfer-Encoding")||equal(text,"Trailer"))return bad();
    }
    return false;
   }
   if(!data(count))return false;
   uint8_t c;if(!byte(c))return false;if(c!='\r')return bad();if(!byte(c))return false;if(c!='\n')return bad();
  }
 }
 bool live(){if(!s.permitted()){error=Error::Cancelled;return false;}if(s.nowMs()-start>=BODY_TIMEOUT_MS){error=Error::Timeout;return false;}return true;}
 // 0 means clean socket EOF, -1 error, positive bytes read.
 int receive(uint8_t* dst,size_t count){
  for(;;){
   if(!live())return -1;
   int avail=s.available();
   if(avail>0){int n=s.read(dst,std::min(count,size_t(avail)));if(!live())return -1;if(n>0)return n;}
   // Drain buffered TLS bytes even when connected() is already false. A zero
   // read with a connected socket is not EOF and must still hit the deadline.
   if(!s.connected()&&s.available()<=0)return 0;
   s.waitOneMs();
  }
 }
 bool data(uint64_t count){
  if(count>cap-size){error=Error::Overflow;return false;}
  while(count){int n=receive(reinterpret_cast<uint8_t*>(out+size),size_t(count));if(n<=0){if(!n)error=Error::Truncated;return false;}size+=size_t(n);count-=uint64_t(n);out[size]=0;}
  if(error==Error::None&&!live())return false;
  return true;
 }
};
}
bool framing(const char* te, const char* cl, Framing& mode, uint64_t& length) {
 length=0;
 if(*te){
  if(*cl)return false;
  while(*te==' '||*te=='\t')++te;
  const char* expected="chunked";
  while(*expected)if(lower(*te++)!=*expected++)return false;
  while(*te==' '||*te=='\t')++te;
  if(*te)return false;
  mode=Framing::Chunked;return true;
 }
 if(*cl){
  while(*cl==' '||*cl=='\t')++cl;
  const char* begin=cl;
  while(*cl>='0'&&*cl<='9'){
   unsigned v=unsigned(*cl++-'0');if(length>(UINT64_MAX-v)/10)return false;length=length*10+v;
  }
  if(cl==begin)return false;
  while(*cl==' '||*cl=='\t')++cl;
  if(*cl)return false;
  mode=Framing::Length;return true;
 }
 mode=Framing::Close;return true;
}
Result readBody(Source& s, Framing mode, uint64_t length, char* out, size_t cap, uint64_t start) {
 Reader r{s,out,cap,0,start,Error::None};out[0]=0;
 if(!r.live())return {r.error,0};
 if(mode==Framing::Length)r.data(length);
 else if(mode==Framing::Close){
  for(;;){
   uint8_t extra;size_t room=cap-r.size;
   auto* dst=room?reinterpret_cast<uint8_t*>(out+r.size):&extra;
   int n=r.receive(dst,room?std::min(room,size_t(1024)):1);
   if(n<=0)break;
   if(!room){r.error=Error::Overflow;break;}
   r.size+=size_t(n);out[r.size]=0;
  }
 }else r.chunked();
 if(r.error==Error::None)r.live();
 return {r.error,r.size};
}
}
