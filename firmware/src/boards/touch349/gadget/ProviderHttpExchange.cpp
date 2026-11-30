#include "ProviderHttpExchange.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
namespace provider_http {
namespace {
bool token(unsigned char c){return (c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c&&std::strchr("!#$%&'*+-.^_`|~",c));}
char lower(char c){return c>='A'&&c<='Z'?char(c+32):c;}
bool equal(const char* a,const char* b){while(*a&&*b)if(lower(*a++)!=lower(*b++))return false;return !*a&&!*b;}
bool value(const std::string& s){for(unsigned char c:s)if(c<32||c>126)return false;return true;}
struct Exchange {
 ExchangeSource& s;uint64_t start;ExchangeResult result;size_t metadata=0,headers=0;
 bool fail(Error e){result.error=e;return false;}
 bool live(){if(!s.permitted())return fail(Error::Cancelled);if(s.nowMs()-start>=BODY_TIMEOUT_MS)return fail(Error::Timeout);return true;}
 bool write(const char* data,size_t size){
  while(size){
   if(!live())return false;
   // Limit individual calls as well as checking between partial/zero writes.
   size_t ask=std::min(size,size_t(1024));size_t n=s.write(reinterpret_cast<const uint8_t*>(data),ask);
   if(!live())return false;
   if(n>ask)return fail(Error::Malformed);
   if(n){data+=n;size-=n;}
   else {if(!s.connected())return fail(Error::Truncated);s.waitOneMs();}
  }
  return live();
 }
 bool text(const char* p){return write(p,std::strlen(p));}
 bool byte(uint8_t& c){
  for(;;){
   if(!live())return false;
   if(s.available()>0){int n=s.read(&c,1);if(!live())return false;if(n==1){if(++metadata>16384)return fail(Error::Overflow);return true;}if(n>1)return fail(Error::Malformed);}
   if(!s.connected()&&s.available()<=0)return fail(Error::Truncated);
   s.waitOneMs();
  }
 }
 bool line(char* p){
  size_t n=0;uint8_t c;
  while(byte(c)){
   if(c=='\r'){if(!byte(c))return false;if(c!='\n')return fail(Error::Malformed);p[n]=0;return true;}
   if(c=='\n'||c==0||c==127||(c<32&&c!='\t'))return fail(Error::Malformed);
   if(n==1024)return fail(Error::Overflow);
   p[n++]=char(c);
  }
  return false;
 }
 bool head(Framing& mode,uint64_t& length){
  char linebuf[1025];unsigned interim=0;
  for(;;){
   if(!line(linebuf))return false;
   size_t size=std::strlen(linebuf);
   if(size<13||(std::strncmp(linebuf,"HTTP/1.1 ",9)&&std::strncmp(linebuf,"HTTP/1.0 ",9))||
      linebuf[9]<'1'||linebuf[9]>'5'||linebuf[10]<'0'||linebuf[10]>'9'||linebuf[11]<'0'||linebuf[11]>'9'||linebuf[12]!=' ')return fail(Error::Malformed);
   result.status=(linebuf[9]-'0')*100+(linebuf[10]-'0')*10+linebuf[11]-'0';
   bool cl=false,te=false,retry=false;char clbuf[32]={},tebuf[32]={};result.retryAfter=0;
   for(;;){
    if(!line(linebuf))return false;
    if(!linebuf[0])break;
    if(++headers>64)return fail(Error::Overflow);
    char* colon=std::strchr(linebuf,':');if(!colon||colon==linebuf)return fail(Error::Malformed);
    for(char* p=linebuf;p<colon;++p)if(!token(*p))return fail(Error::Malformed);
    *colon=0;char* v=colon+1;while(*v==' '||*v=='\t')++v;
    char* end=v+std::strlen(v);while(end>v&&(end[-1]==' '||end[-1]=='\t'))*--end=0;
    if(equal(linebuf,"Content-Length")){
     if(cl||!*v||std::strlen(v)>=sizeof(clbuf))return fail(Error::Malformed);
     cl=true;std::strcpy(clbuf,v);
    }else if(equal(linebuf,"Transfer-Encoding")){
     if(te||!*v||std::strlen(v)>=sizeof(tebuf))return fail(Error::Malformed);
     te=true;std::strcpy(tebuf,v);
    }else if(equal(linebuf,"Retry-After")){
     if(retry)return fail(Error::Malformed);
     retry=true;unsigned seconds=0;bool decimal=*v;
     for(char* p=v;*p;++p){if(*p<'0'||*p>'9'){decimal=false;break;}seconds=std::min(86400u,seconds*10+unsigned(*p-'0'));}
     if(decimal&&result.status>=400)result.retryAfter=seconds;
    }
   }
   if(!framing(tebuf,clbuf,mode,length))return fail(Error::Malformed);
   if(result.status==100){if(cl||te||++interim>3)return fail(Error::Malformed);continue;}
   if(result.status<200)return fail(Error::Malformed);
   if(result.status==204||result.status==304){mode=Framing::Length;length=0;}
   return live();
  }
 }
};
}
bool validRequest(const providers::Request& r){
 if(r.host!="api.spotify.com"&&r.host!="accounts.spotify.com"&&r.host!="data.alpaca.markets")return false;
 if(r.method!="GET"&&r.method!="POST"&&r.method!="PUT"&&r.method!="HEAD")return false;
 if(r.path.empty()||r.path[0]!='/'||r.path.size()>2048||r.body.size()>8192||r.headers.size()>8)return false;
 for(size_t i=0;i<r.path.size();++i){unsigned char c=r.path[i];
  if(c<=32||c>=127||c=='#'||c=='\\')return false;
  if(c=='%'){
   for(unsigned n=1;n<=2;++n){if(i+n>=r.path.size())return false;char h=lower(r.path[i+n]);if(!((h>='0'&&h<='9')||(h>='a'&&h<='f')))return false;}
   i+=2;
  }
 }
 size_t total=0;
 for(size_t i=0;i<r.headers.size();++i){const auto& h=r.headers[i];
  if(h.first!="Authorization"&&h.first!="Content-Type"&&h.first!="APCA-API-KEY-ID"&&h.first!="APCA-API-SECRET-KEY")return false;
  if(h.second.empty()||h.second.size()>4096||!value(h.second))return false;
  for(size_t j=0;j<i;++j)if(r.headers[j].first==h.first)return false;
  total+=h.first.size()+h.second.size()+4;
 }
 return total<=16384;
}
ExchangeResult exchange(ExchangeSource& s,const providers::Request& r,char* out,size_t capacity,uint64_t start){
 out[0]=0;Exchange x{s,start,{},0,0};
 if(!validRequest(r)){x.fail(Error::Malformed);return x.result;}
 char length[32];std::snprintf(length,sizeof(length),"%lu",static_cast<unsigned long>(r.body.size()));
 if(!x.text(r.method.c_str())||!x.text(" ")||!x.text(r.path.c_str())||!x.text(" HTTP/1.1\r\nHost: ")||
    !x.text(r.host.c_str())||!x.text("\r\nConnection: close\r\nContent-Length: ")||!x.text(length)||!x.text("\r\n"))return x.result;
 for(const auto& h:r.headers)if(!x.text(h.first.c_str())||!x.text(": ")||!x.text(h.second.c_str())||!x.text("\r\n"))return x.result;
 if(!x.text("\r\n")||!x.write(r.body.data(),r.body.size()))return x.result;
 Framing mode;uint64_t bodyLength=0;
 if(!x.head(mode,bodyLength))return x.result;
 if(r.method=="HEAD"){mode=Framing::Length;bodyLength=0;}
 auto body=readBody(s,mode,bodyLength,out,capacity,start);
 x.result.error=body.error;x.result.size=body.size;return x.result;
}
}
