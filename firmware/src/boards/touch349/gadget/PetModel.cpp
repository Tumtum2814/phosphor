#include "PetModel.h"
#include "PetCatalog.h"
namespace pet {
const uint16_t *starterIds(){static const uint16_t ids[STARTER_COUNT]={1,4,25,92,63,74,66,16};return ids;}
bool tapEgg(World &w){
 if(w.stage!=LifeStage::Egg || w.egg_taps>=3)return false;
 if(++w.egg_taps==3)w.stage=LifeStage::ChooseStarter;
 return true;
}
void advance(World &w,uint32_t ms){
 if(w.stage==LifeStage::Egg){
  const uint64_t total=uint64_t(w.egg_elapsed_ms)+ms;
  w.egg_elapsed_ms=uint32_t(total>=180000?180000:total);
  if(w.egg_elapsed_ms>=180000)w.stage=LifeStage::ChooseStarter;
 }else if(w.stage==LifeStage::Companion)advance(current(w),ms);
}
bool chooseStarter(World &w,uint16_t id){
 if(w.stage!=LifeStage::ChooseStarter)return false;
 bool allowed=false;for(size_t i=0;i<STARTER_COUNT;++i)if(starterIds()[i]==id)allowed=true;
 const Species *sp=species(id);const int index=sp?familyIndex(sp->family):-1;
 if(!allowed || index<0)return false;
 if(w.families[w.active].species==0)w.families[w.active].species=FAMILY_IDS[w.active];
 State &chosen=w.families[index];chosen.species=id;chosen.accepted=0;chosen.deferred_level=0;
 w.active=static_cast<uint8_t>(index);w.stage=LifeStage::Companion;w.egg_taps=0;w.egg_elapsed_ms=0;
 return true;
}
World freshWorld(){
 World w={}; w.active=1;w.stage=LifeStage::Egg;
 for(size_t i=0;i<FAMILY_COUNT;++i){
  State &s=w.families[i]; s.species=FAMILY_IDS[i];
  s.needs[0]=64; s.needs[1]=82; s.needs[2]=46; s.needs[3]=72;
 }
 w.families[w.active].species=0;
 return w;
}
State &current(World &w){return w.families[w.active];}
const State &current(const World &w){return w.families[w.active];}
bool selectFamily(World &w,uint16_t base){
 if(w.stage!=LifeStage::Companion)return false;
 const int i=familyIndex(base); if(i<0)return false;
 w.active=static_cast<uint8_t>(i); return true;
}
uint8_t level(const State &s){return static_cast<uint8_t>(s.xp>=MAX_XP?100:1+s.xp/30);}
uint8_t propMask(const State &s){
 uint8_t mask=0;
 const uint32_t times[]={120,300,600};
 for(unsigned i=0;i<3;++i)if(s.elapsed_s>=times[i])mask|=uint8_t(1u<<i);
 for(unsigned i=0;i<5;++i)if(level(s)>=i+2)mask|=uint8_t(1u<<(i+3));
 return mask;
}
void advance(State &s,uint32_t ms){
 if(s.sleeping)return;
 s.care_wait_ms=ms>=s.care_wait_ms?0:s.care_wait_ms-ms;
 const uint64_t total=uint64_t(s.elapsed_s)*1000+s.sub_ms+ms;
 const uint64_t cap=UINT64_C(31536000000);
 const uint64_t bounded=total>cap?cap:total;
 s.elapsed_s=uint32_t(bounded/1000); s.sub_ms=uint16_t(bounded%1000);
}
bool care(State &s,Care action){
 if(s.accepted || static_cast<uint8_t>(action)>static_cast<uint8_t>(Care::Clean))return false;
 if(s.sleeping){if(action!=Care::Sleep)return false; s.sleeping=false; return true;}
 unsigned index=0, amount=0;
 switch(action){
 case Care::Pet:index=1;amount=8;break;
 case Care::Feed:index=0;amount=20;break;
 case Care::Play:index=1;amount=15;break;
 case Care::Sleep:index=2;amount=25;break;
 case Care::Clean:index=3;amount=25;break;
 }
 const bool improved=s.needs[index]<100;
 const bool spent=action==Care::Play && s.needs[2]>0;
 if(action==Care::Play)s.needs[2]=s.needs[2]<10?0:uint8_t(s.needs[2]-10);
 if(action==Care::Sleep)s.sleeping=true;
 if(!improved)return spent || action==Care::Sleep;
 const unsigned value=s.needs[index]+amount;
 s.needs[index]=static_cast<uint8_t>(value>100?100:value);
 if(!s.care_wait_ms && s.xp<MAX_XP){s.xp=uint16_t(s.xp+10);s.care_wait_ms=30000;}
 return true;
}
uint16_t pending(const State &s){
 const Species *sp=species(s.species);
 if(!sp || !sp->next)return 0;
 if(sp->evolution==EvolutionKind::Level && level(s)<sp->evolution_level)return 0;
 if(sp->evolution!=EvolutionKind::Level && sp->evolution!=EvolutionKind::Item && sp->evolution!=EvolutionKind::Trade)return 0;
 const Species *next=species(sp->next);
 return next && next->family==sp->family?sp->next:0;
}
bool offer(const State &s){return !s.sleeping && !s.accepted && pending(s) && s.deferred_level<level(s);}
bool accept(State &s){
 if(s.sleeping || s.accepted)return false;
 const uint16_t target=pending(s); if(!target)return false;
 s.accepted=target; return true;
}
void defer(State &s){if(!s.sleeping && !s.accepted)s.deferred_level=level(s);}
bool finish(State &s){
 if(s.sleeping || !s.accepted || s.accepted!=pending(s))return false;
 s.species=s.accepted;s.accepted=0;s.deferred_level=0;return true;
}
bool validate(const World &w){
 if(w.active>=FAMILY_COUNT || static_cast<uint8_t>(w.stage)>static_cast<uint8_t>(LifeStage::Companion) ||
    w.egg_elapsed_ms>180000 || w.egg_taps>3)return false;
 if(w.stage==LifeStage::Egg && (w.egg_taps>=3 || w.egg_elapsed_ms>=180000))return false;
 if(w.stage==LifeStage::ChooseStarter && w.egg_taps<3 && w.egg_elapsed_ms<180000)return false;
 if(w.stage==LifeStage::Companion && (w.egg_taps || w.egg_elapsed_ms))return false;
 for(size_t i=0;i<FAMILY_COUNT;++i){
  const State &s=w.families[i];
  if(s.elapsed_s>31536000 || s.sub_ms>=1000 || (s.elapsed_s==31536000 && s.sub_ms) ||
     s.xp>MAX_XP || s.xp%10 || s.care_wait_ms>30000 || s.deferred_level>level(s))return false;
  for(unsigned n=0;n<4;++n)if(s.needs[n]>100)return false;
  if(w.stage!=LifeStage::Companion && i==w.active && s.species==0)continue;
  const Species *sp=species(s.species);
  if(!sp || sp->family!=FAMILY_IDS[i])return false;
  // Walk the explicit adjacent chain; item/trade history is represented by the
  // saved species, but every ancestral level requirement still has to hold.
  uint16_t id=FAMILY_IDS[i];
  unsigned steps=0;
  while(id!=s.species){
   if(++steps>32)return false;
   State ancestor=s;ancestor.species=id;
   id=pending(ancestor);if(!id)return false;
  }
  if(s.accepted && (s.sleeping || s.accepted!=pending(s)))return false;
 }
 return true;
}
namespace {
constexpr size_t LEGACY_WIRE_SIZE=8+22*8+4;
constexpr size_t WIRE_SIZE=8+5+22*FAMILY_COUNT+4;
static_assert(WIRE_SIZE<SAVE_CAPACITY,"pet save must fit settings blob");
uint32_t checksum(const uint8_t *p,size_t n){
 uint32_t h=2166136261u;
 for(size_t i=0;i<n;++i)h=(h^p[i])*16777619u;
 return h;
}
void put(uint8_t *&p,uint32_t value,unsigned width){
 for(unsigned i=0;i<width;++i){*p++=uint8_t(value);value>>=8;}
}
}
size_t encode(const World &w,uint8_t *out,size_t capacity){
 if(!out || capacity<WIRE_SIZE || !validate(w))return 0;
 uint8_t *p=out;
 *p++='P';*p++='P';*p++='E';*p++='T';
 *p++=2;*p++=uint8_t(FAMILY_COUNT);*p++=w.active;*p++=static_cast<uint8_t>(w.stage);
 *p++=w.egg_taps;put(p,w.egg_elapsed_ms,4);
 for(size_t i=0;i<FAMILY_COUNT;++i){
  const State &s=w.families[i];
  put(p,s.elapsed_s,4);put(p,s.sub_ms,2);put(p,s.xp,2);
  put(p,s.species,2);put(p,s.accepted,2);*p++=s.deferred_level;
  for(unsigned n=0;n<4;++n)*p++=s.needs[n];
  *p++=s.sleeping?1:0;put(p,s.care_wait_ms,4);
 }
 put(p,checksum(out,WIRE_SIZE-4),4);
 return WIRE_SIZE;
}
bool decode(const uint8_t *data,size_t size,World &out){
 if(!data || (size!=WIRE_SIZE && size!=LEGACY_WIRE_SIZE))return false;
 if(data[0]!='P' || data[1]!='P' || data[2]!='E' || data[3]!='T')return false;
 const bool legacy=size==LEGACY_WIRE_SIZE;
 const size_t family_count=legacy?8:FAMILY_COUNT;
 if(data[4]!=(legacy?1:2) || data[5]!=family_count || data[6]>=family_count ||
    (legacy && data[7]) || (!legacy && data[7]>static_cast<uint8_t>(LifeStage::Companion)))return false;
 const uint8_t *tail=data+size-4;
 uint32_t stored=0;
 for(unsigned i=0;i<4;++i)stored|=uint32_t(tail[i])<<(8*i);
 if(stored!=checksum(data,size-4))return false;
 World candidate=freshWorld();candidate.active=data[6];
 if(legacy){candidate.stage=LifeStage::Companion;candidate.egg_taps=0;candidate.egg_elapsed_ms=0;}
 else {
  candidate.stage=static_cast<LifeStage>(data[7]);candidate.egg_taps=data[8];
  candidate.egg_elapsed_ms=uint32_t(data[9])|(uint32_t(data[10])<<8)|(uint32_t(data[11])<<16)|(uint32_t(data[12])<<24);
 }
 const uint8_t *p=data+(legacy?8:13);
 // All reads have fixed widths within the already verified exact wire size.
 const auto get=[&p](unsigned width)->uint32_t{
  uint32_t value=0;
  for(unsigned i=0;i<width;++i)value|=uint32_t(*p++)<<(8*i);
  return value;
 };
 for(size_t i=0;i<family_count;++i){
  State &s=candidate.families[i];
  s.elapsed_s=get(4);s.sub_ms=uint16_t(get(2));s.xp=uint16_t(get(2));
  s.species=uint16_t(get(2));s.accepted=uint16_t(get(2));s.deferred_level=uint8_t(get(1));
  for(unsigned n=0;n<4;++n)s.needs[n]=uint8_t(get(1));
  const uint32_t sleep=get(1);if(sleep>1)return false;
  s.sleeping=sleep==1;s.care_wait_ms=get(4);
 }
 if(!validate(candidate))return false;
 out=candidate;return true;
}
}
