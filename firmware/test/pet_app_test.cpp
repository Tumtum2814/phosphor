#ifdef PET_HOST_TEST // tools/test_pet_app.sh provides the host-only Arduino and RTC shims.
#include "PetApp.h"
#include "Vfd.h"
#include "Theme.h"
#include "PetCatalog.h"
#include "PetSprites.h"
#include <Preferences.h>
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
#include <new>
#include <cstdlib>
static bool track_frame_allocations=false;
static unsigned frame_allocations=0;
void *operator new(std::size_t n){if(track_frame_allocations)++frame_allocations;if(void *p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void *operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void *p) noexcept{std::free(p);}
void operator delete[](void *p) noexcept{std::free(p);}
static void drawFrame(){frame_allocations=0;track_frame_allocations=true;APP_POKEMON.draw(DateTime{});track_frame_allocations=false;assert(frame_allocations==0&&"no dynamic allocation during actual frame rendering");}
static std::map<std::string,std::vector<uint8_t>> blobs;
static bool missing_assets=false;
// Separate backing allocations model mmap lifetime; clearing actually frees every
// borrowed sprite byte so ASan catches a cached read after a failed replacement.
static std::map<std::string,std::vector<uint8_t>> mapped_blobs;
static uint32_t mapping_generation=0;
static unsigned sprite_finds=0, transition_finds=0;
static void invalidateAssets(){++mapping_generation;missing_assets=true;mapped_blobs.clear();}
static void remapAssets(){mapped_blobs=blobs;++mapping_generation;missing_assets=false;}
namespace assets {
bool ok(){return !missing_assets;}
uint32_t generation(){return mapping_generation;}
const uint8_t *find(const char *key,uint32_t *size) {if(!strcmp(key,"p004"))++sprite_finds;if(!strcmp(key,"p005"))++transition_finds;auto i=mapped_blobs.find(key);if(missing_assets||i==mapped_blobs.end()){if(size)*size=0;return nullptr;}if(size)*size=i->second.size();return i->second.data();}
}
namespace px { void setTheme(Theme) {} }

static void tap(int x,int y){assert(APP_POKEMON.gesture(Gesture::Tap,x,y));}
static void step(unsigned ms){for(unsigned n=0;n<ms;n+=100){host_now+=std::min(100u,ms-n);APP_POKEMON.tick();}}
static pet::State &s(){return pet::current(pet_host::world());}
static void freshEgg(){host_nvs.clear();host_writes=0;host_nvs_fail=false;missing_assets=false;pet_host::reset();APP_POKEMON.enter();assert(pet_host::world().stage==pet::LifeStage::Egg);}
static void fresh(){freshEgg();tap(320,88);tap(320,88);tap(320,88);assert(pet_host::world().stage==pet::LifeStage::ChooseStarter);tap(500,55);assert(pet_host::world().stage==pet::LifeStage::Companion&&s().species==4);}
static void stats(){if(pet_host::view()!=1){if(pet_host::view()!=0)tap(620,86);tap(620,86);}assert(pet_host::view()==1);}
static void care(unsigned i){stats();tap(250,138);tap(60+i*140,90);}
static void choose(unsigned i){stats();tap(350,138);assert(pet_host::view()==3);tap(50+(i%4)*151,60+(i/4)*40);assert(pet_host::world().active==i);}
static void moves(unsigned i){stats();tap(450,138);assert(pet_host::view()==4);tap(60+i*280,88);}
int main(int argc,char **argv) {
  assert(argc==3);
  for(auto &sp:pet::SPECIES){char n[8];snprintf(n,sizeof(n),"p%03u",sp.id);std::ifstream f(std::string(argv[1])+"/design/plugins/assets/"+n+".bin",std::ios::binary);assert(f.good());blobs[n]={std::istreambuf_iterator<char>(f),{}};}
  remapAssets();
  std::vector<uint16_t> canvas(640*172+2,0xbeef);vfd::begin(canvas.data()+1);theme::begin();
  fresh();
  std::ifstream shinyFile(std::string(argv[1])+"/assets/pokemon/s004.bin",std::ios::binary);
  assert(shinyFile.good());mapped_blobs["s004"]={std::istreambuf_iterator<char>(shinyFile),{}};
  drawFrame();const auto normal=canvas;s().shiny=true;drawFrame();
  assert(!pet_host::missing()&&canvas!=normal);
  s().shiny=false;drawFrame();assert(canvas==normal);
  // Upload invalidates the active mapping; a failed upload does not reboot.
  fresh();drawFrame();auto normal_frame=canvas;
  invalidateAssets();drawFrame();assert(pet_host::missing());
  stats();drawFrame();tap(620,86);drawFrame();
  remapAssets();unsigned finds=sprite_finds;drawFrame();
  assert(!pet_host::missing()&&sprite_finds==finds+1&&canvas==normal_frame);
  std::cout<<"Active sprite invalidation / failed upload / same-species remap PASS\n";
  fresh();s().xp=450;stats();tap(60,65);tap(200,130);step(900);drawFrame();
  assert(s().species==4&&s().accepted==5);auto evolving_frame=canvas;
  invalidateAssets();drawFrame();assert(pet_host::missing());drawFrame();
  remapAssets();finds=sprite_finds;unsigned target_finds=transition_finds;drawFrame();
  assert(!pet_host::missing()&&sprite_finds==finds+1&&transition_finds==target_finds+1&&canvas==evolving_frame);
  // Even replacement+remap entirely between draws invalidates both caches.
  invalidateAssets();remapAssets();finds=sprite_finds;target_finds=transition_finds;drawFrame();
  assert(sprite_finds==finds+1&&transition_finds==target_finds+1&&canvas==evolving_frame);
  step(1500);drawFrame();assert(s().species==5&&!s().accepted&&!pet_host::missing());
  // Evolution can also finish while the failed replacement leaves assets absent.
  fresh();s().xp=450;stats();tap(60,65);tap(200,130);invalidateAssets();step(2400);drawFrame();
  assert(s().species==5&&!s().accepted&&pet_host::missing());remapAssets();drawFrame();assert(!pet_host::missing());
  std::cout<<"Evolution caches invalidation / failed upload / target remap recovery PASS\n";
  assert(APP_POKEMON.full_screen);assert(!strcmp(APP_POKEMON.key,"pokemon"));assert(APP_POKEMON.icon&&APP_POKEMON.enter&&APP_POKEMON.exit&&APP_POKEMON.gesture&&APP_POKEMON.tick&&APP_POKEMON.draw);
  fresh();tap(620,86);assert(pet_host::view()==1);tap(620,86);assert(pet_host::view()==0);
  assert(!APP_POKEMON.gesture(Gesture::SwipeLeft,320,80));
  tap(310,100);assert(s().needs[1]==85&&s().xp==0);tap(310,100);assert(s().needs[1]==90&&s().xp==0);
  fresh();s().needs[0]=50;tap(450,155);assert(pet_host::snack()==450);tap(220,124);step(3000);assert(pet_host::snack()==450&&s().needs[0]==50&&s().xp==0);tap(450,124);step(7500);assert(pet_host::snack()==-1&&s().needs[0]==75&&s().xp==0);step(2000);assert(s().needs[0]==75);
  fresh();tap(310,100);int writes=host_writes;step(9900);assert(host_writes==writes);step(100);assert(host_writes==writes+1);step(100);assert(host_writes==writes+1);
  uint32_t before=s().elapsed_s;APP_POKEMON.exit();host_now+=1000000;APP_POKEMON.tick();assert(s().elapsed_s==before);APP_POKEMON.enter();assert(s().elapsed_s==before);host_now+=1000000;APP_POKEMON.tick();assert(s().elapsed_s==before+1000); // monotonic long stall, with no RTC
  fresh();host_now=0xfffffff0u;APP_POKEMON.exit();APP_POKEMON.enter();host_now+=50;APP_POKEMON.tick();assert(s().sub_ms==50);
  fresh();for(unsigned i=0;i<8;i++){choose(i);care(2);assert(s().sleeping);s().needs[0]=20+i;}APP_POKEMON.exit();pet_host::reset();for(unsigned i=0;i<8;i++){choose(i);assert(s().sleeping&&s().needs[0]==20+i);care(2);assert(!s().sleeping);}
  fresh();tap(310,100);host_nvs_fail=true;step(10000);assert(pet_host::saveError());writes=host_writes;step(9900);assert(host_writes==writes);host_nvs_fail=false;step(100);assert(!pet_host::saveError()&&host_writes==writes+1);
  fresh();host_nvs_fail=true;tap(310,100);APP_POKEMON.exit();assert(pet_host::saveError());host_nvs_fail=false;APP_POKEMON.enter();APP_POKEMON.exit();pet_host::reset();assert(s().needs[1]==85); // failed write retained in RAM then flushed
  fresh();s().xp=450;stats();tap(60,65);assert(pet_host::view()==6);tap(400,130);assert(!s().accepted&&s().species==4&&s().deferred_level==16);stats();tap(60,65);assert(pet_host::view()==1);s().xp=480;tap(60,65);tap(200,130);assert(s().accepted==5&&s().species==4);APP_POKEMON.exit();pet_host::reset();assert(s().accepted==5);APP_POKEMON.enter();step(2300);assert(s().species==4);step(100);assert(s().species==5&&!s().accepted);APP_POKEMON.exit();pet_host::reset();assert(s().species==5);
  fresh();choose(6);stats();tap(60,65);tap(200,130);step(2400);assert(s().species==26); // explicit stone consent
  fresh();choose(7);s().xp=720;s().species=93;stats();tap(60,65);tap(200,130);step(2400);assert(s().species==94); // explicitly simulated trade
  fresh();care(2);APP_POKEMON.exit();writes=host_writes;APP_POKEMON.enter();step(20000);assert(host_writes==writes && "unchanged sleeping state must not rewrite flash");
  fresh();moves(0);assert(pet_host::moveRemaining()==2400);unsigned xp=s().xp;step(2400);assert(!pet_host::moveRemaining()&&s().xp==xp);moves(0);assert(!pet_host::moveRemaining());tap(620,86);step(2600);moves(1);assert(pet_host::moveRemaining()==2400);
  fresh();care(2);moves(0);assert(!pet_host::moveRemaining());
  fresh();missing_assets=true;APP_POKEMON.exit();APP_POKEMON.enter();assert(pet_host::missing());APP_POKEMON.draw(DateTime{});stats();drawFrame();assert(canvas.front()==0xbeef&&canvas.back()==0xbeef);
  fresh();tap(310,100);APP_POKEMON.exit();host_nvs["pet3:world"][20]^=1;pet_host::reset();assert(pet_host::saveError()&&s().xp==0);APP_POKEMON.enter();drawFrame();
  fresh();host_nvs_fail=true;pet_host::reset();APP_POKEMON.enter();assert(pet_host::saveError());host_nvs_fail=false;step(10000);assert(!pet_host::saveError());
  // Reduced motion must survive a real codec/NVS controller reload.
  fresh();stats();tap(540,138);tap(90,88);assert(APP_POKEMON.frame_ms()==100);APP_POKEMON.exit();pet_host::reset();APP_POKEMON.enter();assert(APP_POKEMON.frame_ms()==100);
  std::cout<<"App lifecycle, gestures, snack location, NVS debounce/retry, 8 family saves, evolution, moves, missing assets PASS\n";
  std::ofstream manifest(std::string(argv[2])+"/manifest.csv");manifest<<"name,theme,species,kind\n";
  auto capture=[&](const std::string &name,int th,unsigned species,const char *kind){drawFrame();assert(canvas.front()==0xbeef&&canvas.back()==0xbeef);std::ofstream f(std::string(argv[2])+"/"+name+".rgb565",std::ios::binary);for(size_t i=1;i<canvas.size()-1;i++){char b[2]={char(canvas[i]&255),char(canvas[i]>>8)};f.write(b,2);}manifest<<name<<","<<th<<","<<species<<","<<kind<<"\n";};
  theme::set(theme::VFD);
  freshEgg();capture("lifecycle-egg",0,0,"egg");tap(320,88);tap(320,88);tap(320,88);assert(pet_host::world().stage==pet::LifeStage::ChooseStarter);capture("lifecycle-starter-choice",0,0,"starter-choice");
  tap(500,98);assert(pet_host::world().stage==pet::LifeStage::Companion&&s().species==63);capture("lifecycle-abra-habitat",0,63,"habitat");
  APP_POKEMON.exit();pet_host::reset();APP_POKEMON.enter();assert(s().species==63&&pet_host::world().stage==pet::LifeStage::Companion);
  freshEgg();step(180000);assert(pet_host::world().stage==pet::LifeStage::ChooseStarter);capture("lifecycle-timed-hatch",0,0,"starter-choice");
  freshEgg();APP_POKEMON.exit();pet_host::setRtc({2026,12,9,12,0,0});APP_POKEMON.enter();APP_POKEMON.exit();
  pet_host::setRtc({2026,12,9,12,3,0});pet_host::reset();APP_POKEMON.enter();
  assert(pet_host::world().stage==pet::LifeStage::ChooseStarter && "RTC hatches an egg after reboot");
  tap(500,55);APP_POKEMON.exit();pet_host::setRtc({2026,12,9,13,3,0});pet_host::reset();APP_POKEMON.enter();
  assert(s().elapsed_s==3600 && s().needs[0]<80 && pet::level(s())==2);
  APP_POKEMON.exit();pet_host::setRtc({2026,12,9,12,3,0});APP_POKEMON.enter();
  assert(s().elapsed_s==3600 && "RTC rollback must not age the pet");
  APP_POKEMON.exit();pet_host::setRtc({0,0,0,0,0,0});
  fresh();stats();tap(540,137);tap(420,137);
  assert(pet_host::view()==14 && "Options opens the Pokedex");
  capture("collection-dex",0,4,"pokedex");
  for(int i=0;i<20;++i)tap(450,143); // last page clamps safely
  capture("collection-dex-last",0,4,"pokedex");
  tap(550,143);assert(pet_host::view()==15);capture("collection-medals",0,4,"medals");
  fresh();care(0);tap(482,90);assert(s().weight>0);s().poops=3;care(3);assert(s().poops==0 && s().needs[3]==100);
  care(1);tap(490,90);capture("parity-strength-training",0,4,"training");
  for(unsigned i=0;i<4;++i){tap(320,100);step(100);}
  step(9600);assert(s().strength==1 && "bag round awards strength exactly once");
  step(1000);assert(s().strength==1);
  stats();tap(540,137);tap(94,137);tap(272,89);capture("parity-release-confirm",0,4,"ending");
  tap(400,131);assert(pet_host::world().stage==pet::LifeStage::Companion);
  tap(272,89);tap(210,131);step(2500);assert(pet_host::world().stage==pet::LifeStage::Egg);
  const uint16_t rolled=pet_host::world().egg_target;
  const bool rolledShiny=pet_host::world().egg_shiny;
  assert(rolled);
  char rolledKey[8];snprintf(rolledKey,sizeof(rolledKey),"%c%03u",rolledShiny?'s':'p',unsigned(rolled));
  if(!mapped_blobs.count(rolledKey)){
    std::ifstream f(std::string(argv[1])+"/assets/pokemon/"+rolledKey+".bin",std::ios::binary);
    assert(f.good());mapped_blobs[rolledKey]={std::istreambuf_iterator<char>(f),{}};
  }
  APP_POKEMON.exit();pet_host::reset();assert(pet_host::world().stage==pet::LifeStage::Egg);
  assert(pet_host::world().egg_target==rolled && pet_host::world().egg_shiny==rolledShiny);
  APP_POKEMON.enter();tap(320,88);tap(320,88);tap(320,88);
  assert(pet_host::world().stage==pet::LifeStage::Companion && s().species==rolled && s().shiny==rolledShiny);
  assert(pet::registered(pet_host::world(),rolled,rolledShiny));
  capture("collection-rolled-hatch",0,rolled,"habitat");
  assert(!pet_host::missing());
  choose(0);stats();tap(350,138);tap(500,139);assert(s().species==rolled);
  unsigned forms=0,effects=0,frames=0;
  for(int th=0;th<4;th++) {
    theme::set(static_cast<theme::Id>(th));
    for(const auto &sp:pet::SPECIES){
      fresh();choose(pet::familyIndex(sp.family));s().species=sp.id;s().xp=1500;s().elapsed_s=600;APP_POKEMON.exit();APP_POKEMON.enter();
      std::string prefix="theme"+std::to_string(th)+"-p"+std::to_string(sp.id);
      capture(prefix,th,sp.id,"habitat");++forms;
      if(th==0){
        char key[8];snprintf(key,sizeof(key),"p%03u",sp.id);pet::SpritePack p;assert(p.open(blobs[key].data(),blobs[key].size()));
        const auto &blob=blobs[key];
        auto le16=[](const uint8_t *b){return unsigned(b[0])|(unsigned(b[1])<<8);};
        size_t offset=7+le16(blob.data()+5)*2;
        for(unsigned a=0;a<blob[4];a++){
          unsigned action=blob[offset],w=blob[offset+1],h=blob[offset+2],count=blob[offset+3];offset+=4;
          uint32_t t=0;
          for(unsigned fidx=0;fidx<count;fidx++){
            pet::SpriteFrame f{};assert(p.frame(action,t,f));assert(f.action==action);
            assert(f.pixels==blob.data()+offset+count*2+fidx*w*h);
            assert(f.width*f.scale<=150&&f.baseline*f.scale<=108);
            for(int at:{132,310,516}){
              for(unsigned pixel=0;pixel<w*h;pixel++)if(f.pixels[pixel]!=255){
                int xx=at+(int(pixel%w)-int(w/2))*f.scale,yy=148+(int(pixel/w)-f.baseline)*f.scale;
                assert(xx>=50&&xx+f.scale<=596&&yy>=0&&yy+f.scale<=148); // all 8 prop zones + stats edge cleared
              }
              pet_host::forcePose(action,t,at);drawFrame();assert(canvas.front()==0xbeef&&canvas.back()==0xbeef);
            }
            t+=le16(blob.data()+offset+fidx*2);++frames;
          }
          offset+=count*2+w*h*count;
        }
        assert(offset==blob.size());
        for(unsigned action:{99,255}){pet::SpriteFrame f{};assert(p.frame(action,UINT32_MAX,f)&&f.action==0);}
      }
      if(sp.id==4){stats();capture(prefix+"-stats",th,sp.id,"stats");tap(350,138);capture(prefix+"-families",th,sp.id,"families");tap(620,86);stats();tap(250,138);capture(prefix+"-care",th,sp.id,"care");tap(620,86);stats();tap(540,138);capture(prefix+"-options",th,sp.id,"options");tap(620,86);}
    }
    bool seen[13]={};for(const auto &sp:pet::SPECIES)for(unsigned i=0;i<sp.move_count;i++){unsigned e=unsigned(sp.moves[i].effect);if(seen[e]||(sp.moves[i].effect==pet::Effect::Ghost && !strcmp(sp.moves[i].id,"lick")))continue;seen[e]=true;fresh();choose(pet::familyIndex(sp.family));s().species=sp.id;s().xp=1500;s().elapsed_s=600;APP_POKEMON.exit();APP_POKEMON.enter();moves(i);step(1200);capture("theme"+std::to_string(th)+"-effect"+std::to_string(e),th,sp.id,"move");++effects;}
    fresh();s().xp=450;stats();tap(60,65);capture("theme"+std::to_string(th)+"-evolution",th,4,"evolution");tap(200,130);capture("theme"+std::to_string(th)+"-evolving-from",th,4,"evolving-from");step(1200);capture("theme"+std::to_string(th)+"-evolving-to",th,5,"evolving-to");
    fresh();host_nvs_fail=true;step(10000);stats();capture("theme"+std::to_string(th)+"-save-error",th,4,"save-error");host_nvs_fail=false;
    fresh();missing_assets=true;APP_POKEMON.exit();APP_POKEMON.enter();capture("theme"+std::to_string(th)+"-missing",th,4,"missing");missing_assets=false;
  }
  unsigned expected_frames=0;
  for(const auto &entry:blobs){const auto &b=entry.second;size_t at=7+(unsigned(b[5])|(unsigned(b[6])<<8))*2;for(unsigned a=0;a<b[4];a++){unsigned w=b[at+1],h=b[at+2],n=b[at+3];expected_frames+=n;at+=4+n*2+w*h*n;}assert(at==b.size());}
  assert(forms==128&&effects==52&&frames==expected_frames&&frames>0);
  std::cout<<"Captured "<<forms<<" habitat forms + "<<effects<<" effect renders; "<<frames<<" exact source frames rendered at 3 walking positions with ASan/UBSan and framebuffer guards\n";
}
#endif // PET_HOST_TEST
