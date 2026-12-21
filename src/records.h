#pragma once
// Build 1794606036. BuildItemKey -> pack lookup 03E47940 -> definition 00065FB0.
// The worn entry +8 can be an asset reference. Never write through it.
static uint32_t word(const void* p){uint32_t n;memcpy(&n,p,4);return n;}
static uint64_t wide(const void* p){uint64_t n;memcpy(&n,p,8);return n;}
using Lookup = uint8_t*(*)(uint32_t,uint32_t);
static uint8_t* definition(unsigned gender,uint32_t id){
    if(!ready() || gender>1 || !id)return nullptr;
    __try {
#ifdef FURRY_SIM
        auto d=fakeDefinition(gender,id);
#else
        auto base=(uintptr_t)getGameBase();
        if(!base)return nullptr;
        auto d=((Lookup)(base+0x65FB0))(gender,id);
#endif
        if(d && word(d)==id)return d;
    } __except(1){}
    return nullptr;
}
static void writeLog(const char*);
struct Colour {
    uint32_t palette;
    uint8_t row[3];
};
static_assert(offsetof(Colour,row)==4);
struct Identity {uint32_t parent,category; Colour stock;};
// Source order Mascot, Chase, Apex. Category order body/head/gloves/feet/tail.
static constexpr Identity identity[3][5]={
 {{0xfb1ebace,kCatCostume,{0x1a5e6fbf,{0,0,0}}},
  {0x86d1eaad,kCatMasks,{0xfcef23e3,{255,255,255}}},
  {0xb9936c3b,kCatGloves,{0,{255,255,255}}},
  {0x7c92e429,kCatShoes,{0x1a5e6fbf,{0,0,0}}},
  {0x5e478c3c,kCatBelt,{0x1a5e6fbf,{0,0,0}}}},
 {{0xfb1ebace,kCatCostume,{0x1a5e6fbf,{57,6,0}}},
  {0xef7eb545,kCatMasks,{0xfcef23e3,{255,255,255}}},
  {0xb9936c3b,kCatGloves,{0x1a5e6fbf,{0,0,6}}},
  {0x7c92e429,kCatShoes,{0x1a5e6fbf,{0,0,0}}},
  {0x5e478c3c,kCatBelt,{0x1a5e6fbf,{57,6,0}}}},
 {{0x291a16d4,kCatCostume,{0x1a5e6fbf,{233,232,232}}},
  {0xe97fe5f6,kCatMasks,{0xfcef23e3,{255,255,255}}},
  {0x9665a5e0,kCatGloves,{0x1a5e6fbf,{233,0,0}}},
  {0x4d020508,kCatShoes,{0x1a5e6fbf,{233,0,0}}},
  {0xd8fa81a4,kCatBelt,{0x385e3f0d,{233,0,0}}}}
};
// Build 1794606036. The asset builder (02790680) packs the resolved tint
// once. 027BDB69 reads this cached value when assembling draw data.
// Only the seven colour bytes may change. The reserved byte stays zero.
static constexpr uint32_t kDisabledPalette=0xfcef23e3, kSuitPalette=0x1a5e6fbf;
static Colour stockFor(int i,int source){
    if(i==1 && source>=3)return {0xa7c8d8e0,{0,0,0}};
    return identity[source][i].stock;
}
static uint64_t packedTint(Colour c){
    if(!c.palette || c.palette==kDisabledPalette)return 0;
    return uint64_t(c.palette)<<32 | uint64_t(c.row[0])<<16 |
           uint64_t(c.row[1])<<8 | c.row[2];
}
struct Material {
    uint32_t item,category,pack;
    uint8_t* slot;
    uint64_t drawable,resource,stock,value;
};
struct Backup {bool active;Material material;uint64_t custom;};
static Backup backups[5];
#ifdef FURRY_SIM
static unsigned simRefuse=0;
#endif
static void traceColour(const Material& m,uint64_t target,const char* action){
    char msg[256];
    snprintf(msg,sizeof msg,"Tint %s item=%08X category=%08X resolvedPack=%08X drawable=%016llX stock=%016llX observed=%016llX target=%016llX",
        action,m.item,m.category,m.pack,m.drawable,m.stock,m.value,target);
    writeLog(msg);
}
// Resolve from a fresh MetaPed entry on this tick. No cached entry pointers
// are used across WAIT. Each 0x68 map slot has an item ID, then its value.
static bool materialFor(const WornComp& w,Material& m){
    if(!ready() || !readable(w.entry,0x20))return false;
    __try {
        auto d=(const uint8_t*)wide((void*)w.entry);
        auto v=(uint8_t*)wide((void*)(w.entry+0x18));
        if(!readable(uintptr_t(d),0x63) || !readable(uintptr_t(v)-8,0x60) ||
           word(d+0x50)!=w.item || word(d+0x54)!=w.cat)return false;
        Colour c{};memcpy(&c,d+0x5c,7);
        m={w.item,w.cat,word(d+0x3c),v,wide(d+0x10),wide(v),packedTint(c),wide(v+0x50)};
        if(!m.resource || !m.drawable || word(v-8)!=w.item || (uintptr_t(v)&7)){
            char msg[128];snprintf(msg,sizeof msg,"Tint invalid material item=%08X slot=%08X resource=%016llX",w.item,word(v-8),m.resource);
            writeLog(msg);return false;
        }
        return true;
    } __except(1){return false;}
}
// The asset may no longer be worn on Take Off. Revalidate the map key,
// resource and expected tint even on restore. Never change page protection.
static bool swapTint(const Material& m,uint64_t from,uint64_t to){
    if(!ready() || ((from|to)&0xff000000ULL))return false;
    __try {
        auto p=m.slot+0x50;
        MEMORY_BASIC_INFORMATION info{};
        if(!VirtualQuery(p,&info,sizeof info) || info.State!=MEM_COMMIT ||
           info.Protect!=PAGE_READWRITE || word(m.slot-8)!=m.item ||
           wide(m.slot)!=m.resource)return false;
        auto old=InterlockedCompareExchange64((volatile LONG64*)p,LONG64(to),LONG64(from));
        return uint64_t(old)==from;
    } __except(1){return false;}
}
static bool undoColour(int i){
    auto& b=backups[i];
    if(!b.active)return true;
    if(!ready())return false;
    auto& m=b.material;
    __try {
        if(!readable(uintptr_t(m.slot)-8,0x60) || word(m.slot-8)!=m.item ||
           wide(m.slot)!=m.resource){
            traceColour(m,b.custom,"slot retired, restore skipped");
            b.active=false;return true;
        }
        m.value=wide(m.slot+0x50);
    } __except(1){return false;}
    if(m.value!=m.stock && !swapTint(m,b.custom,m.stock)){
        traceColour(m,m.stock,"restore blocked");return false;
    }
    traceColour(m,m.stock,"restored");b.active=false;return true;
}
static bool undoAll(){
    bool ok=true;
    for(int i=0;i<5;i++)if(!undoColour(i))ok=false;
    return ok;
}
static bool colourStillApplied(int i,const WornComp& w){
    auto& b=backups[i];
    const auto& prev=b.material;
    Material m{};
    if(!b.active || !materialFor(w,m))return false;
    bool ok=m.item==prev.item && m.category==prev.category && m.pack==prev.pack &&
        m.drawable==prev.drawable && m.slot==prev.slot && m.resource==prev.resource &&
        m.value==b.custom;
    if(!ok)traceColour(m,b.custom,"changed after wear");
    else b.material.value=m.value;
    return ok;
}
static bool tint(int i,int source,const WornComp& w,Colour colour){
    if(!validSource(i,source))return false;
    auto& b=backups[i];
    Material m{};
#ifdef FURRY_SIM
    if(simRefuse>>i&1)return false;
#endif
    if(b.active || !ready() || w.item!=piece(i,source).item ||
       w.cat!=identity[0][i].category ||
       !materialFor(w,m))return false;
    if(!colour.palette)colour.palette=uint32_t(m.stock>>32);
    if(!colour.palette || colour.palette==kDisabledPalette)colour.palette=kSuitPalette;
    uint64_t target=packedTint(colour);
    if(m.value!=m.stock){
        traceColour(m,target,"unexpected stock, skipped");return false;
    }
    b={false,m,target};
    if(!swapTint(m,m.stock,target)){
        traceColour(m,target,"write refused");return false;
    }
    b.active=true;
    traceColour(m,target,"applied");return true;
}
