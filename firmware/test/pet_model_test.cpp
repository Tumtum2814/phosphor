#include "PetModel.h"
#include <PetCatalog.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
using namespace pet;
static void fresh_test(){
 World w=freshWorld(); assert(w.active==1); assert(current(w).species==4);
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
 State s=current(freshWorld()); assert(propMask(s)==0);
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
 State wrapped=current(freshWorld()); uint32_t start=UINT32_MAX-10, now=20;
 advance(wrapped,now-start); assert(wrapped.sub_ms==31);
}
static void full_joy_play_test(){
 State s=current(freshWorld());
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
 State s=current(freshWorld()); assert(care(s,Care::Feed)); assert(s.needs[0]==84 && s.xp==10 && s.care_wait_ms==30000);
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
  World w=freshWorld(); selectFamily(w,FAMILY_IDS[i]); State &s=current(w);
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
 assert(seen==23 && transitions==15);
 State s=current(freshWorld());s.xp=MAX_XP;
 assert(accept(s));assert(finish(s));assert(s.species==5);assert(accept(s));assert(finish(s));assert(s.species==6);
 s=current(freshWorld());s.accepted=6;State before=s;assert(!finish(s));assert(!memcmp(&s,&before,sizeof(s)));
 World w=freshWorld();selectFamily(w,25);assert(level(current(w))==1 && pending(current(w))==26);assert(accept(current(w)));assert(finish(current(w)));assert(current(w).species==26);
 selectFamily(w,92);current(w).xp=720;assert(accept(current(w)));assert(finish(current(w)));assert(pending(current(w))==94);assert(accept(current(w)));assert(finish(current(w)));assert(current(w).species==94);
}
static void validation_test(){
 World w=freshWorld();assert(validate(w));
 for(size_t i=0;i<FAMILY_COUNT;++i){
  State &s=w.families[i]; const uint16_t base=s.species;
  s.xp=MAX_XP; assert(validate(w));
  while(pending(s)){assert(accept(s));assert(validate(w));assert(finish(s));assert(validate(w));}
  s=current(freshWorld());s.species=base;s.xp=0;
 }
 w=freshWorld();
 #define INVALID(field,value) do{World bad=w;bad.field=value;assert(!validate(bad));}while(0)
 INVALID(active,8);INVALID(families[0].species,999);INVALID(families[0].species,4);
 INVALID(families[0].species,2);INVALID(families[0].accepted,2);INVALID(families[0].accepted,3);
 INVALID(families[0].xp,1);INVALID(families[0].xp,2980);INVALID(families[0].sub_ms,1000);
 INVALID(families[0].elapsed_s,31536001);INVALID(families[0].care_wait_ms,30001);INVALID(families[0].deferred_level,2);
 for(unsigned n=0;n<4;++n){World bad=w;bad.families[0].needs[n]=101;assert(!validate(bad));}
 w.families[0].elapsed_s=31536000;INVALID(families[0].sub_ms,1);
 w=freshWorld();w.families[0].xp=450;w.families[0].accepted=2;assert(validate(w));INVALID(families[0].sleeping,true);
 w=freshWorld();w.families[6].species=26;assert(validate(w));
 w.families[7].species=94;assert(!validate(w));w.families[7].xp=720;assert(validate(w));
 #undef INVALID
}
static uint32_t checksum(const uint8_t *p,size_t n){uint32_t h=2166136261u;for(size_t i=0;i<n;++i)h=(h^p[i])*16777619u;return h;}
static void encoding_test(){
 World w=freshWorld(); uint8_t bytes[SAVE_CAPACITY];memset(bytes,0xcc,sizeof(bytes));
 const size_t n=encode(w,bytes,sizeof(bytes)); assert(n==188 && n<SAVE_CAPACITY);
 assert(!memcmp(bytes,"PPET",4) && bytes[4]==1 && bytes[5]==8 && bytes[6]==1 && bytes[7]==0);
 assert(bytes[8+8]==1 && bytes[8+13]==64 && bytes[8+14]==82 && bytes[8+15]==46 && bytes[8+16]==72);
 const uint32_t h=checksum(bytes,n-4); for(unsigned i=0;i<4;++i)assert(bytes[n-4+i]==uint8_t(h>>(8*i)));
 for(size_t cap=0;cap<n;++cap){uint8_t small[SAVE_CAPACITY];memset(small,0xab,sizeof(small));assert(!encode(w,small,cap));for(auto b:small)assert(b==0xab);}
 assert(!encode(w,nullptr,sizeof(bytes)));w.active=8;memset(bytes,0xab,sizeof(bytes));assert(!encode(w,bytes,sizeof(bytes)));for(auto b:bytes)assert(b==0xab);
}
static void reseal(uint8_t *b,size_t n){const uint32_t h=checksum(b,n-4);for(unsigned i=0;i<4;++i)b[n-4+i]=uint8_t(h>>(8*i));}
static void rejected(const uint8_t *b,size_t n){World out=freshWorld();current(out).xp=90;const World before=out;assert(!decode(b,n,out));assert(!memcmp(&out,&before,sizeof(out)));}
static void roundtrip(const World &w){
 uint8_t a[SAVE_CAPACITY],b[SAVE_CAPACITY];const size_t n=encode(w,a,sizeof(a));assert(n);
 World out=freshWorld();assert(decode(a,n,out));assert(validate(out));assert(encode(out,b,sizeof(b))==n);assert(!memcmp(a,b,n));
}
static void natural_progression_test(){
 World w=freshWorld(); State &s=current(w);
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
 World w=freshWorld();roundtrip(w);
 for(size_t i=0;i<FAMILY_COUNT;++i){
  selectFamily(w,FAMILY_IDS[i]);State &s=current(w);s.xp=MAX_XP;
  s.sub_ms=999;s.elapsed_s=123456;s.care_wait_ms=29999;s.deferred_level=99;
  for(unsigned n=0;n<4;++n)s.needs[n]=uint8_t(n*33);
  roundtrip(w);
  while(pending(s)){assert(accept(s));roundtrip(w);assert(finish(s));roundtrip(w);}
  s.sleeping=true;roundtrip(w);
 }
 uint8_t good[SAVE_CAPACITY];const size_t n=encode(freshWorld(),good,sizeof(good));
 for(size_t cut=0;cut<n;++cut)rejected(good,cut);
 rejected(nullptr,n);rejected(good,n+1);rejected(good,SIZE_MAX);
 for(size_t i=0;i<n;++i)for(unsigned bit=0;bit<8;++bit){uint8_t b[SAVE_CAPACITY];memcpy(b,good,n);b[i]^=uint8_t(1u<<bit);rejected(b,n);}
 // Correct checksums must not launder malformed semantic fields. There is no
 // persisted Care/Effect enum; sleeping is the sole byte-encoded enum state.
 const struct {size_t offset;uint32_t value;unsigned width;} invalid[]={
  {0,0,1},{4,2,1},{5,7,1},{6,8,1},{7,1,1},
  {8,31536001,4},{12,1000,2},{14,1,2},{14,2980,2},
  {16,999,2},{16,4,2},{16,2,2},{18,2,2},{18,3,2},{20,2,1},
  {21,101,1},{22,101,1},{23,101,1},{24,101,1},
  {25,2,1},{25,255,1},{26,30001,4}
 };
 for(const auto &v:invalid){uint8_t b[SAVE_CAPACITY];memcpy(b,good,n);for(unsigned i=0;i<v.width;++i)b[v.offset+i]=uint8_t(v.value>>(8*i));reseal(b,n);rejected(b,n);}
 // Deterministic malformed corpus with valid checksums exercises the complete
 // transactional decoder, not only its checksum early return.
 uint32_t seed=0x12345678;
 for(unsigned k=0;k<1000;++k){uint8_t b[SAVE_CAPACITY];memcpy(b,good,n);for(unsigned j=0;j<5;++j){seed=seed*1664525u+1013904223u;b[8+(seed%176)]^=uint8_t(seed>>24);}reseal(b,n);World out=freshWorld(),before=out;if(decode(b,n,out))assert(validate(out));else assert(!memcmp(&out,&before,sizeof(out)));}
}
int main(){fresh_test(); time_test(); full_joy_play_test(); care_test(); evolution_test(); validation_test(); encoding_test(); natural_progression_test(); decoding_test(); puts("pet model tests passed: 23 species, 15 transitions, 8 families; codec corruption corpus");}
