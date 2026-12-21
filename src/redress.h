// Has the game build his look again from its own record of it: hair with its colour, and clothes, in one go.
// Port of Kerosene's metaped.cpp guardedDress() with no pieces given (MIT). Same routines, same first-byte checks, this build only.
#ifdef FURRY_SIM
static bool (*simRedress)()=nullptr;
static bool redress(){return simRedress&&simRedress();}
#else
struct DressDelegate{const void* ctx;uint64_t invoke,copy,destroy;};
#pragma pack(push,4)
struct DressBuilt{uint32_t ped,inv;uint8_t flag,pad[3];uint32_t ref[2];};
#pragma pack(pop)
static_assert(sizeof(DressDelegate)==32&&sizeof(DressBuilt)==0x14);
static bool dressFaulted=false;
static int dressCall(uint64_t base,uint64_t ped,int& step){
    __try{
        step=0; // his pool handle
        const uint64_t pool=wide((void*)(base+0x0ABB6918));if(!pool)return 0;
        const uint64_t first=wide((void*)pool),flags=wide((void*)(pool+0x28));const uint32_t size=word((void*)(pool+8));
        if(!first||!size||!flags||ped<first)return 0;
        const uint32_t index=uint32_t((ped-first)/size)&0x1FFFF;
        const uint32_t handle=(word((void*)(flags+uint64_t(index)*4))&0xFFFE0000u)|index;
        step=1; // a look inventory
        uint32_t inv=0xFFFFFFFFu;uint8_t created=0;
        reinterpret_cast<uint64_t(__fastcall*)(uint32_t*,uint8_t*,uint8_t)>(base+0x01AD8D40)(&inv,&created,2);
        if((inv&0xFFFF)==0xFFFF)return 0;
        step=2; // tied to him
        if(!reinterpret_cast<uint8_t(__fastcall*)(uint64_t,uint32_t)>(base+0x01AD8A60)(ped,inv))return 0;
        step=3; // filled from the game's record of his look
        reinterpret_cast<uint64_t(__fastcall*)(uint32_t,uint64_t,const uint32_t*,uint64_t,uint64_t,uint32_t)>(base+0x02772770)(inv,ped,nullptr,0,0,0);
        step=4; // built, then put on by the game's own completion
        DressBuilt built{handle,inv,0,{0,0},{0u,0u}};const uint32_t failed=inv;
        const DressDelegate onBuilt{&built,base+0x0384FD20,base+0x02FA9450,base+0x00004380},onFailed{&failed,base+0x02799220,base+0x013B41F0,base+0x00004380};
        if(!reinterpret_cast<uint8_t(__fastcall*)(uint32_t,uint8_t,const DressDelegate*,const DressDelegate*)>(base+0x027993D0)(inv,1,&onBuilt,&onFailed))return 0;
        step=5;return 1;
    }__except(EXCEPTION_EXECUTE_HANDLER){return -1;}
}
static bool dressReady(uint64_t base){
    struct Sig{uint32_t at;uint8_t n,b[16];};
    static const Sig sigs[]={
        {0x01AD8D40,10,{0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x89,0xCE}},{0x01AD8A60,8,{0x41,0xB0,0x02,0xE9,0xA8,0x03,0x00,0x00}},
        {0x02772770,16,{0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xEC,0xA8}},
        {0x027993D0,14,{0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xEC,0x98,0x00,0x00,0x00,0x89,0xCE}},
        {0x0384FD20,16,{0x56,0x57,0x48,0x83,0xEC,0x78,0x44,0x8B,0x01,0x49,0x81,0xF8,0xFF,0xFF,0x01,0x00}},
        {0x02FA9450,9,{0x48,0x85,0xC9,0x74,0x0E,0x8B,0x02,0x89,0x01}},{0x02799220,7,{0x8B,0x09,0xE9,0x99,0x92,0xFD,0xFF}},
        {0x013B41F0,10,{0x48,0x85,0xC9,0x74,0x04,0x8B,0x02,0x89,0x01,0xC3}},{0x00004380,1,{0xC3}}};
    __try{for(auto& s:sigs)if(memcmp((const void*)(base+s.at),s.b,s.n))return false;return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static bool redress(){
    if(dressFaulted||!ready()||!sameJason()||!g_resolveEntity)return false;
    const uint64_t base=uint64_t(getGameBase());
    if(!base||!dressReady(base)){writeLog("Redress: the game's routine is not where this build has it");return false;}
    alignas(16) uint64_t ref[2]={owner.a,owner.b};uint64_t ped=0;
    __try{ped=g_resolveEntity(ref);}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    if(!ped)return false;
    int step=0;const int r=dressCall(base,ped,step);
    if(r<0)dressFaulted=true;
    char line[80];snprintf(line,sizeof line,"Redress: %s (step %d)",r>0?"started":r<0?"fault, switched off":"refused",step);writeLog(line);
    return r>0;
}
#endif
