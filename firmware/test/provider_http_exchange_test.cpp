#include "ProviderHttpExchange.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>
using namespace provider_http;
struct Wire : ExchangeSource {
 std::string response,sent;size_t pos=0,writeLimit=99999;uint64_t now=0,step=0,writeStep=0,cancelAt=UINT64_MAX;size_t zeroAfter=SIZE_MAX;
 bool open=false,zeroWrite=false;unsigned reads=0,writes=0;
 uint64_t nowMs()override{return now;}
 bool permitted()override{return cancelAt==UINT64_MAX||now<cancelAt;}
 int available()override{return int(response.size()-pos);}
 int read(uint8_t* b,size_t n)override{assert(sent.find("\r\n\r\n")!=std::string::npos);if(pos<response.find("\r\n\r\n")+4)assert(n==1);++reads;now+=step;n=std::min(n,response.size()-pos);memcpy(b,response.data()+pos,n);pos+=n;return int(n);}
 bool connected()override{return open||pos<response.size();}
 void waitOneMs()override{++now;}
 size_t write(const uint8_t* b,size_t n)override{++writes;now+=writeStep;if(zeroWrite||sent.size()>=zeroAfter)return 0;n=std::min(n,writeLimit);sent.append(reinterpret_cast<const char*>(b),n);return n;}
};
providers::Request request(){providers::Request r;r.host="api.spotify.com";r.path="/v1/me/player";return r;}
ExchangeResult run(Wire& w,char* out){return exchange(w,request(),out,64,w.now);}
int main(){
 char out[65];Wire w;w.response="HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}";
 auto r=run(w,out);assert(r.error==Error::None&&r.status==200&&r.size==2&&!strcmp(out,"{}"));
 assert(w.sent=="GET /v1/me/player HTTP/1.1\r\nHost: api.spotify.com\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
 auto bad=request();bad.path="/v1/me/%0";assert(!validRequest(bad));
 puts("provider HTTP exchange request/fixed-length PASS");
 auto expect=[&](const std::string& response,Error error,int status=0){Wire f;f.response=response;auto x=run(f,out);assert(x.error==error);if(status)assert(x.status==status);return x;};
 expect("HTTP/1.0 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n2\r\n{}\r\n0\r\n\r\n",Error::None,200);
 expect("HTTP/1.1 204 No Content\r\nContent-Length: 9999\r\n\r\n",Error::None,204);
 expect("HTTP/1.0 200 OK\r\n\r\n{}",Error::None,200);
 expect("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nx",Error::Truncated);
 expect("HTTP/1.1 200 OK\r\nX: unfinished",Error::Truncated);
 expect("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Length: 0\r\n\r\n",Error::Malformed);
 expect("HTTP/1.1 200 OK\r\nContent-Length: 2\r\nContent-Length: 2\r\n\r\n{}",Error::Malformed);
 for(const char* h:{"Transfer-Encoding: gzip","Content-Length: -1","Content-Length: 1, 1","Transfer-Encoding:","Content-Length:"," X: fold","Bad Header: x"})expect(std::string("HTTP/1.1 200 OK\r\n")+h+"\r\n\r\n",Error::Malformed);
 for(const char* s:{"HTTP/2.0 200 OK","HTTP/1.1 20 OK","HTTP/1.1 2000 OK","HTTP/1.1 099 Bad","HTTP/1.1 600 Bad","HTTP/1.1 101 Upgrade","HTTP/1.1 103 Early"})expect(std::string(s)+"\r\n\r\n",Error::Malformed);
 std::string interim="HTTP/1.1 100 Continue\r\n\r\n",final="HTTP/1.1 204 Empty\r\n\r\n";
 expect(interim+interim+interim+final,Error::None,204);
 expect(interim+interim+interim+interim+final,Error::Malformed);
 expect("HTTP/1.1 200 OK\r\nX: "+std::string(1024,'x'),Error::Overflow);
 std::string many="HTTP/1.1 200 OK\r\n";for(int i=0;i<65;++i)many+="X: y\r\n";expect(many+"\r\n",Error::Overflow);
 many="HTTP/1.1 200 OK\r\n";for(int i=0;i<20;++i)many+="X: "+std::string(900,'x')+"\r\n";expect(many+"\r\n",Error::Overflow);
 expect("HTTP/1.1 200 OK\r\nX: bad\n\r\n",Error::Malformed);
 assert(expect("HTTP/1.1 429 Limit\r\nRetry-After: 999999999999999999\r\nContent-Length: 0\r\n\r\n",Error::None).retryAfter==86400);
 for(const char* v:{"-1","42x","Wed, 21 Oct 2015 07:28:00 GMT",""})assert(expect(std::string("HTTP/1.1 429 Limit\r\nRetry-After: ")+v+"\r\nContent-Length: 0\r\n\r\n",Error::None).retryAfter==0);
 assert(expect("HTTP/1.1 200 OK\r\nRetry-After: 100\r\nContent-Length: 0\r\n\r\n",Error::None).retryAfter==0);
 Wire trickle;trickle.response="HTTP/1.1 200 OK\r\nX: "+std::string(1000,'x');trickle.open=true;trickle.step=1000;assert(run(trickle,out).error==Error::Timeout);assert(trickle.now==15000);
 Wire stall;stall.open=true;stall.response="HTTP/1.1 200 OK\r\nX: ";assert(run(stall,out).error==Error::Timeout);assert(stall.now==15000);
 Wire cancel;cancel.open=true;cancel.response="HTTP/1.1 200 OK\r\nX: ";cancel.step=1;cancel.cancelAt=7;assert(run(cancel,out).error==Error::Cancelled);assert(cancel.now==7);
 Wire before;before.cancelAt=0;assert(run(before,out).error==Error::Cancelled);assert(before.writes==0);
 Wire zero;zero.open=true;zero.zeroWrite=true;assert(run(zero,out).error==Error::Timeout);assert(zero.now==15000&&zero.reads==0);
 Wire cancelWrite;cancelWrite.open=true;cancelWrite.zeroWrite=true;cancelWrite.cancelAt=9;assert(run(cancelWrite,out).error==Error::Cancelled);assert(cancelWrite.now==9);
 Wire partial;partial.writeLimit=1;partial.response=final;auto p=request();p.method="PUT";p.body="{}";p.headers={{"Content-Type","application/json"}};assert(exchange(partial,p,out,64,0).error==Error::None);assert(partial.sent.find("Content-Length: 2\r\n")!=std::string::npos);assert(partial.sent.substr(partial.sent.size()-4)=="\r\n{}");
 Wire slowWrite;slowWrite.open=true;slowWrite.writeStep=1000;slowWrite.writeLimit=1;assert(run(slowWrite,out).error==Error::Timeout);assert(slowWrite.now==15000&&slowWrite.reads==0);
 Wire payloadZero;payloadZero.open=true;payloadZero.writeLimit=1;payloadZero.zeroAfter=partial.sent.size()-1;payloadZero.cancelAt=11;auto z=exchange(payloadZero,p,out,64,0);assert(z.error==Error::Cancelled&&payloadZero.sent.back()=='{'&&payloadZero.reads==0);
 Wire wrap;wrap.now=UINT64_MAX-5;wrap.open=true;assert(run(wrap,out).error==Error::Timeout);assert(wrap.now==uint64_t(UINT64_MAX-5+uint64_t(15000)));
 for(const char* path:{"/x\r\nHost: evil","/x y","http://evil/x","/x#frag","/x\\y"}){auto q=request();q.path=path;assert(!validRequest(q));}
 auto q=request();q.host="evil.com";assert(!validRequest(q));q=request();q.headers={{"Content-Length","0"}};assert(!validRequest(q));q=request();q.headers={{"Authorization","Bearer x\r\nX: bad"}};assert(!validRequest(q));q=request();q.body.assign(8193,'a');assert(!validRequest(q));
 puts("provider HTTP exchange bounds/framing/interim/cancellation/write/deadline-wrap PASS");
}
