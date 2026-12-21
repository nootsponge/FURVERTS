#pragma once
// Live fur strands (0.13.0). The game keeps each metapeds_*.zmt it has loaded as one PSIN copy in
// private read-write memory, byte for byte the file (seen on build 1794606036, 2026-12-20). Every
// strand slot (paint.h strandPos) names a hair_color_presets_database preset. Writing another existing
// preset name there and wearing the part again rebuilds its strands in that colour, with no restart.
// A copy is recognised by the local template (regions-080, checked by SHA-256): its first 32 bytes at
// a page start and 24 bytes either side of both slots. Only an existing preset name is ever replaced,
// and the names found before the first write are put back on Take Off and on shutdown.
namespace furlive {
constexpr int kFiles=5,kCopies=4;
struct Shape{uint32_t size;uint8_t head[32],pre[2][24],post[2][24];};
static Shape shapes[kFiles];
static bool shapesReady=false,shapesFailed=false;
static uintptr_t copies[kFiles][kCopies];
static uint32_t original[kFiles][2]; // 0 = never written
static uintptr_t found[kFiles][kCopies];
static int foundCount[kFiles];
static volatile LONG scanning=0;

static bool isHair(uint32_t v){
    for(auto h:furpack::hair)if(h==v)return true;
    return false;
}
static bool shapeFrom(int i,const furpack::Bytes& b){
    auto& s=shapes[i];
    if(b.size()<64||b.size()>0x7fffffff||memcmp(b.data(),"PSIN",4))return false;
    s.size=uint32_t(b.size());memcpy(s.head,b.data(),32);
    for(int f=0;f<2;f++){
        size_t o=size_t(furpack::strandPos[i][f]);
        if(o<32+24||o+4+24>b.size())return false;
        memcpy(s.pre[f],b.data()+o-24,24);memcpy(s.post[f],b.data()+o+4,24);
    }
    return true;
}
// Reads the five local templates once. The full copies are dropped at once, so the scan never meets them.
static bool loadShapes(){
    if(shapesReady||shapesFailed)return shapesReady;
    try{
        if(!g_logDir[0])throw "no data folder";
        auto folder=furpack::fs::u8path(g_logDir)/"regions-080";
        for(int i=0;i<kFiles;i++){
            auto b=furpack::read(folder/furpack::assets[i].name);
            auto d=furpack::digest(b);
            char hex[65];for(int k=0;k<32;k++)snprintf(hex+2*k,3,"%02X",d[k]);
            if(strcmp(hex,furpack::assets[i].sha)||!shapeFrom(i,b))throw "template mismatch";
        }
        shapesReady=true;
    }catch(...){
        shapesFailed=true;writeLog("Live strands: regions-080 templates missing or changed. Strands need Save and a restart.");
    }
    return shapesReady;
}
static bool same(uintptr_t p,int i){
    const auto& s=shapes[i];
    __try{
        auto b=reinterpret_cast<const uint8_t*>(p);
        // Bytes 16-23 are AA filler in the file; the game writes a pointer there when it loads it.
        if(memcmp(b,s.head,16)||memcmp(b+24,s.head+24,8))return false;
        for(int f=0;f<2;f++){
            size_t o=size_t(furpack::strandPos[i][f]);
            if(memcmp(b+o-24,s.pre[f],24)||memcmp(b+o+4,s.post[f],24))return false;
            if(!isHair(*reinterpret_cast<const volatile uint32_t*>(b+o)))return false;
        }
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static uint32_t peek(uintptr_t p){
    __try{return *reinterpret_cast<const volatile uint32_t*>(p);}
    __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
// Background pass over committed private read-write pages: one aligned read per page start.
static DWORD WINAPI scanThread(void*){
    memset(found,0,sizeof found);memset(foundCount,0,sizeof foundCount);
    uint32_t smallest=0xffffffff;
    for(auto& s:shapes)if(s.size<smallest)smallest=s.size;
    MEMORY_BASIC_INFORMATION m;
    uintptr_t at=0x10000;
    while(VirtualQuery(reinterpret_cast<void*>(at),&m,sizeof m)==sizeof m){
        auto base=reinterpret_cast<uintptr_t>(m.BaseAddress);size_t size=m.RegionSize;
        if(m.State==MEM_COMMIT&&m.Type==MEM_PRIVATE&&m.Protect==PAGE_READWRITE)
            for(size_t off=0;off+smallest<=size;off+=4096){
                if(peek(base+off)!=0x4E495350u)continue; // "PSIN"
                for(int i=0;i<kFiles;i++)
                    if(off+shapes[i].size<=size&&foundCount[i]<kCopies&&same(base+off,i))found[i][foundCount[i]++]=base+off;
            }
        if(base+size<=at)break;
        at=base+size;
    }
    InterlockedExchange(&scanning,0);
    return 0;
}
// Called from a Kerosene job: waits (yielding) for one background pass, up to 20 s.
static bool scan(){
    if(!loadShapes()||InterlockedCompareExchange(&scanning,1,0))return false;
    HANDLE t=CreateThread(nullptr,0,scanThread,nullptr,0,nullptr);
    if(!t){InterlockedExchange(&scanning,0);return false;}
    CloseHandle(t);
    auto start=GetTickCount64();
    while(scanning){
        if(GetTickCount64()-start>20000){writeLog("Live strands: memory pass still running after 20 s");return false;}
        WAIT(50);
    }
    memcpy(copies,found,sizeof copies);
    char line[160];
    snprintf(line,sizeof line,"Live strands: found c=%d m=%d g=%d s=%d b=%d in %llu ms",foundCount[0],foundCount[1],
        foundCount[2],foundCount[3],foundCount[4],GetTickCount64()-start);
    writeLog(line);
    return true;
}
static bool store(uintptr_t p,uint32_t v){
    __try{InterlockedExchange(reinterpret_cast<volatile LONG*>(p),LONG(v));return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// -1: no copy of the file known, 0: already showing, 1: written (the part must be worn again).
static int set(int i,const uint32_t want[2]){
    int result=-1;
    for(auto& p:copies[i]){
        if(!p)continue;
        if(!same(p,i)){p=0;continue;}
        if(result<0)result=0;
        for(int f=0;f<2;f++){
            auto at=p+size_t(furpack::strandPos[i][f]);
            uint32_t old=peek(at);
            if(old==want[f]||!isHair(want[f]))continue;
            if(!original[i][f])original[i][f]=old;
            if(store(at,want[f]))result=1;
        }
    }
    return result;
}
static bool written(int i){return original[i][0]||original[i][1];}
// Part i's strands as the Studio draft wants them. Skips the memory pass while nothing differs from
// what the game loaded at launch.
static int applyPart(int i,bool& scanned){
    if(i<0||i>=kFiles||!ready())return 0;
    uint32_t want[2];
    bool differs=written(i);
    for(int f=0;f<2;f++){
        want[f]=furpack::hair[furpack::design.strand[f][i]];
        differs|=furpack::design.strand[f][i]!=furpack::atLaunch.strand[f][i];
    }
    if(!differs)return 0;
    int r=set(i,want);
    if(r<0&&!scanned){scanned=true;if(scan())r=set(i,want);}
    return r;
}
static void restore(){
    for(int i=0;i<kFiles;i++){
        if(!written(i))continue;
        for(auto p:copies[i])if(p&&same(p,i))
            for(int f=0;f<2;f++)if(original[i][f])store(p+size_t(furpack::strandPos[i][f]),original[i][f]);
        original[i][0]=original[i][1]=0;
    }
}
static void shutdown(){
    restore();
    for(int t=0;t<40&&scanning;t++)Sleep(50); // never unload under a running pass
}
}
