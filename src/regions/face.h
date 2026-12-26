#pragma once
// VISE 0.9.1 vise-textures 0.1.0 (MIT, letilav0/VISE, runtime.cpp and planner.hpp).
// Only replacement pixels in a verified PoolPlan::region. No table, pointer or GPU edits.
namespace faceLive {
using furpack::Bytes;
constexpr size_t size=furpack::texBytes;
constexpr uint64_t keys[]={0x43C1BFCBEEFC5EC2ull,0xE2D403B69A7123DDull,0x535CC4DEB6BBEC59ull};
struct Face {
    Bytes original,last;
    uint8_t picks[14]{};
    bool changed=false;
};
static Face faces[3];
static HMODULE verified=nullptr;
static bool warned[3]{};
struct Section {uintptr_t base;size_t length;};
#ifdef FURRY_SIM
static Section simulated{};
#endif
static bool compatible(HMODULE module){
    if(!module)return false;
    if(verified==module)return true;
    wchar_t path[1024]{};
    DWORD n=GetModuleFileNameW(module,path,_countof(path));
    if(!n||n>=_countof(path))return false;
    auto hash=furpack::digest(furpack::read(path));
    char hex[65];
    for(int k=0;k<32;k++)snprintf(hex+2*k,3,"%02X",hash[k]);
    if(strcmp(hex,"95CAF1E1C101611A6CBFCA7CBB31BC2A65D29F48F5EB997EFF6A3977D4ECBFED"))return false;
    verified=module;return true;
}
static bool dataSection(Section& out){
    if(!ready())return false;
#ifdef FURRY_SIM
    out=simulated;return out.base!=0;
#else
    auto mod=GetModuleHandleW(L"vise-textures.asi");
    if(!mod||mod!=verified)return false;
    __try{
        uintptr_t base=uintptr_t(mod);
        auto dos=(IMAGE_DOS_HEADER*)base;
        if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return false;
        auto nt=(IMAGE_NT_HEADERS64*)(base+dos->e_lfanew);
        if(nt->Signature!=IMAGE_NT_SIGNATURE)return false;
        auto s=IMAGE_FIRST_SECTION(nt);
        for(unsigned i=0;i<nt->FileHeader.NumberOfSections;i++,s++){
            if(memcmp(s->Name,".data\0\0\0",8))continue;
            if(uint64_t(s->VirtualAddress)+s->Misc.VirtualSize>nt->OptionalHeader.SizeOfImage)return false;
            out={base+s->VirtualAddress,s->Misc.VirtualSize};return true;
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){}
    return false;
#endif
}
static bool privateBuffer(uintptr_t p,size_t n){
    MEMORY_BASIC_INFORMATION m{};
    return p>=65536&&p+n>p&&VirtualQuery((void*)p,&m,sizeof m)==sizeof m&&
        m.Type==MEM_PRIVATE&&m.State==MEM_COMMIT&&m.Protect==PAGE_READWRITE&&
        p+n<=uintptr_t(m.BaseAddress)+m.RegionSize;
}
// MSVC x64 vector<unique_ptr<PoolState>>. A pool may contain other mods' spans.
struct Vec {uintptr_t start,end,cap;};
static bool valid(const Vec& v,size_t stride,size_t limit){
    return v.start<v.end&&v.end<=v.cap&&v.cap-v.start<=limit&&
           (v.end-v.start)%stride==0&&privateBuffer(v.start,v.end-v.start);
}
static uintptr_t locate(int h,int* reads=nullptr){
    Section data{};
    if(h<0||h>=3||!dataSection(data))return 0;
    uintptr_t match=0;
    const char* rel=h?"data\\ttdb\\peds\\ttdb_peds_1_3.ttpf":"data\\ttdb\\peds\\ttdb_peds_2_3.ttpf";
    for(size_t i=0;i+sizeof(Vec)<=data.length;i+=8){
        __try{
            Vec pools;memcpy(&pools,(void*)(data.base+i),sizeof pools);
            if(!valid(pools,8,4096))continue;
            for(auto slot=pools.start;slot<pools.end;slot+=8){
                auto p=wide((void*)slot);
                if(!privateBuffer(p,248)||wide((void*)(p+16))!=strlen(rel))continue;
                auto str=wide((void*)p);
                if(!privateBuffer(str,strlen(rel))||memcmp((void*)str,rel,strlen(rel)))continue;
                Vec region,spans;
                memcpy(&region,(void*)(p+200),24);memcpy(&spans,(void*)(p+224),24);
                if(!valid(region,1,1ull<<30)||!valid(spans,24,24*8192))continue;
                for(auto s=spans.start;s<spans.end;s+=24){
                    if(wide((void*)(s+16))!=keys[h]||wide((void*)(s+8))!=size)continue;
                    auto offset=wide((void*)s);
                    if(region.end-region.start<size||offset>region.end-region.start-size)return 0;
                    auto hit=region.start+offset;
                    if(match&&match!=hit)return 0;
                    match=hit;
                    // VISE 0.9.1 PoolState::reads is shared by the whole pool.
                    if(reads&&privateBuffer(p,276))*reads=*(const volatile int*)(p+272);
                }
            }
        }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
    }
    return match;
}
static bool checkedPixels(int h,const Bytes& expected,const Bytes* next=nullptr){
    if(!ready()||expected.size()!=size||(next&&next->size()!=size))return false;
    auto dst=(uint8_t*)locate(h);
    if(!dst)return false;
    __try{
        if(memcmp(dst,expected.data(),size))return false;
        if(!next)return true;
        memcpy(dst,next->data(),size);
        return !memcmp(dst,next->data(),size);
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static bool different(int h,const furpack::Plan& plan){
    return h>=0&&h<3&&memcmp(plan.face[h],faces[h].original.empty()?
        furpack::atLaunch.face[h]:faces[h].picks,14)!=0;
}
static bool prepare(int h,const furpack::Plan& plan,Bytes& out){
    if(!ready()||!g_logDir[0]||furpack::faceAtLaunch[h]==furpack::Digest{})return false;
#ifndef FURRY_SIM
    if(!compatible(GetModuleHandleW(L"vise-textures.asi")))return false;
#endif
    auto folder=furpack::fs::u8path(g_logDir)/"regions-080";
    auto& face=faces[h];
    if(face.original.empty()){
        auto b=furpack::makeAsset(folder,6+h,furpack::atLaunch);
        if(furpack::digest(b)!=furpack::faceAtLaunch[h])return false;
        face.last.assign(b.begin()+512,b.end());
        face.original=face.last;
        memcpy(face.picks,furpack::atLaunch.face[h],14);
    }
    auto b=furpack::makeAsset(folder,6+h,plan);
    out.assign(b.begin()+512,b.end());
    return checkedPixels(h,face.last);
}
// VODKA keeps streamed textures on the card by name (larp-gpu mips.rs, Store) and shows a kept one
// without reading it again, so edited pixels never arrive. LARP_KEPT_MIPS_MB is that cache's size.
// The launcher's Texture cache setting passes it: 1 MiB is its minimum, blank is 128-512 MiB.
static bool smallCache(){
    char v[16]{};
    DWORD n=GetEnvironmentVariableA("LARP_KEPT_MIPS_MB",v,sizeof v);
    return n&&n<sizeof v&&v[0]>='0'&&v[0]<='9'&&atoi(v)<=4;
}
// VODKA reads that limit once, when it first keeps a texture, long after plugins load. So with a painted head
// installed FURVERTS asks for 0 (keep none) as the plugin loads. A value from the launcher is left alone.
// Only the game's own process environment: no VODKA file or memory is changed.
static bool ownLimit=false;
static bool askSmallCache(const wchar_t* folder){
    wchar_t v[4];
    SetLastError(0);
    if(GetEnvironmentVariableW(L"LARP_KEPT_MIPS_MB",v,4)||GetLastError()!=ERROR_ENVVAR_NOT_FOUND)return false;
    bool painted=false;
    for(auto name:{L"Mascot",L"Chase"}){
        wchar_t file[1200];
        if(swprintf(file,1200,L"%ls\\mods\\textures\\furverts\\%ls.dgtex",folder,name)>0)
            painted|=GetFileAttributesW(file)!=INVALID_FILE_ATTRIBUTES;
    }
    return painted&&SetEnvironmentVariableW(L"LARP_KEPT_MIPS_MB",L"0");
}
#ifndef FURRY_SIM
static wchar_t hostFolder[1024]; // set only inside a supported VODKA host
static const struct AtLoad{
    AtLoad(){
        wchar_t path[1024]{};
        DWORD n=GetModuleFileNameW(nullptr,path,1024);
        auto* cut=n&&n<1024?wcsrchr(path,L'\\'):nullptr;
        if(!cut||!isVodkaHost(cut+1))return;
        *cut=0;
        wchar_t self[1024]{};HMODULE me=nullptr;
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&askSmallCache,&me))
            GetModuleFileNameW(me,self,1023);
        setup::atLoad(path,self);
        wcscpy_s(hostFolder,path);
        if(!setup::oldCopy)ownLimit=askSmallCache(path);
    }
} atLoad;
#endif
static bool stale=false; // the last edit was not read again even after the longer swap
static int tracked=-1,initialReads=-1;
static ULONGLONG checkAfter=0;
static void reportReads(){
    if(tracked<0||GetTickCount64()<checkAfter)return;
    int h=tracked,after=-1;tracked=-1;
    if(!locate(h,&after)||after<0)return;
    char line[150];
    snprintf(line,sizeof line,"Live face: %s VISE pool reads %d -> %d. %s",sources[h],initialReads,after,
        after==initialReads?"No fresh stream observed.":"Shared pool activity only, check face visually.");
    writeLog(line);
}
static bool commit(int h,const furpack::Plan& plan,Bytes& out){
    auto& face=faces[h];
    if(!checkedPixels(h,face.last,&out))return false;
    initialReads=-1;stale=false;
    tracked=locate(h,&initialReads)&&initialReads>=0?h:-1;
    checkAfter=GetTickCount64()+2500;
    face.last.swap(out);face.changed=face.last!=face.original;
    memcpy(face.picks,plan.face[h],14);
    warned[h]=false;
    char line[120];snprintf(line,sizeof line,"Live face: %s VISE pixels verified, key %016llX",sources[h],keys[h]);
    writeLog(line);return true;
}
static void restore(){
    tracked=-1;
    for(int h=0;h<3;h++){
        auto& f=faces[h];
        if(!f.changed)continue;
        if(checkedPixels(h,f.last,&f.original)){f=Face{};writeLog("Live face: restored launch texture");}
        else writeLog("Live face: restore refused, VISE pool unavailable or changed");
    }
}
static void shutdown(){
    restore();verified=nullptr;stale=false;
    for(auto& f:faces)f=Face{};
    memset(warned,0,sizeof warned);
}
}
