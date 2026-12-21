#pragma once
// Police remember every outfit. The game keeps one description per record, so when police see him in a second outfit
// the first is overwritten and works as a disguise again. Here every look found in those records is kept until the case
// ends, and when he wears one of them again it goes back into the records. A look they never saw is never written, so
// it still hides him.
// Build 1794606036. Only plain reads to find the copies, no game routine is called.
namespace police {
constexpr int kWords=24;
struct Desc{uint32_t w[kWords];}; // words 0-7 face, 8-10 clothes, 11 weapon, 12 flags, 13-17 21 clothes, 18-20 face
static_assert(sizeof(Desc)==0x60);
static const uint8_t faceWords[]={0,1,2,3,4,5,6,7,18,19,20},clothWords[]={8,9,10,13,14,15,16,17,21};
constexpr uint32_t kFaceFlags=0xffffff00u; // bytes 1-3 of word 12: face hidden by a mask, glasses, a hat
#ifdef FURRY_SIM
static uintptr_t simBase=0;
static uintptr_t image(){return simBase;}
#else
static uintptr_t image(){return (uintptr_t)getGameBase();}
#endif
// Read helpers. A bad address ends the walk instead of the game.
template<class T> static bool get(uintptr_t at,T& out){
    if(at<0x10000||at>0x7ffffffeffffull)return false;
    __try{memcpy(&out,(const void*)at,sizeof out);return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static uint32_t dword(uintptr_t at){uint32_t v=0;return get(at,v)?v:0;}
static uintptr_t link(uintptr_t at){uintptr_t v=0;return get(at,v)?v:0;}

// The part of an entity stored in this column of its type's table.
static uintptr_t part(uintptr_t table,uint32_t handle,uint32_t column){
    const uint32_t stride=dword(table+0x14);
    const uintptr_t index=link(table+0x20),pools=link(table+0x30);
    uint16_t slot=0xffff;
    if(!stride||column>=stride||!index||!pools||!get(index+2*(uintptr_t(handle&0x1ffff)*stride+column),slot)||slot==0xffff)return 0;
    const uintptr_t first=link(pools+column*16),size=link(pools+column*16+8);
    return first&&size&&size<0x100000?first+slot*size:0;
}
static uintptr_t typeTable(uint32_t handle){return image()+0xABBF3B0+uintptr_t(handle>>17&31)*0x238;}
static uintptr_t typePart(uint32_t handle,uint32_t columnAt){
    uint8_t column=0xff;const auto table=typeTable(handle);
    return get(table+columnAt,column)&&column!=0xff?part(table,handle,column):0;
}
static bool isPlayer(uint32_t handle){return image()&&(handle&0x3E0000)==0x60000;}
// How the game describes him right now.
static bool current(uint32_t handle,Desc& out){
    const auto look=isPlayer(handle)?typePart(handle,0x63):0;
    return look&&get(look+0xE0,out)&&(out.w[12]&0xff)==1;
}
// The game's hash maps: groups of 16, a control byte (0x80 = empty) and a 16-byte entry each.
template<class F> static void eachEntry(uintptr_t map,F&& use){
    const uint32_t groups=dword(map);const uintptr_t data=link(map+8);
    if(!groups||groups>256||(groups&(groups-1))||!data)return;
    for(uint32_t g=0;g<groups;g++){
        uint8_t control[16];const auto at=data+g*0x110;
        if(!get(at,control))return;
        for(int i=0;i<16;i++)if(!(control[i]&0x80))if(const auto value=link(at+16+i*16+8))use(value,dword(at+16+i*16));
    }
}
constexpr int kMaxKnown=64;
// The copies kept with an entity. only: the person they are about, 0 for anyone.
static void records(uint32_t handle,uint32_t only,uintptr_t* out,int& n){
    if(const auto heat=typePart(handle,0x6D))eachEntry(heat+0x58,[&](uintptr_t areas,uint32_t about){
        if(only&&about!=only)return;
        eachEntry(areas,[&](uintptr_t list,uint32_t){
            const uint32_t count=dword(list+4);const uintptr_t first=link(list+8);
            if(!first||count>64)return;
            for(uint32_t i=0;i<count&&n<kMaxKnown;i++)if(const auto record=link(first+i*8))
                if(dword(record+4)==1&&dword(record)-1<255)out[n++]=record+0x10;
        });
    });
}
// The number other entities know this ped by.
static uint32_t pedNumber(uintptr_t ped){
    const uintptr_t pool=link(image()+0xABB6918),first=link(pool),marks=link(pool+0x28);const uint32_t size=dword(pool+8);
    if(!first||!marks||!size||ped<first)return 0;
    const uintptr_t i=(ped-first)/size;
    return i>0x1ffff?0:(dword(marks+i*4)&0xFFFE0000u)|uint32_t(i);
}
// Everything police know about him: three areas in his crime record, the search records, and those of his car.
static int known(uint32_t handle,uintptr_t* out){
    int n=0;
    if(!isPlayer(handle))return 0;
    const auto players=image()+0xABBEEB8;
    const auto crimes=part(players,handle,0x4A);
    if(crimes)for(int i=0;i<3;i++)out[n++]=crimes+0x56F0+i*0x1E0+0x20;
    records(handle,0,out,n);
    if(const auto seat=crimes?part(players,handle,0x47):0){
        const uint32_t state=dword(seat+0x10);
        uintptr_t car=state&0x20?link(seat+0x898):state&0x800?link(seat+0x8E8):0;
        if(!car)car=link(seat+0x578);
        const uint32_t number=car?dword(car+0x9C):0,him=number?pedNumber(link(crimes+8)&~uintptr_t(15)):0;
        if(him&&number!=handle)records(number,him,out,n);
    }
    return n;
}
static bool isKnown(const Desc& d){return (d.w[12]&0xff)==1&&(d.w[23]>>16&0xff)==1;} // filled in, and police have it
// The game's own tests (3014350 and 746F50): would police holding `had` know someone who looks like `now`?
static bool sameClothes(const Desc& now,const Desc& had){
    const auto a=now.w,b=had.w;
    if(!(b[8]|b[9]|b[10]))return false; // they never saw his clothes
    float s=a[2]==b[2]?.1f:0.f;
    for(int i:{4,6,10})if(a[i]==b[i])s+=.1f;
    if(!a[8]&&!a[9]){if(!b[8]&&!b[9])s+=.6f;}
    else if(!a[9]){if(a[8]==b[8])s+=b[9]?.5f:.6f;}
    else if(a[8]){if(a[8]==b[8])s+=.5f;if(a[9]==b[9])s+=.1f;}
    return s>=.5f;
}
static bool sameFace(const Desc& now,const Desc& had){
    const auto a=now.w,b=had.w;
    auto flag=[](const Desc& d,int i){return uint8_t(d.w[12]>>i*8);}; // 1 mask, 2 glasses, 3 hat
    bool any=false;for(int i=0;i<8;i++)any|=b[i]!=0;
    if(!any)return false; // they never saw his face
    // The game takes anyone masked for its suspect. Here it has to be the mask they saw, or a suit would give away
    // a disguise they had not seen through.
    if(flag(now,1)==1&&a[6])return a[6]==b[6];
    if((a[2]|b[2])&&a[2]==b[2])return true;
    if(b[4]&&a[0]==b[0]&&a[1]==b[1]&&a[4]==b[4])return true;
    if(flag(now,3)==1&&flag(now,2))return false;
    if(b[2]&&!b[4]&&!b[6]&&flag(had,3)==1&&flag(had,2)==1&&!a[2]&&flag(had,1))return false;
    if(a[0]!=b[0]||a[1]!=b[1])return false;
    return !(flag(now,1)|flag(had,1))&&(!((flag(now,2)|flag(had,2))&1)||!((flag(now,3)|flag(had,3))&1));
}
static bool sameWords(const Desc& a,const Desc& b,const uint8_t* words,int n){
    for(int i=0;i<n;i++)if(a.w[words[i]]!=b.w[words[i]])return false;
    return true;
}
static bool swap(uintptr_t at,uint32_t from,uint32_t to){
    if(from==to)return true;
    __try{return uint32_t(InterlockedCompareExchange((volatile LONG*)at,LONG(to),LONG(from)))==from;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static bool writable(uintptr_t at){
    MEMORY_BASIC_INFORMATION m{};
    return !(at&3)&&VirtualQuery((const void*)at,&m,sizeof m)==sizeof m&&m.State==MEM_COMMIT&&m.Type==MEM_PRIVATE&&
        m.Protect==PAGE_READWRITE&&at+sizeof(Desc)<=uintptr_t(m.BaseAddress)+m.RegionSize;
}
// ---- what they have seen --------------------------------------------------------------------------
// Face and clothes apart, the way police learn them. Newest last.
constexpr int kSeen=24;
constexpr ULONGLONG kCaseOver=10000; // no record for this long: the case is closed
struct Seen{Desc list[kSeen];int n;};
static Seen faces,outfits;
static uint32_t who=0;
static ULONGLONG nextLook=0,emptyAt=0;
static void forget(){faces.n=outfits.n=0;who=0;nextLook=emptyAt=0;}
static uint32_t faceFlags(const Desc& d){return d.w[12]&kFaceFlags;}
static bool sameSeenFace(const Desc& a,const Desc& b){return sameWords(a,b,faceWords,_countof(faceWords))&&faceFlags(a)==faceFlags(b);}
static bool sameSeenClothes(const Desc& a,const Desc& b){return sameWords(a,b,clothWords,_countof(clothWords));}
static void keep(Seen& s,const Desc& d,bool(*same)(const Desc&,const Desc&)){
    int at=0;while(at<s.n&&!same(s.list[at],d))at++;
    if(at==s.n&&s.n==kSeen)at=0;
    if(at<s.n){memmove(s.list+at,s.list+at+1,(s.n-at-1)*sizeof(Desc));s.n--;}
    s.list[s.n++]=d;
}
static const Desc* find(const Seen& s,const Desc& now,bool(*match)(const Desc&,const Desc&)){
    for(int i=s.n;i-->0;)if(match(now,s.list[i]))return &s.list[i];
    return nullptr;
}
// Every word is swapped against what was read, so a sighting the game stores at the same moment wins.
static void give(uintptr_t at,const Desc& had,const Desc& seen,const uint8_t* words,int n){
    for(int i=0;i<n;i++)swap(at+words[i]*4,had.w[words[i]],seen.w[words[i]]);
}
static int tick(uint32_t handle,ULONGLONG now){
    if(!isPlayer(handle)||now<nextLook)return 0; // no player for a moment (a cutscene, a load): keep what is known
    if(handle!=who){forget();who=handle;}
    nextLook=now+250;
    uintptr_t copies[kMaxKnown];Desc had[kMaxKnown];
    int n=0;const int all=known(handle,copies);
    for(int i=0;i<all;i++)if(get(copies[i],had[n])&&isKnown(had[n]))copies[n++]=copies[i];
    if(!n){
        if(!emptyAt)emptyAt=now;
        if(now-emptyAt>=kCaseOver)faces.n=outfits.n=0;
        return 0;
    }
    emptyAt=0;
    for(int i=0;i<n;i++){
        bool face=false;for(int k=0;k<8;k++)face|=had[i].w[k]!=0;
        if(face)keep(faces,had[i],sameSeenFace);
        if(had[i].w[8]|had[i].w[9]|had[i].w[10])keep(outfits,had[i],sameSeenClothes);
    }
    Desc d;
    if(!current(handle,d))return 0;
    const Desc *face=find(faces,d,sameFace),*clothes=find(outfits,d,sameClothes);
    int changed=0;
    for(int i=0;i<n;i++){
        const bool f=face&&!sameFace(d,had[i]),c=clothes&&!sameClothes(d,had[i]);
        if((!f&&!c)||!writable(copies[i]))continue;
        if(c)give(copies[i],had[i],*clothes,clothWords,_countof(clothWords));
        if(f){
            give(copies[i],had[i],*face,faceWords,_countof(faceWords));
            swap(copies[i]+48,had[i].w[12],(had[i].w[12]&~kFaceFlags)|faceFlags(*face));
        }
        changed++;
    }
    return changed;
}
}
