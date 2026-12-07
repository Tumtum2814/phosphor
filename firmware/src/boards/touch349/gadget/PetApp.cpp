#if defined(BOARD_TOUCH349) || defined(PET_HOST_TEST)
#include "PetApp.h"
#include "PetCatalog.h"
#include "PetSprites.h"
#include "Vfd.h"
#include "Theme.h"
#include "ThemeFonts.h"
#include "Settings.h"
#include "../../../core/Assets.h"
#include <Preferences.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#if !defined(PET_HOST_TEST)
#include <esp_random.h>
#endif

// Ambient landscape first; the inspector and 44px controls are separate surfaces.
namespace {
enum View : uint8_t { Habitat, Stats, CareMenu, Families, Moves, Options, Evolution };
pet::World saved;
Preferences prefs;
bool initialized=false, opened=false, dirty=false, storage=false, save_error=false, reduced=false, option_dirty=false;
View page=Habitat;
uint32_t last_tick=0, clock_ms=0, since_save=0, retry_ms=0;
uint32_t response_ms=0, notice_ms=0, level_ms=0, evolve_ms=0, move_ms=0, cooldown_ms=0, wander_ms=2000;
int32_t pos=310000, target=310000; // fixed point: no fractional movement lost at high loop rates
int food=-1;
uint8_t pose=0, gained_level=0;
char notice_text[48]="";
pet::Move move={nullptr,nullptr,pet::Effect::Fire};
uint16_t loaded=0;
pet::SpritePack pack, transition;
uint16_t transition_id=0;
bool assets_missing=true, transition_missing=false;
using vfd::rect;
using vfd::frame;
pet::State &state() { return pet::current(saved); }
int clampi(int x,int a,int b) { return x<a?a:x>b?b:x; }
uint32_t countdown(uint32_t v,uint32_t dt) { return v>dt?v-dt:0; }
uint32_t starterRandom() {
#if defined(PET_HOST_TEST)
  return uint32_t(random(0x7fffffffL)) % pet::STARTER_COUNT;
#else
  // ESP32 hardware RNG; STARTER_COUNT is eight, so modulo introduces no bias.
  return esp_random() % pet::STARTER_COUNT;
#endif
}
void notice(const char *s) { snprintf(notice_text,sizeof(notice_text),"%s",s); notice_ms=1800; }
void changed() { dirty=true; }
uint32_t sprite_generation=0;
void syncSprites() {
  uint32_t generation=assets::generation();
  if (sprite_generation==generation && assets::ok()) return;
  // open(nullptr,0) empties views without dereferencing their borrowed bytes.
  // Uploads and drawing share the UI loop; no mapping can change mid-frame.
  pack.open(nullptr,0); transition.open(nullptr,0);
  loaded=transition_id=0; assets_missing=true; transition_missing=state().accepted!=0;
  sprite_generation=generation;
}
void loadSprite(uint16_t id) {
  syncSprites();
  if (!assets::ok() || loaded==id) return;
  loaded=id;
  char name[8]; snprintf(name,sizeof(name),"p%03u",unsigned(id));
  uint32_t size=0; const uint8_t *bytes=assets::find(name,&size);
  assets_missing=!pack.open(bytes,size);
}
void loadTransition() {
  syncSprites();
  if (!assets::ok()) return;
  if (!state().accepted) {
    transition.open(nullptr,0); transition_id=0; transition_missing=false; return;
  }
  if (transition_id==state().accepted) return;
  transition_id=state().accepted; char name[8];snprintf(name,sizeof(name),"p%03u",unsigned(transition_id));
  uint32_t size=0; const uint8_t *bytes=transition_id?assets::find(name,&size):nullptr;
  transition_missing=transition_id && !transition.open(bytes,size);
}
void save(bool force=false) {
  if (!dirty || (!force && (since_save<10000 || retry_ms))) return;
  uint8_t bytes[pet::SAVE_CAPACITY];
  size_t n=pet::encode(saved,bytes,sizeof(bytes));
  if (!storage) storage=prefs.begin("pet3",false);
  bool ok=storage && n && prefs.putBytes("world",bytes,n)==n;
  if (ok && option_dirty) { ok=prefs.putBool("reduced",reduced)==1; if(ok)option_dirty=false; }
  if (ok) { dirty=false; save_error=false; since_save=0; }
  else { save_error=true; retry_ms=10000; }
}
void resetMotion() {
  page=Habitat; pos=target=310000; food=-1; pose=state().sleeping?3:0;
  response_ms=notice_ms=level_ms=move_ms=cooldown_ms=0; wander_ms=2000;
  evolve_ms=state().accepted?(reduced?250:2400):0; loaded=0; transition_id=0;
  if(saved.stage==pet::LifeStage::Companion){loadSprite(state().species);if(state().accepted)loadTransition();}
  else {pack.open(nullptr,0);transition.open(nullptr,0);assets_missing=false;transition_missing=false;}
}
void enter() {
  if (!initialized) PetApp_Begin();
  opened=true; last_tick=millis(); resetMotion();
}
void leave() { save(true); opened=false; }
void afterCare(pet::Care action) {
  uint8_t before=pet::level(state());
  if (pet::care(state(),action)) changed();
  if (pet::level(state())>before) { gained_level=pet::level(state()); level_ms=2400; notice("LEVEL UP!"); }
}
void startMove(unsigned i) {
  const auto *s=pet::species(state().species);
  if (!s || i>=s->move_count) return;
  if (state().sleeping) { notice("WAKE FIRST"); return; }
  if (cooldown_ms || state().accepted) { notice("MOVE COOLING DOWN"); return; }
  move=s->moves[i]; move_ms=2400; cooldown_ms=5000; target=pos; response_ms=0; page=Habitat;
  // Do not use source Hurt (5) as a victory pose. Authentic idle/walk fallback is intentional.
  pose=0; notice(move.name);
}
void tick() {
  if (!opened) return;
  uint32_t now=millis(),dt=now-last_tick; last_tick=now; dt=dt>100?100:dt;
  if (!dt) return;
  clock_ms+=dt; since_save=min(uint32_t(10000),since_save+dt); retry_ms=countdown(retry_ms,dt);
  response_ms=countdown(response_ms,dt); notice_ms=countdown(notice_ms,dt); level_ms=countdown(level_ms,dt);
  move_ms=countdown(move_ms,dt); cooldown_ms=countdown(cooldown_ms,dt); wander_ms=countdown(wander_ms,dt);
  if(saved.stage!=pet::LifeStage::Companion){
    const pet::LifeStage before=saved.stage;const uint32_t egg_ms=saved.egg_elapsed_ms;
    const uint8_t taps=saved.egg_taps;pet::advance(saved,dt);
    if(before!=saved.stage||egg_ms!=saved.egg_elapsed_ms||taps!=saved.egg_taps){changed();if(saved.stage==pet::LifeStage::ChooseStarter){notice("THE EGG IS READY!");save(true);}}
  } else if (state().accepted) {
    evolve_ms=countdown(evolve_ms,dt);
    if (!evolve_ms && pet::finish(state())) { changed(); loadSprite(state().species); notice(pet::species(state().species)->name); save(true); }
  } else {
    const pet::State before=state();
    pet::advance(state(),dt);
    if(before.elapsed_s!=state().elapsed_s || before.sub_ms!=state().sub_ms ||
       before.care_wait_ms!=state().care_wait_ms || before.xp!=state().xp ||
       before.sleeping!=state().sleeping || memcmp(before.needs,state().needs,sizeof(before.needs))) changed();
    if (state().sleeping) pose=3;
    else if (response_ms || move_ms || level_ms) { /* short local response */ }
    else {
      int32_t dx=target-pos, step=int32_t(dt)*32;
      if (dx>1000 || dx<-1000) { pose=dx<0?1:2; pos+=dx<0?-min(-dx,step):min(dx,step); }
      else if (food>=0 && abs(pos-food*1000)<=1000) {
        food=-1; afterCare(pet::Care::Feed); pose=4; response_ms=2000; notice("YUM");
      } else {
        pose=0;
        if (!wander_ms) { target=(132+((clock_ms/1000)*83)%384)*1000; wander_ms=6000; }
      }
    }
  }
  save();
}
bool hit(int x,int y,int bx,int by,int w,int h=44) { return x>=bx&&x<bx+w&&y>=by&&y<by+h; }
bool gesture(Gesture g,int x,int y) {
  if (g!=Gesture::Tap && g!=Gesture::LongPress) return false;
  if (x<0||x>=640||y<0||y>=172) return false;
  if(saved.stage==pet::LifeStage::Egg){
    if(hit(x,y,220,38,200,104)){
      if(pet::tapEgg(saved)){changed();notice(saved.stage==pet::LifeStage::ChooseStarter?"THE EGG IS READY!":"A CRACK APPEARS...");save(true);}
    }
    return true;
  }
  if(saved.stage==pet::LifeStage::ChooseStarter){
    for(unsigned i=0;i<9;++i){
      const int bx=14+(i%3)*204,by=38+(i/3)*42;
      if(!hit(x,y,bx,by,184,32))continue;
      const uint16_t *options=pet::starterIds();
      const uint16_t id=i==0?options[starterRandom()]:options[i-1];
      if(pet::chooseStarter(saved,id)){changed();resetMotion();notice(pet::species(id)->name);save(true);}
      return true;
    }
    return true;
  }
  if (state().accepted) return true;
  if (page==Evolution) {
    if (hit(x,y,144,112,166)) {
      if (pet::accept(state())) { changed(); evolve_ms=reduced?250:2400; loadTransition(); move_ms=0; target=pos; page=Habitat; save(true); }
    } else if (hit(x,y,330,112,166)) { pet::defer(state()); changed(); page=Stats; save(true); }
    return true;
  }
  if (hit(x,y,596,55,44,63)) { page=page==Habitat?Stats:Habitat; return true; }
  if (page==Stats) {
    if (hit(x,y,20,44,192) && pet::pending(state())) page=Evolution;
    else if (hit(x,y,224,116,84)) page=CareMenu;
    else if (hit(x,y,316,116,84)) page=Families;
    else if (hit(x,y,408,116,84)) page=Moves;
    else if (hit(x,y,500,116,84)) page=Options;
    return true;
  }
  if (page==CareMenu) {
    const pet::Care actions[]={pet::Care::Feed,pet::Care::Play,pet::Care::Sleep,pet::Care::Clean};
    const char *labels[]={"YUM","HAPPY","RESTING","SPARKLING"};
    for(int i=0;i<4;i++) if(hit(x,y,22+i*140,70,130)) {
      if (i!=2 && state().sleeping) { notice("WAKE FIRST"); return true; }
      afterCare(actions[i]); notice(i==2&&!state().sleeping?"AWAKE":labels[i]);
      pose=i==0?4:i==2&&state().sleeping?3:i==1?7:9;
      target=pos; food=-1; response_ms=2000; page=Habitat; return true;
    }
    return true;
  }
  if (page==Families) {
    for(unsigned i=0;i<pet::FAMILY_COUNT;i++) if(hit(x,y,18+(i%4)*151,43+(i/4)*40,140,34)) {
      save(true);
      if (pet::selectFamily(saved,pet::FAMILY_IDS[i])) { changed(); resetMotion(); save(true); }
      return true;
    }
    return true;
  }
  if (page==Moves) {
    for(unsigned i=0;i<2;i++) if(hit(x,y,22+i*280,66,264)) startMove(i);
    return true;
  }
  if (page==Options) {
    if(hit(x,y,22,68,260)) { reduced=!reduced; option_dirty=true; changed(); }
    if(hit(x,y,310,68,260)) { save(true); notice(save_error?"SAVE FAILED / RETRY":"PROGRESS SAVED"); }
    return true;
  }
  if (state().sleeping) { notice("RESTING"); return true; }
  if (abs(x-int(pos/1000))<75 && y>=40&&y<142) {
    afterCare(pet::Care::Pet); target=pos; pose=9; response_ms=1200; notice("HAPPY");
  } else if(y>=112) {
    target=clampi(x,132,516)*1000; response_ms=0; wander_ms=8000;
    if(y>=142) { food=target/1000; notice("SNACK"); } else notice("ON MY WAY");
  }
  return true;
}
void text(const char*s,int x,int y,uint16_t color) { vfd::text(s,x,y,1,vfd::Ink{color}); }
void button(const char*s,int x,int y,int w,uint16_t color) {
  frame(x,y,w,44,color); text(s,x+(w-vfd::textWidth(s,1))/2,y+18,color);
}
void edge() { rect(628,75,2,22,vfd::DIM); rect(625,82,2,8,vfd::DIM); }
void line(int x,int y,int xx,int yy,uint16_t c) {
  int dx=abs(xx-x),sx=x<xx?1:-1,dy=-abs(yy-y),sy=y<yy?1:-1,err=dx+dy;
  for(;;) { rect(x,y,1,1,c); if(x==xx&&y==yy) break; int e=err*2; if(e>=dy){err+=dy;x+=sx;} if(e<=dx){err+=dx;y+=sy;} }
}
uint16_t rgb(unsigned c) { return px::rgb((c>>16)&255,(c>>8)&255,c&255); }
void props(const uint16_t *e) {
  const uint8_t mask=pet::propMask(state());
  const int xs[]={150,245,425,190,478,8,350,4},ys[]={154,155,155,151,153,78,151,4};
  uint16_t leaf=e[6],light=e[7],dark=e[1],wood=e[3];
  for(int p=0;p<8;p++) if(mask&(1<<p)) {
    int x=xs[p],y=ys[p];
    switch(p) {
      case 0: for(int i=0;i<5;i++){rect(x+i*5,y+7-i%2*4,2,9+i%2*4,leaf);rect(x+i*5+2,y+4,2,5,light);} break;
      case 1: for(int i=0;i<3;i++){rect(x+3+i*7,y+5,2,10,leaf);rect(x+i*7,y+2,7,3,light);rect(x+2+i*7,y,3,7,light);rect(x+3+i*7,y+2,2,2,dark);} break;
      case 2: for(int i=0;i<2;i++){rect(x+3+i*12,y+6+i*2,3,8-i*2,wood);rect(x+i*12,y+3+i*2,10,4,light);rect(x+2+i*12,y+i*2,6,3,light);rect(x+2+i*12,y+3+i*2,2,2,dark);} break;
      case 3: rect(x+3,y+5,22,15,dark);rect(x,y+2,28,6,wood);rect(x+4,y,20,3,light);rect(x+7,y+3,14,2,dark);rect(x+7,y+10,2,8,wood);rect(x+20,y+8,2,11,wood);break;
      case 4: rect(x+6,y,36,16,e[2]);rect(x,y+4,48,8,e[2]);rect(x+9,y+4,25,2,wood);rect(x+19,y+10,20,2,wood);rect(x+3,y+12,6,3,leaf);break;
      case 5: rect(x+5,y+19,32,29,wood);for(int i=0;i<6;i++)rect(x+3+i*3,y+16-i*3,36-i*6,4,dark);rect(x+14,y+29,14,19,dark);rect(x+4,y+44,34,4,leaf);rect(x+7,y+22,28,2,light);break;
      case 6: rect(x+4,y+12,24,9,wood);rect(x,y+10,32,4,light);rect(x+6,y+11,20,3,dark);rect(x+3,y+1,3,10,wood);rect(x+26,y+1,3,10,wood);rect(x+1,y,30,3,light);rect(x+15,y+2,2,7,dark);rect(x+12,y+7,8,3,light);rect(x+9,y+16,2,4,dark);rect(x+21,y+15,2,5,dark);break;
      case 7: {
        rect(x+13,y+25,18,43,wood);rect(x+16,y+21,12,5,dark);rect(x+11,y+28,22,4,light);rect(x+19,y+53,6,15,dark);rect(x+18,y+36,8,9,dark);rect(x+20,y+37,3,6,light);
        float a=reduced?0:clock_ms*.0009f;
        for(int b=0;b<4;b++)for(int r=4;r<=18;r+=3){float angle=a+b*1.5707963f;rect(x+22+lroundf(cosf(angle)*r)-2,y+22+lroundf(sinf(angle)*r)-2,4,4,r<10?dark:light);}
        rect(x+19,y+19,6,6,dark);rect(x+21,y+21,2,2,light);break;
      }
    }
  }
}
bool hasType(const pet::Species &s,pet::PokemonType type){return s.primary==type||s.secondary==type;}
void typeDecor(pet::PokemonType type,const uint16_t *e,bool secondary){
  const uint16_t c=secondary?e[7]:e[6],dim=secondary?e[3]:e[2],dark=e[1],hot=e[7];
  switch(type){
    case pet::PokemonType::Grass:
      for(int x:{18,64,500,540}){rect(x+8,97,3,37,dark);rect(x,78,20,20,c);rect(x+13,67,19,23,dim);rect(x+25,82,16,20,c);rect(x+9,132,27,3,dark);}break;
    case pet::PokemonType::Fire:
      // A visible volcanic ridge with a hot crater, lava spill and drifting embers.
      line(510,132,547,91,c);line(547,91,559,96,hot);line(559,96,572,91,hot);line(572,91,610,132,c);
      rect(510,131,100,5,dark);line(536,132,544,122,hot);line(544,122,550,132,dim);
      line(565,132,573,117,hot);line(573,117,580,132,dim);
      for(int x:{22,53,548,577}){rect(x,72+(x%3)*8,3,5,hot);rect(x+4,88+(x%2)*5,2,3,dim);}break;
    case pet::PokemonType::Water:
      for(int x:{0,38,76,528,566,604}){rect(x,148,34,3,c);rect(x+7,154,27,2,dim);rect(x+12,160,20,2,c);}break;
    case pet::PokemonType::Electric:
      for(int x:{36,572}){line(x,132,x+8,79,c);line(x+8,79,x+1,99,c);line(x+1,99,x+20,96,c);line(x+20,96,x+10,132,c);rect(x-3,132,27,4,dark);}break;
    case pet::PokemonType::Ghost:
      for(int x:{8,54,500}){rect(x,80,48,2,c);rect(x+8,87,44,2,dim);rect(x+15,94,38,2,c);}rect(540,108,24,29,dark);frame(534,103,36,34,c);rect(542,112,4,4,dim);rect(559,112,4,4,dim);break;
    case pet::PokemonType::Psychic:
      frame(22,52,58,48,c);frame(31,61,40,30,dim);rect(47,56,5,5,c);rect(32,103,4,4,dim);rect(65,45,4,4,c);frame(520,68,48,40,c);frame(529,76,30,24,dim);rect(538,53,4,4,c);break;
    case pet::PokemonType::Rock:
      for(int x:{24,68,544,590}){rect(x,132,32,16,dark);rect(x+4,126,21,7,c);rect(x+10,120,9,7,dim);rect(x+8,132,4,3,dim);}break;
    case pet::PokemonType::Ground:
      for(int x:{0,48,534,584}){rect(x,143,52,4,c);rect(x+8,150,44,4,dark);rect(x+16,157,35,4,dim);}break;
    case pet::PokemonType::Flying:
      for(int x:{20,86,508}){rect(x,37,42,3,dim);rect(x+9,31,25,4,c);rect(x+18,27,12,4,dim);}line(48,61,57,57,c);line(57,57,66,61,c);line(527,67,535,63,c);line(535,63,543,67,c);break;
    case pet::PokemonType::Bug:
      for(int x:{28,72,536,580}){rect(x+8,111,2,27,dark);for(int dx:{-6,5}){rect(x+dx,106,8,6,c);rect(x+dx+2,104,4,3,dim);}rect(x+7,104,4,7,dim);rect(x+5,136,9,3,c);}break;
    case pet::PokemonType::Poison:
      for(int x:{28,72,536,580}){rect(x+9,122,3,17,dark);rect(x+4,120,14,4,c);rect(x+6,115,10,6,dim);rect(x+9,112,4,4,c);}for(int x:{18,564}){rect(x,103,19,3,c);rect(x+6,98,8,5,dim);}break;
    case pet::PokemonType::Fighting:
      rect(48,78,4,57,dark);rect(31,78,37,4,c);rect(37,84,25,24,dim);rect(42,88,15,16,dark);rect(568,89,4,45,dark);rect(552,88,36,4,c);rect(558,94,24,18,dim);break;
    case pet::PokemonType::Normal:
      line(42,58,51,53,c);line(51,53,60,58,c);line(72,71,81,66,c);line(81,66,90,71,c);rect(34,122,3,10,dim);rect(94,115,3,11,c);break;
    default: break;
  }
}
void landscape() {
  static const unsigned colors[4][8]={
    {0x000b0e,0x08262a,0x103b3c,0x185050,0x082d2c,0x0c3a35,0x267868,0x42958c},
    {0x352879,0x483d8b,0x6c5eb5,0x76709e,0x344e36,0x405d39,0x588d43,0xb8c76f},
    {0x183a66,0x355b87,0x567e97,0x86a6ad,0x244f41,0x396448,0x729753,0xd7bd77},
    {0x181a50,0x383878,0x7060a0,0xb090b0,0x283c20,0x405c28,0x5c8030,0xb8b060}};
  uint16_t e[8]; for(int i=0;i<8;i++)e[i]=rgb(colors[theme::current()][i]);
  const pet::Species *sp=pet::species(state().species);
  if(hasType(*sp,pet::PokemonType::Water)){e[1]=rgb(0x204956);e[2]=rgb(0x396c79);e[4]=rgb(0x244a49);e[6]=rgb(0x7da9a1);}
  if(hasType(*sp,pet::PokemonType::Ghost)){e[0]=rgb(theme::current()==theme::VFD?0x080d19:0x24243c);e[1]=rgb(0x303447);e[2]=rgb(0x4d5265);e[4]=rgb(0x303d3c);e[6]=rgb(0x768383);}
  if(hasType(*sp,pet::PokemonType::Electric)){e[3]=rgb(0xb8b88b);e[7]=rgb(0xd4c381);}
  vfd::clear(e[0]);
  for(int x=0;x<640;x+=4){int h=lroundf(60+22*sinf(x/78.f)+12*sinf(x/31.f));rect(x,h,4,132-h,e[1]);int n=lroundf(93+14*sinf(x/92.f+1)+7*sinf(x/27.f));rect(x,n,4,132-n,e[2]);}
  rect(475,23,22,18,e[3]);rect(470,28,32,9,e[3]);rect(480,19,12,26,e[3]);
  const int clouds[][3]={{62,28,52},{220,45,36},{548,58,40}};
  for(auto &c:clouds){rect(c[0],c[1],c[2],3,e[1]);rect(c[0]+8,c[1]-4,c[2]-19,4,e[1]);}
  const int reeds[][2]={{35,92},{565,98},{590,106}};
  for(auto &r:reeds){int x=r[0],y=r[1];rect(x+9,y,4,42,e[1]);rect(x,y+10,23,6,e[1]);rect(x+4,y,15,26,e[1]);}
  rect(0,126,640,46,e[4]);rect(0,137,640,35,e[5]);
  if(theme::current()==theme::ATARI){rect(0,126,640,7,rgb(0x5c8030));rect(0,157,640,15,rgb(0x643818));}
  for(int y=143;y<172;y+=3){int w=76+lroundf((y-143)*1.7f);rect(0,y,w,3,e[2]);rect(8+(y%13)*3,y,w/2,1,e[3]);}
  for(int i=0;i<51;i++){int x=(i*97+19)%640,y=128+(i*17)%42;if(x<130&&y>142)continue;rect(x,y,3,1,e[6]);if(i%3==0)rect(x+1,y-3,1,4,e[6]);if(i%11==0)rect(x,y-3,2,2,e[7]);}
  rect(548,133,21,7,e[1]);rect(552,129,12,7,e[2]);
  typeDecor(sp->primary,e,false);
  if(sp->secondary!=pet::PokemonType::None)typeDecor(sp->secondary,e,true);
  props(e);
}
void creature(int x,int ground,uint8_t action,int maxScale=3,bool evolved=false) {
  loadSprite(state().species);
  loadTransition();
  pet::SpriteFrame f{}; const auto &source=evolved?transition:pack;
  if(!source.frame(action,reduced?0:clock_ms,f)) return;
  int scale=min(f.scale,maxScale); if(ground==154)scale=min(scale,max(1,70/f.baseline));
  int left=x-(int(f.width)/2)*scale,top=ground-f.baseline*scale;
  for(int y=0;y<f.height;y++)for(int xx=0;xx<f.width;xx++){
    unsigned p=f.pixels[y*f.width+xx];
    if(p==255||p>=f.palette_count)continue;
    uint16_t c=f.palette[p*2]|uint16_t(f.palette[p*2+1])<<8;
    rect(left+xx*scale,top+y*scale,scale,scale,c);
  }
}
void effect() {
  if(!move_ms)return;
  float t=reduced?.55f:(2400-move_ms)/2400.f;
  int x=clampi(pos/1000,100,420),y=105; float reach=100*t;
  static const unsigned colors[]={0x69b67d,0x77cced,0xffe18a,0xbca4df,0xc3ddd7,0xe4e1cc,0xc797d8,0xffb267,0xe4e5db,0xc4b0ee,0xa49476,0x967552,0xd77658};
  uint16_t c=rgb(colors[unsigned(move.effect)]);
  if(!strcmp(move.id,"razor-leaf")){for(int i=0;i<7;i++){int lx=x+25+fmodf(t+i/7.f,1)*105,ly=y+sinf(i+t*5)*20;line(lx,ly,lx+10,ly-5,c);line(lx+10,ly-5,lx+6,ly+3,c);}}
  else if(move.effect==pet::Effect::Vine){for(int dy:{-12,12}){for(int i=0;i<8;i++)line(x+i*reach/8,y+dy+sinf(i*.8f+t*4)*7,x+(i+1)*reach/8,y+dy+sinf((i+1)*.8f+t*4)*7,c);rect(x+reach,y+dy,8,4,c);}}
  else if(move.effect==pet::Effect::Electric){int px=x,py=y;for(int i=1;i<=8;i++){int nx=x+i*14,ny=y+(i%2?-15:12)+sinf(t*6+i)*4;line(px,py,nx,ny,c);line(px+1,py,nx+1,ny,c);px=nx;py=ny;}}
  else if(move.effect==pet::Effect::Silk){for(int i=0;i<4;i++)line(x,y,x+50+reach,y-28+i*17,c);for(int i=0;i<5;i++)line(x+30+i*20,y-15,x+30+i*20,y+16,c);}
  else if(move.effect==pet::Effect::Harden){int inset=reduced?0:int(t*3);frame(x-30+inset,64+inset,60-inset*2,80-inset*2,c);frame(x-34,60,68,88,vfd::DIM);for(int dy:{60,140}){line(x-35,dy,x-24,dy-7,c);line(x+24,dy-7,x+35,dy,c);}}
  else if(move.effect==pet::Effect::Psychic){for(int i=0;i<4;i++){int r=12+i*12+int(t*15)%12;frame(x+35-r,y-r,r*2,r*2,c);rect(x+30+i*8,y-3,5,5,vfd::LIT);}}
  else if(move.effect==pet::Effect::Rock||move.effect==pet::Effect::Ground){for(int i=0;i<9;i++){int px=x+24+i*13+int(t*30)%13,py=y+12+(i*17)%31;rect(px,py,5+i%3,4+i%3,c);rect(px+1,py-2,3,2,vfd::LIT);}}
  else if(move.effect==pet::Effect::Fighting){for(int i=0;i<5;i++){int px=x+28+i*18+int(t*50)%18;line(px,y-13,px+12,y+12,c);line(px+12,y+12,px+22,y-3,c);rect(px+7,y-15,10,4,vfd::LIT);}}
  else if(!strcmp(move.id,"lick")){line(x,y,x+25+reach,y+4,c);line(x,y+2,x+25+reach,y+6,c);rect(x+25+reach,y,9,9,c);}
  else if(!strcmp(move.id,"water-gun")||!strcmp(move.id,"flamethrower")||!strcmp(move.id,"hydro-pump")){int n=!strcmp(move.id,"hydro-pump")?5:!strcmp(move.id,"flamethrower")?4:2;for(int i=0;i<n;i++){int py=y+(i-n/2)*5;line(x+16,py,x+35+reach,py+sinf(t*5+i)*3,c);rect(x+35+reach,py-2,6,5,c);}}
  else for(int i=0;i<12;i++){float phase=fmodf(t+i/12.f,1);int px=x+28+phase*115,py=y+sinf(i*2.4f+phase*5)*18;if(move.effect==pet::Effect::Gust){line(px,py,px+20,py-6,c);line(px+20,py-6,px+25,py-2,c);}else if(move.effect==pet::Effect::Ghost||move.effect==pet::Effect::Poison){frame(px,py,8+i%3*2,8+i%3*2,c);if(move.effect==pet::Effect::Ghost)rect(px+3,py+3,2,2,vfd::BG);}else{rect(px,py,5+i%3,5+i%3,c);if(move.effect==pet::Effect::Fire)rect(px+2,py-4,3,7,rgb(0xe87555));}}
}
void clockOverlay(const DateTime &now){
  int hour=now.hour;
  if(!settings::h24())hour=hour%12==0?12:hour%12;
  char b[8];snprintf(b,sizeof(b),"%02d:%02d",hour,now.minute);
  rect(548,3,80,22,vfd::BG);frame(548,3,80,22,vfd::DIM);
  text(b,556,9,vfd::LIT);
}
void eggScreen(){
  vfd::clear();
  text("A NEW EGG",22,12,vfd::HOT);
  const int cx=320,cy=89;
  // A hand-built VFD egg silhouette; widening bottom bands expose three saved crack stages.
  for(int dy=-34;dy<=34;dy+=2){
    const float q=(dy+34)/68.f;
    const int half=lroundf(52.f*sqrtf(q*(1.f-q))*(.82f+.55f*q));
    rect(cx-half,cy+dy,half*2,2,dy<6?vfd::LIT:vfd::DIM);
  }
  rect(cx-10,cy-17,4,7,vfd::LIT);
  for(int i=0;i<saved.egg_taps;i++){
    int x=cx-15+i*13,y=cy-3+(i%2)*6;
    line(x,y,x+4,y-6,vfd::HOT);line(x+4,y-6,x+8,y,vfd::HOT);line(x+8,y,x+12,y-5,vfd::HOT);
  }
  for(unsigned i=0;i<3;i++)rect(298+i*15,133,9,3,i<saved.egg_taps?vfd::HOT:vfd::GHOST);
  text("TAP THE EGG TO HELP IT HATCH",174,149,vfd::DIM);
}
void starterScreen(){
  vfd::clear();text("CHOOSE YOUR COMPANION",18,12,vfd::HOT);
  static const char *labels[]={"RANDOM","BULBASAUR","CHARMANDER","PIKACHU","GASTLY","ABRA","GEODUDE","MACHOP","PIDGEY"};
  for(unsigned i=0;i<9;i++){
    int x=14+(i%3)*204,y=38+(i/3)*42;
    frame(x,y,184,38,i==0?vfd::HOT:vfd::LIT);
    text(labels[i],x+(184-vfd::textWidth(labels[i],1))/2,y+15,i==0?vfd::HOT:vfd::LIT);
  }
}
void stats() {
  vfd::clear(); const auto *s=pet::species(state().species);
  text(s->name,22,10,vfd::LIT); char buf[64];snprintf(buf,sizeof(buf),"LV %u / XP %u",pet::level(state()),state().xp);text(buf,24,26,vfd::LIT);
  creature(115,154,pose,pet::pending(state())?2:3);
  if(pet::pending(state()))button("EVOLVE >",20,44,192,vfd::HOT);
  const char *names[]={"FOOD","JOY","ENERGY","HYGIENE"};
  for(int i=0;i<4;i++){int y=17+i*22; text(names[i],232,y,vfd::LIT);rect(330,y,210,8,vfd::GHOST);rect(330,y,state().needs[i]*210/100,8,state().needs[i]<50?vfd::HOT:vfd::LIT);snprintf(buf,sizeof(buf),"%u",state().needs[i]);text(buf,548,y,vfd::LIT);}
  text(save_error?"! SAVE FAILED / RETRY IN OPTIONS":assets_missing?"POKEMON ASSETS MISSING":"ACTIVE TIME ONLY / NO OFFLINE DECAY",224,104,save_error||assets_missing?vfd::HOT:vfd::DIM);
  button("CARE",224,116,84,vfd::LIT);button("FAMILY",316,116,84,vfd::LIT);button("MOVES",408,116,84,vfd::LIT);button("OPTIONS",500,116,84,vfd::LIT);
}
void draw(const DateTime &now) {
  vfd::noClip(); vfd::Style previous=vfd::style(),style=previous;
  style.font=theme::current()==theme::C64?&C64_FONT:theme::current()==theme::AMIGA?&AMIGA_FONT:&vfd::VFD_FONT;
  vfd::setStyle(style);
  if(saved.stage==pet::LifeStage::Egg)eggScreen();
  else if(saved.stage==pet::LifeStage::ChooseStarter)starterScreen();
  else if(page==Stats)stats();
  else if(page==CareMenu){vfd::clear();text("CARE / TOUCH AN ACTION",22,18,vfd::HOT);const char *labels[]={"FEED","PLAY",state().sleeping?"WAKE":"SLEEP","CLEAN"};for(int i=0;i<4;i++)button(labels[i],22+i*140,70,130,vfd::LIT);text("ONLY MEANINGFUL CARE EARNS XP / COOLDOWN APPLIES",22,140,vfd::DIM);}
  else if(page==Families){vfd::clear();text("CHOOSE A FAMILY / EACH HAS ITS OWN PROGRESS",20,17,vfd::HOT);for(unsigned i=0;i<pet::FAMILY_COUNT;i++){const auto *s=pet::species(pet::FAMILY_IDS[i]);int x=18+(i%4)*151,y=43+(i/4)*40;frame(x,y,140,34,s->family==pet::species(state().species)->family?vfd::HOT:vfd::LIT);text(s->name,x+(140-vfd::textWidth(s->name,1))/2,y+13,s->family==pet::species(state().species)->family?vfd::HOT:vfd::LIT);}}
  else if(page==Moves){vfd::clear();text(pet::species(state().species)->name,22,14,vfd::HOT);text("VISUAL PLAY ONLY / NO BATTLE OR XP / 5S COOLDOWN",22,32,vfd::DIM);const auto *s=pet::species(state().species);for(unsigned i=0;i<s->move_count;i++)button(s->moves[i].name,22+i*280,66,264,vfd::LIT);}
  else if(page==Options){vfd::clear();text("OPTIONS / SWIPE LEFT OR RIGHT TO EXIT APP",22,18,vfd::HOT);button(reduced?"MOTION: REDUCED":"MOTION: NORMAL",22,68,260,vfd::LIT);button("RETRY / SAVE NOW",310,68,260,vfd::LIT);text(save_error?"! NVS SAVE FAILED / PROGRESS STILL IN MEMORY":"SAVE EVERY 10S / ON EXIT / FAMILY / EVOLUTION",22,132,save_error?vfd::HOT:vfd::DIM);}
  else {
    landscape();
    if(page==Evolution){
      rect(116,10,408,152,vfd::BG);frame(116,10,408,152,vfd::DIM);text("READY TO EVOLVE?",142,23,vfd::HOT);
      char b[64]; auto *s=pet::species(state().species);auto *next=pet::species(pet::pending(state()));snprintf(b,sizeof(b),"%s > %s",s->name,next?next->name:"?");text(b,142,43,vfd::LIT);
      text("YOUR CHOICE. NO CHANGE UNTIL YOU TAP.",142,63,vfd::DIM);text("LATER KEEPS YOUR CURRENT POKEMON.",142,83,vfd::DIM);
      text(s->evolution==pet::EvolutionKind::Item?"USE THUNDER STONE":s->evolution==pet::EvolutionKind::Trade?"SIMULATED TRADE / NOT NETWORK":"WITNESS EVOLUTION",142,98,vfd::HOT);
      button("WITNESS",144,112,166,vfd::HOT);button("LATER",330,112,166,vfd::LIT);
    } else {
      rect(pos/1000-21,148,42,3,vfd::BG);
      if(food>=0){rect(food-5,144,10,8,vfd::HOT);rect(food-3,142,6,2,vfd::HOT);rect(food,139,2,4,vfd::KELP);}
      creature(pos/1000,148,state().accepted?0:pose,3,state().accepted && !reduced && evolve_ms<=1600);effect();
      if(state().accepted){rect(140,14,360,24,vfd::BG);text("EVOLVING / WITNESSED TRANSITION",155,22,vfd::HOT);for(int dx:{-85,83,-66,65}){rect(pos/1000+dx,76+abs(dx)%30,6,2,vfd::HOT);rect(pos/1000+dx+2,74+abs(dx)%30,2,6,vfd::HOT);}}
      else if(level_ms){rect(230,14,180,38,vfd::BG);text("LEVEL UP!",270,20,vfd::HOT);char b[24];snprintf(b,sizeof(b),"LEVEL %u",gained_level);text(b,270,38,vfd::LIT);}
      else if(notice_ms){int x=clampi(pos/1000-24,10,640-vfd::textWidth(notice_text,1)-10);rect(x-5,48,vfd::textWidth(notice_text,1)+10,18,vfd::BG);text(notice_text,x,53,vfd::LIT);}
      if(assets_missing || (state().accepted&&transition_missing)){rect(156,54,360,45,vfd::BG);text("POKEMON ASSETS MISSING",170,62,vfd::HOT);text("OPEN STATS > / INSTALL ASSET PACK",170,81,vfd::LIT);}
    }
  }
  clockOverlay(now);if(saved.stage==pet::LifeStage::Companion)edge();vfd::setStyle(previous);
}
void icon(int x,int y,uint16_t color){frame(x+4,y+4,40,40,color);rect(x+4,y+23,40,3,color);frame(x+18,y+18,12,12,color);}
uint32_t frameMs(){return reduced?100:50;}
} // namespace

