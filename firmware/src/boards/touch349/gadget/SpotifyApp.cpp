#if defined(BOARD_TOUCH349) || defined(PROVIDER_HOST_TEST)
#include "SpotifyApp.h"
#include "NetworkApps.h"
#include "Vfd.h"
#include "Theme.h"
#include "ThemeFonts.h"
#include <cstdio>
#include <cstring>
using namespace providers;
using namespace vfd;
namespace {
struct FontScope {Style saved=style();FontScope(){if(theme::current()!=theme::VFD)setStyle({theme::current()==theme::C64?&C64_FONT:theme::current()==theme::AMIGA?&AMIGA_FONT:&VFD_FONT,false,false,false});}~FontScope(){setStyle(saved);}};
Snapshot state;Action view=Action::Poll;char selected[80]={};uint32_t nextPoll=0;bool open=false;
void label(const char*s,int x,int y,int pitch,const Ink&ink,int width){char b[128];snprintf(b,sizeof(b),"%s",s);while(*b&&textWidth(b,pitch)>width)b[strlen(b)-1]=0;text(b,x,y,pitch,ink);}
void icon(int x,int y,uint16_t c){frame(x+5,y+5,38,38,c);rect(x+16,y+13,5,23,c);rect(x+26,y+17,5,15,c);}
bool submit(Action a,const char *target=""){
 if(NetworkApps_Submit(Service::Spotify,a,target,selected)){state.ready=false;state.count=0;state.title[0]=0;state.artist[0]=0;snprintf(state.status,sizeof(state.status),"Loading / awaiting Spotify response");nextPoll=millis()+10000;return true;}return false;
}
void enter(){open=true;view=Action::Poll;selected[0]=0;state=Snapshot{};nextPoll=millis();NetworkApps_Enter(Service::Spotify);}
void exit(){open=false;selected[0]=0;view=Action::Poll;state=Snapshot{};NetworkApps_Exit(Service::Spotify);}
void tick(){if(!open)return;uint32_t old=state.revision;
 if(NetworkApps_Read(Service::Spotify,state)){if(old!=state.revision){selected[0]=0;nextPoll=millis();}if(state.retryAfter)nextPoll=millis()+state.retryAfter*1000;}
 if(view==Action::Poll&&!NetworkApps_Busy(Service::Spotify)&&static_cast<int32_t>(millis()-nextPoll)>=0){nextPoll=millis()+10000;submit(Action::Poll);}
}
void button(const char*t,int x,int w){frame(x,127,w,37,DIM);label(t,x+8,141,1,LIT_INK,w-16);}
void draw(const DateTime&){FontScope font;clear();label("SPOTIFY / WEB API CONTROLLER",12,8,1,HOT_INK,616);label("SPEAKER AUDIO NOT AVAILABLE",12,23,1,DIM_INK,616);
 label(state.status,12,39,1,state.ready?DIM_INK:HOT_INK,616);
 if(view==Action::Playlists||view==Action::Devices){
  for(unsigned i=0;i<state.count&&i<8;++i){int x=12+(i/4)*314,y=57+(i%4)*18;char b[76];snprintf(b,sizeof(b),"%u %s%s",i+1,state.entries[i].active?"* ":"",state.entries[i].name);label(b,x,y,1,LIT_INK,302);}
  button("BACK",12,140);button("REFRESH LIST",164,200);return;
 }
 label(state.title[0]?state.title:"Configure credentials in Settings",12,62,2,LIT_INK,616);label(state.artist,12,86,1,DIM_INK,616);
 label(selected[0]?"TARGET: SELECTED DEVICE":"TARGET: ACTIVE SPOTIFY DEVICE",12,106,1,DIM_INK,616);
 const char*names[]={"PREVIOUS",state.playing?"PAUSE":"PLAY","NEXT","PLAYLISTS","DEVICES"};for(int i=0;i<5;++i)button(names[i],8+i*126,120);
}
bool gesture(Gesture g,int x,int y){if(g!=Gesture::Tap)return false;if(NetworkApps_Busy(Service::Spotify))return true;
 if(view==Action::Playlists||view==Action::Devices){
  if(y>=127){if(x<160){view=Action::Poll;nextPoll=millis();}else submit(view);return true;}
  int row=(y-54)/18,col=x>=326?1:0;int i=col*4+row;if(y>=54&&row>=0&&row<4&&i<state.count){
   if(view==Action::Devices){snprintf(selected,sizeof(selected),"%s",state.entries[i].id);view=Action::Poll;nextPoll=millis();}
   else{char uri[128];snprintf(uri,sizeof(uri),"%s",state.entries[i].id);view=Action::Poll;submit(Action::Playlist,uri);nextPoll=millis()+1500;}
  }return true;
 }
 if(y<127)return true;int i=(x-8)/126;
 if(i==0)submit(Action::Previous);else if(i==1)submit(state.playing?Action::Pause:Action::Play);else if(i==2)submit(Action::Next);else if(i==3){view=Action::Playlists;submit(view);}else if(i==4){view=Action::Devices;submit(view);}return true;
}
uint32_t frameMs(){return 250;}
}
const App APP_SPOTIFY={"spotify","Spotify","Spotify",icon,false,true,enter,exit,draw,gesture,tick,frameMs,nullptr,nullptr,nullptr};
#endif
