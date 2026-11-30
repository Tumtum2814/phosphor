#include "SpotifyApp.h"
#include "StocksApp.h"
#include "NetworkApps.h"
#include "Theme.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <vector>
#include <functional>
#include <cstdio>
using namespace providers;
namespace {bool configured=false;uint32_t spotifyRev=1,stockRev=1;}
namespace integrations {
bool spotify(SpotifyConfig&c){c={};c.revision=spotifyRev;strcpy(c.client_id,"fixture-client");strcpy(c.refresh_token,"fixture-refresh");return configured;}
bool stocks(StockConfig&c){c={};c.revision=stockRev;c.count=8;strcpy(c.key,"fixture-key");strcpy(c.secret,"fixture-secret");const char*s[]={"DIS","GOOGL","NVDA","TSLA","AAPL","MSFT","AMZN","META"};for(int i=0;i<8;++i)strcpy(c.symbols[i],s[i]);return configured;}
uint32_t spotifyRevision(){return spotifyRev;}uint32_t stockRevision(){return stockRev;}
bool updateSpotifyRefresh(const char*,uint32_t r){if(r!=spotifyRev||!configured)return false;++spotifyRev;return true;}
}
namespace px {void setTheme(Theme){}}
struct Fixture:Transport {unsigned calls=0;std::function<void()> during;Response next{204,"",0};Response send(const Request&)override{++calls;if(during)during();return next;}};
int main(int argc,char**argv){assert(argc==2);Fixture f;NetworkApps_TestTransport(&f);Snapshot s;
 // The actual shared runtime rejects queued controls after exit and credentials clear.
 configured=true;NetworkApps_Enter(Service::Spotify);assert(NetworkApps_Submit(Service::Spotify,Action::Next));assert(!NetworkApps_Submit(Service::Spotify,Action::Pause));NetworkApps_Exit(Service::Spotify);NetworkApps_TestStep();assert(f.calls==0);
 NetworkApps_Enter(Service::Spotify);assert(NetworkApps_Submit(Service::Spotify,Action::Poll));configured=false;++spotifyRev;NetworkApps_TestStep();assert(f.calls==0);assert(NetworkApps_Read(Service::Spotify,s)&&!s.ready);
 // A refresh response arriving after exit cannot publish token or state.
 configured=true;f.next={200,R"({"access_token":"fixture-access","expires_in":3600,"refresh_token":"rotated"})",0};
 NetworkApps_Enter(Service::Spotify);assert(NetworkApps_Submit(Service::Spotify,Action::Poll));auto rev=spotifyRev;f.during=[](){NetworkApps_Exit(Service::Spotify);};NetworkApps_TestStep();assert(spotifyRev==rev&&!NetworkApps_Read(Service::Spotify,s));f.during={};
 // A response arriving after credential clear cannot rotate credentials back.
 NetworkApps_Enter(Service::Spotify);assert(NetworkApps_Submit(Service::Spotify,Action::Poll));f.during=[](){configured=false;++spotifyRev;};NetworkApps_TestStep();assert(!configured);assert(NetworkApps_Read(Service::Spotify,s)&&!s.ready);f.during={};NetworkApps_Exit(Service::Spotify);
 configured=false;
 // Actual app polling uses the time double: 60 seconds, active-only.
 APP_STOCKS.enter();APP_STOCKS.tick();assert(NetworkApps_Busy(Service::Stocks));NetworkApps_TestStep();APP_STOCKS.tick();assert(!NetworkApps_Busy(Service::Stocks));host_now+=59999;APP_STOCKS.tick();assert(!NetworkApps_Busy(Service::Stocks));++host_now;APP_STOCKS.tick();assert(NetworkApps_Busy(Service::Stocks));APP_STOCKS.exit();NetworkApps_TestStep();host_now+=120000;APP_STOCKS.tick();assert(!NetworkApps_Busy(Service::Stocks));
 unsigned captures=0;
 std::vector<uint16_t> fb(640*172+2,0xbeef);vfd::begin(fb.data()+1);theme::begin();
 auto capture=[&](const App &app,const char *name,int t){app.draw(DateTime{});theme::decorate();assert(fb.front()==0xbeef&&fb.back()==0xbeef);std::string p=std::string(argv[1])+"/"+std::to_string(t)+"-"+name+".rgb565";std::ofstream out(p,std::ios::binary);for(size_t i=1;i<fb.size()-1;++i){char b[2]={char(fb[i]&255),char(fb[i]>>8)};out.write(b,2);}assert(out.good());++captures;};
 for(int t=0;t<4;++t){theme::set(static_cast<theme::Id>(t));
  for(const App*app:{&APP_SPOTIFY,&APP_STOCKS}){auto service=app==&APP_SPOTIFY?Service::Spotify:Service::Stocks;
   app->enter();app->tick();NetworkApps_TestStep();app->tick();capture(*app,app==&APP_SPOTIFY?"spotify-setup":"stocks-setup",t);
   s=Snapshot{};strcpy(s.status,"Loading provider - fixture state");NetworkApps_TestSeed(service,s);app->tick();capture(*app,app==&APP_SPOTIFY?"spotify-loading":"stocks-loading",t);
   s.ready=true;strcpy(s.status,"Fixture state - NOT LIVE DATA");strcpy(s.title,"An existing Spotify device");strcpy(s.artist,"Fixture song / artist");s.playing=true;s.count=8;
   const char*syms[]={"DIS","GOOGL","NVDA","TSLA","AAPL","MSFT","AMZN","META"};
   for(int i=0;i<8;++i){auto&q=s.quotes[i];strcpy(q.symbol,syms[i]);q.valid=true;q.hasChange=true;q.price=100+i*23.17;q.change=i%2?-1.23:2.34;q.time=1704067200;}
   NetworkApps_TestSeed(service,s);app->tick();capture(*app,app==&APP_SPOTIFY?"spotify-current":"stocks-current",t);
   if(app==&APP_STOCKS){NetworkApps_TestEpoch(1704067500);capture(*app,"stocks-stale",t);NetworkApps_TestEpoch(1704067250);}
   s.ready=false;strcpy(s.status,"Network / TLS / timeout failure - last good retained");if(app==&APP_SPOTIFY){s.title[0]=s.artist[0]=0;}
   NetworkApps_TestSeed(service,s);app->tick();capture(*app,app==&APP_SPOTIFY?"spotify-error":"stocks-error",t);
   if(app==&APP_SPOTIFY){
    assert(app->gesture(Gesture::Tap,420,142));NetworkApps_TestStep();s=Snapshot{};s.ready=true;s.count=8;strcpy(s.status,"PLAYLISTS - seeded fixture, not live");for(int i=0;i<8;++i){snprintf(s.entries[i].name,sizeof(s.entries[i].name),"Fixture playlist %d",i+1);strcpy(s.entries[i].id,"spotify:playlist:fixture");}NetworkApps_TestSeed(service,s);app->tick();capture(*app,"spotify-playlists",t);
    app->gesture(Gesture::Tap,30,142);app->tick();NetworkApps_TestStep();app->tick();app->gesture(Gesture::Tap,550,142);NetworkApps_TestStep();strcpy(s.status,"DEVICES - seeded fixture, not live");for(int i=0;i<8;++i)snprintf(s.entries[i].name,sizeof(s.entries[i].name),"Existing fixture speaker %d",i+1);NetworkApps_TestSeed(service,s);app->tick();capture(*app,"spotify-devices",t);
   }
   app->exit();for(int i=0;i<4;++i)NetworkApps_TestStep();
  }
 }
 assert(captures==44);puts("provider runtime lifecycle + active-only poll + 44 RGB565 actual firmware fixture frames passed");
}
