#include "PetModel.h"
#include <PetCatalog.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
using namespace pet;
static World readyWorld(uint16_t id=4){
 World w=freshWorld();assert(w.stage==LifeStage::Egg);
 assert(tapEgg(w));assert(tapEgg(w));assert(tapEgg(w));assert(w.stage==LifeStage::ChooseStarter);
 assert(chooseStarter(w,id));assert(w.stage==LifeStage::Companion);return w;
}
static void egg_lifecycle_test(){
 const uint16_t expected[]={1,4,25,92,63,74,66,16};
 const uint16_t *ids=starterIds();
 for(size_t i=0;i<STARTER_COUNT;++i)assert(ids[i]==expected[i]);
 World w=freshWorld(); assert(w.stage==LifeStage::Egg && w.egg_taps==0);
 assert(validate(w)); advance(w,179999); assert(w.stage==LifeStage::Egg);
 assert(tapEgg(w)); assert(w.egg_taps==1 && w.stage==LifeStage::Egg);
 assert(tapEgg(w)); assert(w.egg_taps==2 && w.stage==LifeStage::Egg);
 World before=w; assert(!chooseStarter(w,63)); assert(!memcmp(&w,&before,sizeof(w)));
 assert(tapEgg(w)); assert(w.stage==LifeStage::ChooseStarter && w.egg_taps==3);
 assert(!tapEgg(w)); assert(!chooseStarter(w,999));
 assert(chooseStarter(w,63)); assert(w.stage==LifeStage::Companion);
 assert(w.active==8 && current(w).species==63 && validate(w));
 assert(selectFamily(w,74)); assert(current(w).species==74);
 World timed=freshWorld(); advance(timed,179999); assert(timed.stage==LifeStage::Egg);
 advance(timed,1); assert(timed.stage==LifeStage::ChooseStarter && timed.egg_elapsed_ms==180000);
 assert(chooseStarter(timed,66)); assert(current(timed).species==66 && timed.active==9 && validate(timed));
}
static void fresh_test(){
 World w=readyWorld(); assert(w.active==1); assert(current(w).species==4);
 const World &cw=w; assert(&current(cw)==&w.families[1]);
 for(size_t i=0;i<FAMILY_COUNT;++i){
  assert(selectFamily(w,FAMILY_IDS[i])); State &s=current(w);
  assert(s.species==FAMILY_IDS[i]); assert(level(s)==1);
  assert(s.needs[0]==64 && s.needs[1]==82 && s.needs[2]==46 && s.needs[3]==72);
  s.xp=uint16_t(i*30);
 }
 World before=w; assert(!selectFamily(w,999)); assert(!memcmp(&w,&before,sizeof(w)));
 for(size_t i=0;i<FAMILY_COUNT;++i){assert(selectFamily(w,FAMILY_IDS[i]));assert(level(current(w))==i+1);}
 State s={}; s.xp=MAX_XP; assert(level(s)==100);
}
static void time_test(){
 State s=current(readyWorld()); assert(propMask(s)==0);
 advance(s,119999); assert(s.elapsed_s==119 && s.sub_ms==999 && propMask(s)==0);
 advance(s,1); assert(s.elapsed_s==120 && s.sub_ms==0 && propMask(s)==1);
 advance(s,180000); assert(propMask(s)==3); advance(s,300000); assert(propMask(s)==7);
 for(unsigned l=2;l<=6;++l){s.xp=uint16_t((l-1)*30);assert(propMask(s)==uint8_t((1u<<(l+2))-1));}
 uint8_t needs[4]; memcpy(needs,s.needs,4); s.care_wait_ms=30000;
 advance(s,29999); assert(s.care_wait_ms==1); advance(s,1); assert(!s.care_wait_ms);
 assert(!memcmp(needs,s.needs,4));
 for(int i=0;i<10;++i)advance(s,UINT32_MAX);
 assert(s.elapsed_s==31536000 && s.sub_ms==0);
 advance(s,UINT32_MAX); assert(s.elapsed_s==31536000 && s.sub_ms==0);
 s.sleeping=true; State before=s; advance(s,UINT32_MAX); assert(!memcmp(&s,&before,sizeof(s)));
 State wrapped=current(readyWorld()); uint32_t start=UINT32_MAX-10, now=20;
 advance(wrapped,now-start); assert(wrapped.sub_ms==31);
}
static void full_joy_play_test(){
 State s=current(readyWorld());
 for(auto &n:s.needs)n=100;
 assert(care(s,Care::Play));
 assert(s.needs[1]==100 && s.needs[2]==90 && s.xp==0 && !s.care_wait_ms);
 for(unsigned energy=90;energy>0;energy-=10){
  assert(care(s,Care::Play));
  assert(s.needs[1]==100 && s.needs[2]==energy-10 && s.xp==0 && !s.care_wait_ms);
 }
 State before=s; assert(!care(s,Care::Play)); assert(!memcmp(&s,&before,sizeof(s)));
 assert(care(s,Care::Sleep));
 assert(s.sleeping && s.needs[2]==25 && s.xp==10 && s.care_wait_ms==30000);
 before=s; advance(s,30000); assert(!memcmp(&s,&before,sizeof(s)));
 assert(care(s,Care::Sleep));
 assert(!s.sleeping && s.xp==10 && s.care_wait_ms==30000);
 assert(care(s,Care::Sleep)); assert(s.needs[2]==50 && s.xp==10);
 assert(care(s,Care::Sleep));
 advance(s,29999); assert(care(s,Care::Play));
 assert(s.needs[2]==40 && s.xp==10 && s.care_wait_ms==1);
 advance(s,1); assert(care(s,Care::Sleep));
 assert(s.needs[2]==65 && s.xp==20 && s.care_wait_ms==30000);
 assert(care(s,Care::Sleep)); assert(s.xp==20);
 // Spending the last partial energy is still a change, never a reward.
 while(s.needs[2]){assert(care(s,Care::Play));assert(s.xp==20);}
 assert(!care(s,Care::Play));
}
static void care_test(){
 State s=current(readyWorld()); assert(care(s,Care::Feed)); assert(s.needs[0]==84 && s.xp==10 && s.care_wait_ms==30000);
 assert(care(s,Care::Clean)); assert(s.needs[3]==97 && s.xp==10);
 advance(s,29999); assert(care(s,Care::Pet)); assert(s.xp==10);
 advance(s,1); s.needs[1]=50; assert(care(s,Care::Play)); assert(s.xp==20 && s.needs[1]==65 && s.needs[2]==36);
 advance(s,30000); assert(care(s,Care::Sleep)); assert(s.sleeping && s.needs[2]==61 && s.xp==30);
 State before=s; for(Care a:{Care::Pet,Care::Feed,Care::Play,Care::Clean,static_cast<Care>(255)}){
  assert(!care(s,a)); assert(!memcmp(&s,&before,sizeof(s)));
 }
 advance(s,30000); assert(!memcmp(&s,&before,sizeof(s)));
 assert(care(s,Care::Sleep)); assert(!s.sleeping && s.xp==30 && s.care_wait_ms==30000);
 advance(s,30000); for(auto &n:s.needs)n=100;
 before=s; assert(!care(s,Care::Feed)); assert(!care(s,Care::Clean)); assert(!care(s,Care::Pet)); assert(!memcmp(&s,&before,sizeof(s)));
 assert(care(s,Care::Play)); assert(s.needs[2]==90 && s.xp==30 && !s.care_wait_ms);
 assert(care(s,Care::Sleep)); assert(s.needs[2]==100 && s.xp==40 && s.care_wait_ms==30000); assert(care(s,Care::Sleep));
 advance(s,30000);
 s.xp=MAX_XP; s.needs[0]=0; assert(care(s,Care::Feed)); assert(s.xp==MAX_XP && !s.care_wait_ms);
 s.accepted=5; before=s; assert(!care(s,Care::Feed)); assert(!care(s,Care::Sleep)); assert(!memcmp(&s,&before,sizeof(s)));
}
static void evolution_test(){
 unsigned seen=0,transitions=0;
 for(size_t i=0;i<FAMILY_COUNT;++i){
  World w=readyWorld(); selectFamily(w,FAMILY_IDS[i]); State &s=current(w);
  for(unsigned step=0;step<4;++step){
   const Species *sp=species(s.species); assert(sp && sp->family==FAMILY_IDS[i]); ++seen;
   State before=s; assert(!finish(s)); assert(!memcmp(&s,&before,sizeof(s)));
   if(sp->evolution==EvolutionKind::None){assert(!pending(s)&&!offer(s)&&!accept(s));break;}
   if(sp->evolution==EvolutionKind::Level){
    s.xp=uint16_t((sp->evolution_level-1)*30-10); assert(!pending(s)&&!offer(s));
    before=s; assert(!accept(s)); assert(!memcmp(&s,&before,sizeof(s))); s.xp+=10;
   }
   assert(pending(s)==sp->next && offer(s));
   s.sleeping=true; before=s; assert(!accept(s)); defer(s); assert(!finish(s)); assert(!memcmp(&s,&before,sizeof(s))); s.sleeping=false;
   defer(s); assert(!offer(s)); assert(pending(s)==sp->next);
   s.xp+=30; assert(offer(s)); defer(s); assert(!offer(s));
   assert(accept(s)); assert(s.species==sp->id && s.accepted==sp->next);
   before=s; assert(!accept(s)); defer(s); assert(!memcmp(&s,&before,sizeof(s)));
   assert(finish(s)); assert(s.species==sp->next && !s.accepted && !s.deferred_level); ++transitions;
  }
 }
 assert(seen==32 && transitions==21);
 State s=current(readyWorld());s.xp=MAX_XP;
 assert(accept(s));assert(finish(s));assert(s.species==5);assert(accept(s));assert(finish(s));assert(s.species==6);
 s=current(readyWorld());s.accepted=6;State before=s;assert(!finish(s));assert(!memcmp(&s,&before,sizeof(s)));
 World w=readyWorld();selectFamily(w,25);assert(level(current(w))==1 && pending(current(w))==26);assert(accept(current(w)));assert(finish(current(w)));assert(current(w).species==26);
 selectFamily(w,92);current(w).xp=720;assert(accept(current(w)));assert(finish(current(w)));assert(pending(current(w))==94);assert(accept(current(w)));assert(finish(current(w)));assert(current(w).species==94);
}
static void validation_test(){
 World w=readyWorld();assert(validate(w));
 for(size_t i=0;i<FAMILY_COUNT;++i){
  State &s=w.families[i]; const uint16_t base=s.species;
  s.xp=MAX_XP; assert(validate(w));
  while(pending(s)){assert(accept(s));assert(validate(w));assert(finish(s));assert(validate(w));}
  s=current(readyWorld());s.species=base;s.xp=0;
 }
 w=readyWorld();
 #define INVALID(field,value) do{World bad=w;bad.field=value;assert(!validate(bad));}while(0)
 INVALID(active,11);INVALID(families[0].species,999);INVALID(families[0].species,4);
 INVALID(families[0].species,2);INVALID(families[0].accepted,2);INVALID(families[0].accepted,3);
 INVALID(families[0].xp,1);INVALID(families[0].xp,2980);INVALID(families[0].sub_ms,1000);
 INVALID(families[0].elapsed_s,31536001);INVALID(families[0].care_wait_ms,30001);INVALID(families[0].deferred_level,2);
 for(unsigned n=0;n<4;++n){World bad=w;bad.families[0].needs[n]=101;assert(!validate(bad));}
 w.families[0].elapsed_s=31536000;INVALID(families[0].sub_ms,1);
 w=readyWorld();w.families[0].xp=450;w.families[0].accepted=2;assert(validate(w));INVALID(families[0].sleeping,true);
 w=readyWorld();w.families[6].species=26;assert(validate(w));
 w.families[7].species=94;assert(!validate(w));w.families[7].xp=720;assert(validate(w));
 #undef INVALID
}
static uint32_t checksum(const uint8_t *p,size_t n){uint32_t h=2166136261u;for(size_t i=0;i<n;++i)h=(h^p[i])*16777619u;return h;}
static void legacy_migration_test(){
 const uint16_t bases[]={1,4,7,10,13,16,25,92};
 uint8_t b[188]={};memcpy(b,"PPET",4);b[4]=1;b[5]=8;b[6]=1;
 for(size_t i=0;i<8;++i){
  uint8_t *p=b+8+22*i;uint16_t id=bases[i],xp=0;
  if(i==1){id=5;xp=450;}
  p[6]=uint8_t(xp);p[7]=uint8_t(xp>>8);p[8]=uint8_t(id);p[9]=uint8_t(id>>8);
  p[13]=64;p[14]=82;p[15]=46;p[16]=72;
 }
 const uint32_t h=checksum(b,sizeof(b)-4);for(unsigned i=0;i<4;++i)b[sizeof(b)-4+i]=uint8_t(h>>(8*i));
 World migrated=freshWorld();assert(decode(b,sizeof(b),migrated));
 assert(migrated.stage==LifeStage::Companion && migrated.active==1);
 assert(current(migrated).species==5 && current(migrated).xp==450);
 assert(migrated.families[8].species==63 && migrated.families[9].species==66 && migrated.families[10].species==74);
 assert(validate(migrated));
}
static void roundtrip(const World &w);
static void encoding_test(){
 World w=readyWorld(); uint8_t bytes[SAVE_CAPACITY];memset(bytes,0xcc,sizeof(bytes));
 const size_t n=encode(w,bytes,sizeof(bytes)); assert(n==259 && n<SAVE_CAPACITY);
 assert(!memcmp(bytes,"PPET",4) && bytes[4]==2 && bytes[5]==11 && bytes[6]==1 && bytes[7]==2);
 assert(bytes[8]==0 && bytes[9]==0 && bytes[10]==0 && bytes[11]==0 && bytes[12]==0);
 assert(bytes[13+8]==1 && bytes[35+8]==4 && bytes[35+13]==64 && bytes[35+14]==82 && bytes[35+15]==46 && bytes[35+16]==72);
 const uint32_t h=checksum(bytes,n-4); for(unsigned i=0;i<4;++i)assert(bytes[n-4+i]==uint8_t(h>>(8*i)));
 for(size_t cap=0;cap<n;++cap){uint8_t small[SAVE_CAPACITY];memset(small,0xab,sizeof(small));assert(!encode(w,small,cap));for(auto b:small)assert(b==0xab);}
 assert(!encode(w,nullptr,sizeof(bytes)));w.active=11;memset(bytes,0xab,sizeof(bytes));assert(!encode(w,bytes,sizeof(bytes)));for(auto b:bytes)assert(b==0xab);
 World egg=freshWorld();advance(egg,12345);assert(tapEgg(egg));roundtrip(egg);
}
static void reseal(uint8_t *b,size_t n){const uint32_t h=checksum(b,n-4);for(unsigned i=0;i<4;++i)b[n-4+i]=uint8_t(h>>(8*i));}
static void rejected(const uint8_t *b,size_t n){World out=readyWorld();current(out).xp=90;const World before=out;assert(!decode(b,n,out));assert(!memcmp(&out,&before,sizeof(out)));}
static void roundtrip(const World &w){
 uint8_t a[SAVE_CAPACITY],b[SAVE_CAPACITY];const size_t n=encode(w,a,sizeof(a));assert(n);
 World out=readyWorld();assert(decode(a,n,out));assert(validate(out));assert(encode(out,b,sizeof(b))==n);assert(!memcmp(a,b,n));
}
static void natural_progression_test(){
 World w=readyWorld(); State &s=current(w);
 unsigned transitions=0,cycles=0;
 // Only real care, awake time, and witnessed adjacent evolution: no seeded XP,
 // need resets, unattended decay, or demo progression helpers.
 while(level(s)<100){
  assert(!s.sleeping && !s.accepted);
  advance(s,30000); assert(!s.care_wait_ms);
  const uint16_t previous_xp=s.xp;
  care(s,Care::Feed); care(s,Care::Clean); care(s,Care::Pet);
  for(unsigned plays=0;s.needs[2]>0;++plays){
   assert(plays<10);
   const uint16_t xp=s.xp; const unsigned energy=s.needs[2];
   assert(care(s,Care::Play));
   assert(s.needs[2]==(energy<10?0:energy-10) && s.xp==xp);
  }
  assert(s.needs[1]==100 && !care(s,Care::Play));
  assert(care(s,Care::Sleep)); assert(s.sleeping && s.needs[2]==25);
  assert(s.xp==previous_xp+10 && s.care_wait_ms==30000);
  const uint16_t sleeping_xp=s.xp;
  assert(care(s,Care::Sleep)); assert(!s.sleeping && s.xp==sleeping_xp);
  if(offer(s)){
   const uint16_t source=s.species,target=pending(s);
   assert((source==4 && target==5 && level(s)==16) ||
          (source==5 && target==6 && level(s)==36));
   assert(accept(s)); assert(s.species==source && s.accepted==target);
   State before=s;
   for(Care a:{Care::Pet,Care::Feed,Care::Play,Care::Sleep,Care::Clean}){
    assert(!care(s,a)); assert(!memcmp(&s,&before,sizeof(s)));
   }
   roundtrip(w); assert(finish(s)); assert(s.species==target); ++transitions;
  }
  assert(validate(w)); roundtrip(w);
  assert(++cycles<=MAX_XP/10);
 }
 assert(level(s)>=36 && s.species==6 && transitions==2);
 assert(s.xp==MAX_XP && cycles==MAX_XP/10);
 // Continue actual play/sleep after saturation and retain a valid save.
 advance(s,30000);
 while(s.needs[2])assert(care(s,Care::Play));
 assert(care(s,Care::Sleep)); assert(s.needs[2]==25 && s.xp==MAX_XP && !s.care_wait_ms);
 assert(care(s,Care::Sleep)); assert(s.xp==MAX_XP); roundtrip(w);
 printf("natural progression passed: %u care cycles, level %u, %u witnessed evolutions, XP %u\n",
        cycles,unsigned(level(s)),transitions,unsigned(s.xp));
}
static void decoding_test(){
 World w=readyWorld();roundtrip(w);
 for(size_t i=0;i<FAMILY_COUNT;++i){
  selectFamily(w,FAMILY_IDS[i]);State &s=current(w);s.xp=MAX_XP;
  s.sub_ms=999;s.elapsed_s=123456;s.care_wait_ms=29999;s.deferred_level=99;
  for(unsigned n=0;n<4;++n)s.needs[n]=uint8_t(n*33);
  roundtrip(w);
  while(pending(s)){assert(accept(s));roundtrip(w);assert(finish(s));roundtrip(w);}
  s.sleeping=true;roundtrip(w);
 }
 uint8_t good[SAVE_CAPACITY];const size_t n=encode(readyWorld(),good,sizeof(good));
 for(size_t cut=0;cut<n;++cut)rejected(good,cut);
 rejected(nullptr,n);rejected(good,n+1);rejected(good,SIZE_MAX);
 for(size_t i=0;i<n;++i)for(unsigned bit=0;bit<8;++bit){uint8_t b[SAVE_CAPACITY];memcpy(b,good,n);b[i]^=uint8_t(1u<<bit);rejected(b,n);}
 // Correct checksums must not launder malformed semantic fields. There is no
 // persisted Care/Effect enum; sleeping is the sole byte-encoded enum state.
 const struct {size_t offset;uint32_t value;unsigned width;} invalid[]={
  {0,0,1},{4,3,1},{5,7,1},{6,11,1},{7,3,1},{8,4,1},{9,180001,4},
  {13,31536001,4},{17,1000,2},{19,1,2},{19,2980,2},
  {21,999,2},{21,4,2},{21,2,2},{23,2,2},{23,3,2},{24,2,1},
  {25,101,1},{26,101,1},{27,101,1},{28,101,1},
  {30,2,1},{30,255,1},{31,30001,4}
 };
 for(const auto &v:invalid){uint8_t b[SAVE_CAPACITY];memcpy(b,good,n);for(unsigned i=0;i<v.width;++i)b[v.offset+i]=uint8_t(v.value>>(8*i));reseal(b,n);rejected(b,n);}
 // Deterministic malformed corpus with valid checksums exercises the complete
 // transactional decoder, not only its checksum early return.
 uint32_t seed=0x12345678;
 for(unsigned k=0;k<1000;++k){uint8_t b[SAVE_CAPACITY];memcpy(b,good,n);for(unsigned j=0;j<5;++j){seed=seed*1664525u+1013904223u;b[13+(seed%(n-17))]^=uint8_t(seed>>24);}reseal(b,n);World out=readyWorld(),before=out;if(decode(b,n,out))assert(validate(out));else assert(!memcmp(&out,&before,sizeof(out)));}
}
int main(){egg_lifecycle_test();fresh_test(); time_test(); full_joy_play_test(); care_test(); evolution_test(); validation_test(); legacy_migration_test(); encoding_test(); natural_progression_test(); decoding_test(); puts("pet model tests passed: lifecycle, legacy migration, 32 species, 11 families; codec corruption corpus");}
