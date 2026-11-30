#if defined(BOARD_TOUCH349) || defined(PROVIDER_HOST_TEST)
#include "StocksApp.h"
#include "NetworkApps.h"
#include "Vfd.h"
#include "Theme.h"
#include "ThemeFonts.h"
#include <cstdio>
#include <cstring>
#include <time.h>
using namespace providers;
using namespace vfd;
namespace {
struct FontScope {Style saved=style();FontScope(){if(theme::current()!=theme::VFD)setStyle({theme::current()==theme::C64?&C64_FONT:theme::current()==theme::AMIGA?&AMIGA_FONT:&VFD_FONT,false,false,false});}~FontScope(){setStyle(saved);}};
Snapshot state;uint32_t nextPoll=0;bool open=false;
void label(const char*s,int x,int y,int pitch,const Ink&ink,int width){char b[128];snprintf(b,sizeof(b),"%s",s);while(*b&&textWidth(b,pitch)>width)b[strlen(b)-1]=0;text(b,x,y,pitch,ink);}
void icon(int x,int y,uint16_t c){frame(x+3,y+6,42,36,c);rect(x+10,y+27,5,10,c);rect(x+21,y+19,5,18,c);rect(x+32,y+12,5,25,c);}
void enter(){open=true;state=Snapshot{};nextPoll=millis();NetworkApps_Enter(Service::Stocks);}
void exit(){open=false;state=Snapshot{};NetworkApps_Exit(Service::Stocks);}
void tick(){if(!open)return;uint32_t rev=state.revision;
 if(NetworkApps_Read(Service::Stocks,state)){if(rev!=state.revision)nextPoll=millis();if(state.retryAfter)nextPoll=millis()+state.retryAfter*1000;}
 if(!NetworkApps_Busy(Service::Stocks)&&static_cast<int32_t>(millis()-nextPoll)>=0){nextPoll=millis()+60000;if(NetworkApps_Submit(Service::Stocks,Action::Poll))snprintf(state.status,sizeof(state.status),"Loading Alpaca IEX - last good retained");}
}
void draw(const DateTime&){FontScope font;clear();label("STOCKS / ALPACA IEX",12,7,1,HOT_INK,300);label("60S POLL / VENUE COVERAGE: IEX",310,7,1,DIM_INK,318);label(state.status,12,23,1,state.ready?DIM_INK:HOT_INK,616);
 int64_t now=NetworkApps_Epoch();
 for(unsigned i=0;i<8;++i){const auto&q=state.quotes[i];int x=(i%4)*160,y=42+(i/4)*57;frame(x+3,y,154,54,GHOST);
  char heading[40];if(q.valid){time_t source=static_cast<time_t>(q.time);struct tm utc{};gmtime_r(&source,&utc);snprintf(heading,sizeof(heading),"%s %02d-%02d",q.symbol,utc.tm_mon+1,utc.tm_mday);}else snprintf(heading,sizeof(heading),"%s",q.symbol[0]?q.symbol:"--");
  label(heading,x+9,y+4,1,DIM_INK,142);
  char b[80];if(q.valid)snprintf(b,sizeof(b),"%.2f",q.price);else snprintf(b,sizeof(b),"--");label(b,x+9,y+15,2,LIT_INK,142);
  if(q.valid&&q.hasChange)snprintf(b,sizeof(b),"%+.2f%% daily",q.change);else snprintf(b,sizeof(b),"DAILY CHANGE --");label(b,x+9,y+32,1,q.hasChange&&q.change<0?HOT_INK:DIM_INK,142);
  if(q.valid){int64_t age=now-q.time;bool clock=now<1700000000||age< -5;int64_t tod=q.time%86400;
   if(clock)snprintf(b,sizeof(b),"%02d:%02d:%02dZ CLOCK?",int(tod/3600),int(tod/60%60),int(tod%60));
   else if(age>120)snprintf(b,sizeof(b),"%02d:%02d:%02dZ STALE",int(tod/3600),int(tod/60%60),int(tod%60));
   else snprintf(b,sizeof(b),"%02d:%02d:%02dZ %lldS",int(tod/3600),int(tod/60%60),int(tod%60),static_cast<long long>(age<0?0:age));
   label(b,x+9,y+43,1,(clock||age>120)?HOT_INK:DIM_INK,142);
  }else label("NO QUOTE",x+9,y+43,1,HOT_INK,142);
 }
 label("SOURCE TIME UTC / >120S STALE / NO HISTORICAL CHART",12,155,1,DIM_INK,616);
}
bool gesture(Gesture g,int,int){if(g==Gesture::Tap){if(!NetworkApps_Busy(Service::Stocks))nextPoll=millis();return true;}return false;}
uint32_t frameMs(){return 1000;}
}
const App APP_STOCKS={"stocks","Stocks","Hisseler",icon,false,true,enter,exit,draw,gesture,tick,frameMs,nullptr,nullptr,nullptr};
#endif
