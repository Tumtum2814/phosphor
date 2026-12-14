#include "PetSprites.h"
#include "PetCatalog.h"
#include "KantoCatalog.h"
#include <assert.h>
#include <stdio.h>
#include <vector>
#include <string.h>
#include <limits.h>
#include <fstream>
#include <iterator>
using namespace pet;
static std::vector<uint8_t> minimal() {
  // Two frames, 2x2, one RGB565 color, durations 10 and 20.
  const uint8_t raw[] = {'T','P','K','2',1,1,0,0x34,0x12,0,2,2,2,10,0,20,0,
                         0,255,255,255,255,255,0,255};
  return std::vector<uint8_t>(raw,raw+sizeof raw);
}
static unsigned le(const uint8_t *p) { return unsigned(p[0]) + unsigned(p[1])*256; }
static void rejected(const std::vector<uint8_t> &b) {
  SpritePack p; SpriteFrame f; std::vector<uint8_t> good=minimal();
  assert(p.open(good.data(),good.size()));
  assert(!p.open(b.data(),b.size()));
  f.pixels=good.data();
  assert(!p.frame(0,0,f) && f.pixels==0 && f.palette==0 && f.scale==0);
}
static uint32_t rng=0x12345678;
static uint32_t random32() { rng^=rng<<13; rng^=rng>>17; rng^=rng<<5; return rng; }
static void corruption() {
  std::vector<uint8_t> good=minimal();
  SpritePack p; SpriteFrame f;
  assert(!p.frame(0,0,f) && f.pixels==0);
  assert(!p.open(0,100));
  for (size_t n=0;n<good.size();++n) rejected(std::vector<uint8_t>(good.begin(),good.begin()+n));
  const unsigned fields[]={0,4,5,6,10,11,12,13,14,15,16,17};
  for (unsigned field: fields) {
    std::vector<uint8_t> b=good;
    if (field==0) b[field]='X';
    else if (field==6 || field==17) b[field]=1;
    else if (field==13 || field==14) { b[13]=b[14]=0; }
    else if (field==15 || field==16) { b[15]=b[16]=0; }
    else b[field]=0;
    rejected(b);
  }
  std::vector<uint8_t> b=good; b[9]=1; rejected(b); // no idle
  b=good; b[5]=0; b[6]=1; rejected(b); // >255 colors
  b=good; b.push_back(0); rejected(b); // trailing
  b=good; b[4]=2; b.insert(b.end(),good.begin()+9,good.end()); rejected(b); // duplicate
  b=good; for(size_t i=17;i<21;++i) b[i]=255; rejected(b); // empty frame
  // A 151px canvas does not fit even at 1x.
  b=good; b[10]=151; b[11]=1; b[12]=1; b.resize(15+151,255); b[15]=0; rejected(b);
  // Unknown action IDs are permitted, provided unique and idle exists.
  b=good; b[4]=2; b.insert(b.end(),good.begin()+9,good.end()); b[25]=254;
  assert(p.open(b.data(),b.size())); assert(p.frame(254,0,f) && f.action==254);
  assert(p.frame(253,UINT32_MAX,f) && f.action==0);
  for(unsigned trial=0;trial<10000;++trial) {
    b.resize(random32()%256);
    for(size_t i=0;i<b.size();++i) b[i]=uint8_t(random32());
    if(trial%2==0 && b.size()>=7) memcpy(b.data(),"TPK2",4);
    if(p.open(b.data(),b.size())) assert(p.frame(uint8_t(trial),random32(),f));
    else assert(!p.frame(0,0,f));
  }
}
static void realPacks() {
  unsigned actions=0, frames=0; size_t bytes=0;
  for (unsigned dex=1;dex<=KANTO_COUNT;++dex) for (char variant: {'p','s'}) {
    const auto *s=kanto(dex);
    assert(s && s->id==dex && kanto(s->family)->family==s->family);
    assert(kantoSpecies(dex)->id==dex && !strcmp(kantoSpecies(dex)->name,s->name));
    for(unsigned next:s->next) if(next) assert(kanto(next) && kanto(next)->family==s->family);
    char name[80]; snprintf(name,sizeof name,"assets/pokemon/%c%03u.bin",variant,dex);
    std::ifstream input(name,std::ios::binary); assert(input.good());
    std::vector<uint8_t> b((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    SpritePack p; SpriteFrame out; assert(p.open(b.data(),b.size()));
    bytes+=b.size(); size_t offset=7+le(b.data()+5)*2;
    for(unsigned a=0;a<b[4];++a) {
      const unsigned id=b[offset],w=b[offset+1],h=b[offset+2],n=b[offset+3];
      offset+=4; const uint8_t *dur=b.data()+offset; offset+=n*2;
      unsigned baseline=0, total=0;
      for(unsigned f=0;f<n;++f) {
        total+=le(dur+f*2);
        for(unsigned i=0;i<w*h;++i) if(b[offset+f*w*h+i]!=255 && i/w+1>baseline) baseline=i/w+1;
      }
      unsigned t=0;
      for(unsigned f=0;f<n;++f) {
        const uint8_t *pixels=b.data()+offset+f*w*h;
        assert(p.frame(uint8_t(id),t,out));
        assert(out.pixels==pixels && out.width==w && out.height==h && out.action==id);
        assert(out.duration_ms==le(dur+f*2) && unsigned(out.baseline)==baseline);
        assert(out.palette==b.data()+7 && out.palette_count==le(b.data()+5));
        assert(out.scale>=1 && out.scale<=3 && w*out.scale<=150 && baseline*out.scale<=108);
        for(unsigned i=0;i<w*h;++i) if(pixels[i]!=255) {
          assert(pixels[i]<out.palette_count);
          assert(int(i/w+1)<=out.baseline); // occupied pixels never cross foot anchor
          assert((out.baseline-int(i/w))*out.scale<=108);
        }
        assert(p.frame(uint8_t(id),t+out.duration_ms-1,out) && out.pixels==pixels);
        t+=le(dur+f*2); ++frames;
      }
      assert(p.frame(uint8_t(id),total,out) && out.pixels==b.data()+offset);
      assert(p.frame(uint8_t(id),UINT32_MAX,out));
      // Truncations at each real action boundary must fail.
      rejected(std::vector<uint8_t>(b.begin(),b.begin()+offset));
      offset+=w*h*n; ++actions;
    }
    assert(offset==b.size());
    assert(p.frame(255,0,out) && out.action==0);
    assert(p.frame(1,0,out) && out.action==1);
    rejected(std::vector<uint8_t>(b.begin(),b.end()-1));
    for(unsigned trial=0;trial<64;++trial) {
      std::vector<uint8_t> mutated=b;
      const size_t index=random32()%mutated.size(); mutated[index]^=uint8_t(1+(random32()%255));
      SpritePack fuzz; if(fuzz.open(mutated.data(),mutated.size())) {
        assert(fuzz.frame(uint8_t(random32()),random32(),out));
      } else assert(!fuzz.frame(0,0,out));
    }
  }
  assert(!species(0) && !species(65535) && familyIndex(2)==-1);
  assert(!kanto(0) && !kanto(KANTO_COUNT+1) && !kantoSpecies(65535));
  assert(kanto(133)->next[0]==134 && kanto(133)->next[1]==135 && kanto(133)->next[2]==136);
  for (auto kind : kanto(133)->evolution) assert(kind==EvolutionKind::Item);
  assert(kanto(147)->rarity==1 && kanto(150)->rarity==2 && kanto(149)->rarity==255);
  assert(species(25)->evolution==EvolutionKind::Item && !strcmp(species(25)->item,"Thunder Stone"));
  assert(species(93)->evolution==EvolutionKind::Trade);
  assert(species(1)->primary==PokemonType::Grass && species(1)->secondary==PokemonType::Poison);
  assert(species(6)->primary==PokemonType::Fire && species(6)->secondary==PokemonType::Flying);
  assert(species(74)->primary==PokemonType::Rock && species(74)->secondary==PokemonType::Ground);
  assert(actions==2380 && frames==6100 && bytes==4707484);
  printf("pet sprites: %u packs, %u actions, %u frames, %zu bytes; corruption/truncation/fuzz passed\n",2*KANTO_COUNT,actions,frames,bytes);
}
int main() {
  std::vector<uint8_t> b=minimal(); SpritePack p; SpriteFrame f;
  assert(p.open(b.data(),b.size()));
  assert(p.frame(0,0,f)); assert(f.pixels==b.data()+17);
  assert(f.width==2 && f.height==2 && f.duration_ms==10);
  assert(f.palette_count==1 && f.palette[0]==0x34 && f.palette[1]==0x12);
  assert(f.baseline==2 && f.scale==3);
  assert(p.frame(0,10,f) && f.pixels==b.data()+21 && f.duration_ms==20);
  assert(p.frame(0,30,f) && f.pixels==b.data()+17);
  assert(p.frame(200,10,f) && f.action==0 && f.pixels==b.data()+21);
  puts("pet sprites: basic frame timing and idle fallback passed");
  corruption(); realPacks();
}