void PetApp_Begin() {
  saved=pet::freshWorld(); storage=prefs.begin("pet3",false); save_error=!storage;
  if(storage){uint8_t bytes[pet::SAVE_CAPACITY];size_t n=prefs.getBytesLength("world");if(n){if(n<=sizeof(bytes)&&prefs.getBytes("world",bytes,n)==n&&pet::decode(bytes,n,saved)){}else save_error=true;}}
  reduced=storage&&prefs.getBool("reduced",false); option_dirty=false;
  initialized=true; dirty=false; since_save=retry_ms=clock_ms=0; opened=false; resetMotion();
}
const App APP_POKEMON={"pokemon","POKEMON","POKEMON",icon,false,true,enter,leave,draw,gesture,tick,frameMs,nullptr,nullptr,nullptr};
#ifdef PET_HOST_TEST
namespace pet_host {
pet::World &world(){return saved;} int view(){return page;} int x(){return pos/1000;} int snack(){return food;}
bool missing(){return assets_missing;} bool saveError(){return save_error;} uint32_t moveRemaining(){return move_ms;}
void reset(){initialized=false;loaded=0;reduced=false;PetApp_Begin();}
void forcePose(uint8_t action,uint32_t time_ms,int at_x){pose=action;response_ms=5000;if(time_ms!=UINT32_MAX)clock_ms=time_ms;pos=target=at_x*1000;}
}
#endif
#endif
