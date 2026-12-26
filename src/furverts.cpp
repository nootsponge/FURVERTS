// FURVERTS 1.2.1, a Kerosene addon by ImWeeabooTrash
// Credit: Soren (x.com/sorenkitsune) for fursuit research;
//         Kerosene (MIT, ACDevkit) for kit-pin/wear approach and MetaPed layout.
//
// Studio uses Kerosene addon API 1.3 and the VISE overlay.
#include "kerosene_addon.h"
#ifndef FURRY_SIM
#include "main.h"
#include "nativecaller.h"
#endif
#include "types.h"

#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>
#include <windows.h>
#include "host.h"

// ============================================================
// Piece data
// ============================================================
struct Piece { uint32_t item, pack; const char* label; };

static const Piece kChase[] = {
    {0x408405AA, 0x44E21C90, "Chase body"},
    {0xC69879C5, 0xD9E5EE46, "Chase head"},
    {0x31E1A092, 0x44E21C90, "Chase paws"},
    {0x37D14207, 0x1E2F0834, "Chase shoes"},
    {0x7FE398DA, 0x44E21C90, "Chase tail"},
};
static const Piece kApex[] = {
    {0x1A63CD8E, 0x44E21C90, "Apex body"},
    {0xF253EF95, 0x44E21C90, "Apex head"},
    {0xBC12DBD9, 0x44E21C90, "Apex paws"},
    {0xA839D1AC, 0x44E21C90, "Apex shoes"},
    {0x5424B945, 0x44E21C90, "Apex tail"},
};
static const Piece kMascot[] = {
    {0x6DF7E091, 0x44E21C90, "Mascot body"},
    {0xB6F2DA7A, 0x44E21C90, "Mascot head"},
    {0xECD49679, 0x44E21C90, "Mascot paws"},
    {0x37D14207, 0x1E2F0834, "Mascot shoes"},
    {0x918A3C27, 0x44E21C90, "Mascot tail"},
};
// Separate global-kit definitions with palette textures. Same meshes as the
// painted heads, different diffuse assets. See FURSUIT-COLOURS.md section 8.
static constexpr Piece zoneHeads[]={
    {0x86D1EAAD,0x44E21C90,"Fox fur (M7)"},
    {0xE97FE5F6,0x44E21C90,"Cat fur (M9)"}
};
static bool validSource(int i,int source){
    return i>=0 && i<5 && source>=0 && (source<3 || (i==1 && source<5));
}
static const Piece& piece(int i,int source){
    if(i==1 && source>=3 && source<5)return zoneHeads[source-3];
    return (source==0?kMascot:source==1?kChase:kApex)[i];
}
// Head styles in kit record order (global kit and ie_polcc_m_00, build 1794606036). Soren's
// in-game variant numbers follow this order. Styles 0-7 are face expressions (brows and lids
// change together). Style 8 swaps in the no-ears mesh 6801237A7EE82A8A and exists only on heads
// that use the Chase mesh (Mascot, Chase, Fox). Apex and Cat have styles 0-7.
static constexpr uint32_t kHeadStyles[9]={0x44E21C90,0x6D70155C,0x773228E0,0xC7ED4A55,
    0xD9E5EE46,0x56B0E7DE,0x4020BABE,0x910FDC9B,0x04400361};
static int headStyleCount(int i,int source){
    if(i!=1)return 0;
    return source==0||source==1||source==3?9:8;
}
static int defaultHeadStyle(int i,int source){
    uint32_t pack=piece(i,source).pack;
    for(int s=0;s<9;s++)if(kHeadStyles[s]==pack)return s;
    return 0;
}
static const char* headStyleName(int,int s){
    // Read from Soren's clips: Chase styles 4-8 and Apex 0-7. Styles 4-7 look the same on both
    // meshes (brows and lids), so the names are shared. Style 8 keeps a neutral face.
    static const char* const names[9]={"Neutral","Unimpressed","Surprised","Worried","Angry",
        "Smug","Sleepy","Focused","No ears"};
    return s>=0&&s<9?names[s]:"";
}




// Category hashes (joaat of name; "?" entries verified against metaped_categories.txt index 184)
static constexpr uint32_t kCatCostume = 0x596DBAB8u; // joaat("costume")
static constexpr uint32_t kCatMasks   = 0x7505EF42u; // joaat("masks")
static constexpr uint32_t kCatGloves  = 0xEABE0032u; // joaat("gloves")
static constexpr uint32_t kCatShoes   = 0xD7C6BADDu; // joaat("shoes")
static constexpr uint32_t kCatBelt    = 0xCB9390D3u; // index 184 in metaped_categories.txt ("?"; drawable family = beltattachmentnovelty)


// Category hash → name
struct CatName { uint32_t h; const char* n; };
static const CatName kCatNames[] = {
    {kCatCostume,"costume"},{kCatMasks,"masks"},{kCatGloves,"gloves"},
    {kCatShoes,"shoes"},{kCatBelt,"beltattachmentnovelty(?)"},
    {0xB7174333u,"T-shirt"},{0x917311A8u,"shorts"},{0x9925C067u,"hats"},{0x1D4C528Au,"pants"},{0x1B3E549Cu,"shirts"},
    {0xB82D0DBAu,"jackets"},{0x777EC6EFu,"boots"},{0x7B420F92u,"socks"},
};
static const char* catName(uint32_t h) {
    for (const auto& c : kCatNames) if (c.h == h) return c.n;
    return nullptr;
}



// ============================================================
// Raw game constants (1.0.2.1 Xbox, PE timestamp 1794606036)
// ============================================================
static constexpr uint32_t kExpectedBuild = 1794606036u;
static constexpr uint64_t kPolccModel    = 0xC10B46C5B409C8E8ull;

// MetaPed layout (from ref\kerosene\src\metaped.cpp and research\wardrobe\NOTES.md)
static constexpr uint32_t kEcsOff    = 0x9C;
static constexpr uint32_t kCountOff  = 0x160;
static constexpr uint32_t kBlocksOff = 0x168;
static constexpr uint32_t kEntrySize = 0x28;
static constexpr uint32_t kItemOff   = 0x50;
static constexpr uint32_t kCatOff    = 0x54;
static constexpr uint32_t kRecordOff = 0x08;
static constexpr uint32_t kRecordScan = 0x20; // scan first 32 bytes for 12-byte key
static constexpr uint32_t kMaxComps  = 512;



// ============================================================
// Function pointer types
// ============================================================
typedef void     (*FnBuildKey)     (uint8_t* k12, uint32_t item, uint32_t gender, uint32_t pack);
typedef bool     (*FnIsResident)   (const uint8_t* k12);
typedef void     (*FnRequestAsset) (uint8_t* out12, const uint8_t* in12, uint32_t flags,
                                    const float* pos4, const void* d1, const void* d2);
typedef void*    (*FnModelInfo)    (uint64_t key, uint32_t* numOut, uint8_t skip);
typedef uint8_t* (*FnDefaultLook)  (uint8_t* out12, uint32_t modelNum, uint32_t lookIdx);
typedef uint64_t (*FnResolveEntity)(const uint64_t* ref);
typedef void     (*FnRemoveCats)   (uint64_t ped, const void* slice, void* removed, uint8_t flags);
typedef uint64_t (*FnGetMetaPed)   (uint32_t ecs);

static FnBuildKey      g_buildKey      = nullptr;
static FnIsResident    g_isResident    = nullptr;
static FnRequestAsset  g_requestAsset  = nullptr;
static FnModelInfo     g_modelInfo     = nullptr;
static FnDefaultLook   g_defaultLook   = nullptr;
static FnResolveEntity g_resolveEntity = nullptr;
static FnRemoveCats    g_removeCats    = nullptr;
static FnGetMetaPed    g_getMetaPed    = nullptr;
static bool            g_ready         = false;


static void initGameFuncs() {
    g_ready=false;
    if (getGameVersion()!=kExpectedBuild || !getGameBase()) return;
    auto base = reinterpret_cast<uintptr_t>(getGameBase());
    g_buildKey      = reinterpret_cast<FnBuildKey>     (base + 0x01A67930u);
    g_isResident    = reinterpret_cast<FnIsResident>   (base + 0x019E4DD0u);
    g_requestAsset  = reinterpret_cast<FnRequestAsset> (base + 0x007A0E80u);
    g_modelInfo     = reinterpret_cast<FnModelInfo>    (base + 0x000BF810u);
    g_defaultLook   = reinterpret_cast<FnDefaultLook>  (base + 0x05B56080u);
    g_resolveEntity = reinterpret_cast<FnResolveEntity>(base + 0x0526E340u);
    g_removeCats    = reinterpret_cast<FnRemoveCats>   (base + 0x027AB720u);
    g_getMetaPed    = reinterpret_cast<FnGetMetaPed>   (base + 0x00FE83B0u);
    g_ready = true;
}

// ============================================================
// Natives
// ============================================================
static constexpr uint64_t kNativePlayerPed = 0x6471F11FF69D8A77ull;
static constexpr uint64_t kNativeWear      = 0x33E80177B03DA5B6ull;
static constexpr uint64_t kNativeRemove    = 0xD91AA37E72B91618ull;

// ============================================================
// MetaPed key helpers
// ============================================================
struct MKey {
    alignas(16) uint8_t b[16] = {};
    uint64_t lo()    const { uint64_t v=0; memcpy(&v, b,   8); return v; }
    uint32_t hi()    const { uint32_t v=0; memcpy(&v, b+8, 4); return v; }
    bool     empty() const { return !lo() && !hi(); }
};

static bool ready(){return g_ready && getGameVersion()==kExpectedBuild;}
static Entity playerNow(){
    if(ready()) __try { return vh::invoke<Entity>(kNativePlayerPed); } __except(1){}
    return {};
}
// Persistent character and body model checks adapted from Kerosene game.cpp / metaped.cpp.
static int jasonGender(Entity p){
    if(!ready() || !p.valid()) return -1;
    __try {
        Entity pc=vh::invoke<Entity>(0xC2AFEF69CD5E1C47ull,p);
        if(!pc.valid() || vh::invoke<uint32_t>(0xE14D40F7F7B2B95Dull,pc)!=0x072B3FF4) return -1;
        uint64_t ref[]={p.a,p.b};
        auto ped=g_resolveEntity(ref);
        if(!ped)return -1;
        auto mi=*(uintptr_t*)(ped+0x20);
        if(!mi)return -1;
        auto h=*(uint32_t*)(mi+0x264);
        return h!=0 && h!=0xF6A70676;
    } __except(1){return -1;}
}
static bool buildKey(MKey& out,uint32_t item,uint32_t pack){
    if(!item || !g_buildKey)return false;
    int gender=jasonGender(playerNow());
    if(gender<0)return false;
    out=MKey{};
    __try {g_buildKey(out.b,item,gender,pack);} __except(1){return false;}
    const uint32_t resolved=uint32_t(out.lo()>>32);
    if(uint32_t(out.lo())!=item || !resolved || (pack && resolved!=pack) ||
       out.b[8]!=((gender<<4)|1) || out.b[11]!=0xff)return false;
    out.b[9]  = 0x04;
    out.b[10] = 0x0F;
    return true;
}
static bool isResident(const MKey& k) {
    if(!ready())return false; bool r=false;
    __try { r = g_isResident(k.b); } __except(1) {}
    return r;
}
alignas(16) static const float kZeroPos[4] = {};
static void requestAsset(const MKey& k) {
    if(!ready())return; alignas(16) uint8_t d1[32]={}, d2[32]={};
    MKey out;
    __try { g_requestAsset(out.b, k.b, 0, kZeroPos, d1, d2); } __except(1) {}
}

// ============================================================
// Memory readability
// ============================================================
static bool readable(uintptr_t p, size_t n) {
    if (p < 0x10000 || p+n < p) return false;
    MEMORY_BASIC_INFORMATION mi;
    for (uintptr_t q = p & ~(uintptr_t)0xFFF; q < p+n; q += 0x1000)
        if (!VirtualQuery((void*)q, &mi, sizeof mi) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD|PAGE_NOACCESS)) || !(mi.Protect & 0xEE))
            return false;
    return true;
}

// ============================================================
// Worn component (read from live MetaPed)
// ============================================================
struct WornComp {
    uintptr_t entry; // Only valid during this read, before yielding to the game.
    uint32_t item, cat, resolvedPack;
    uint8_t appearance[7];
    uint8_t  key[12];
    bool     hasKey;
    uint32_t pack()const{uint32_t x=resolvedPack;if(hasKey)memcpy(&x,key+4,4);return x;}
    uint8_t definition[36],record[184];
    bool decoded,hasRecord;
};

static bool suitCategory(uint32_t c){
    return c==kCatCostume || c==kCatMasks || c==kCatGloves || c==kCatShoes || c==kCatBelt;
}
// Street layers from Kerosene's metaped.cpp kCovering (MIT). Exclude body/skin.
static int streetLayer(uint32_t cat){
    switch(cat){
    case 0x1B3E549C:case 0xD0C4E8D3:case 0xC4F25EB5:case 0xB7174333:case 0x2530336D:case 0x1D36A415:
    case 0x3F50F104:case 0xCDC8E407:case 0xC18815D6:case 0x690FFEE0:case 0x2CAA4535:case 0x332E92D8:
    case 0x70D4BE6A:case 0x0818A780:case 0x7C3C43E7:case 0xB82D0DBA:case 0xAD664D61:case 0x53D302D9:
    case 0xE06D30CE:case 0xECE2D351:case 0x9DEBFCC2:case 0x485EE834:case 0x52B16A2E:case 0x995B4F19:
    case 0xAC641C9A:case 0x69BE105F:case 0x58FED40C:return 1;
    case 0x1D4C528A:case 0xC9A23663:case 0xAED56539:case 0x917311A8:case 0x49C12CE0:case 0xF5D208E9:return 2;
    case 0xC694E875:case 0xF861E7CA: // altshoes, proxyshoes
    case 0x777EC6EF:case 0x2393DFC8:case 0xABDEF141:case 0x7B420F92:case 0x0F8C1911:case 0x6034E61E:return 4;
    default:return 0;
    }
}
// A poll needs only the resolved wear fields. Do not touch the optional
// asset carrier, request a definition or issue a page query on the hot path.
static bool hairCategory(uint32_t c);
static int readWorn(WornComp* out, int maxOut, bool poll=false, bool layers=false) {
    if (!g_resolveEntity || !g_getMetaPed || !ready()) return -1;
    Entity player;
    __try { player = playerNow(); } __except(1) { return -1; }

    alignas(16) uint64_t ref[2] = {player.a, player.b};
    uint64_t ped = 0;
    __try { ped = g_resolveEntity(ref); } __except(1) { return -1; }
    if (!ped) return -1;

    uint32_t ecs = 0;
    __try { ecs = *(const uint32_t*)(ped + kEcsOff); } __except(1) { return -1; }

    uint64_t meta = 0;
    __try { meta = g_getMetaPed(ecs); } __except(1) { return -1; }
    if (!meta) return -1;

    uint32_t count = 0;
    __try { count = *(const uint32_t*)(meta + kCountOff); } __except(1) { return -1; }
    if (count > kMaxComps) return -1;

    int n = 0;uint64_t block=0;
    for (uint32_t i = 0; i < count && n < maxOut; ++i) {
        uint64_t blockAt = meta + kBlocksOff + uint64_t(i/3)*8;
        WornComp& w = out[n];
        uint64_t rec = 0;
        __try {
            if(i%3==0)block=*(const uint64_t*)blockAt;
            if(block<0x10000)return -1;
            uint64_t entry=block+uint64_t(i%3)*kEntrySize;
            auto def=*(const uint64_t*)entry;
            if(def<0x10000)return -1;
            auto cat=*(const uint32_t*)(def+kCatOff);
            if(poll && !suitCategory(cat) && !(layers && (streetLayer(cat)||hairCategory(cat)||cat==0x83BC550A)))continue;
            w=WornComp{};
            w.entry=entry;
            w.cat=cat;
            w.item = *(const uint32_t*)(def + kItemOff);
            w.resolvedPack=*(const uint32_t*)(def+0x3c);
            memcpy(w.appearance,(const void*)(def+0x5c),7);
            if(!poll && (suitCategory(cat)||streetLayer(cat)))rec=*(const uint64_t*)(entry+kRecordOff);
        } __except(1) { return -1; }
        ++n;

        // Scan first kRecordScan bytes for 12-byte key: [item(4), pack(4), ?, 0x04, 0x0F, 0xFF]
        if (rec && w.item && readable(rec,kRecordScan+12)) {
            uint8_t buffer[kRecordScan+12];
            __try { memcpy(buffer,(const void*)rec,sizeof buffer); } __except(1) {continue;}
            for (uint32_t o = 0; o <= kRecordScan; o += 4) {
                auto candidate=buffer+o;
                uint32_t id,pack;
                memcpy(&id,candidate,4);
                memcpy(&pack,candidate+4,4);
                if(id!=w.item || !pack || candidate[11]!=0xff || (candidate[8]>>4)>1)continue;
                memcpy(w.key,candidate,12);
                w.hasKey=true;
                break;
            }
        }
    }
    return n;
}

// ============================================================
// Module state
// ============================================================
static const KeroseneApiV1*  g_api      = nullptr;
static char                  g_logDir[512] = "";
static std::vector<WornComp> g_savedOutfit;
static bool                  g_outfitSaved = false;

#include "records.h"


// Controller state

// ============================================================
// Logging helpers
// ============================================================
// Nothing is written in a normal build. A developer build with /DFURRY_LOG adds lines to furry.log in the data folder.
#ifdef FURRY_LOG
static void writeLog(const char* line){
    char path[600];
    if(!g_logDir[0]||snprintf(path,sizeof path,"%sfurry.log",g_logDir)>=590)return;
    if(FILE* f=fopen(path,"a")){fputs(line,f);fputc('\n',f);fclose(f);}
}
#else
static void writeLog(const char*){}
#endif
static void stripFursuitCategories(const Entity& player, const std::vector<WornComp>* keep=nullptr) {
    if (jasonGender(player)<0 || !g_resolveEntity || !g_removeCats) return;
    alignas(16) uint64_t ref[2] = {player.a, player.b};
    uint64_t ped = 0;
    __try { ped = g_resolveEntity(ref); } __except(1) { return; }
    if (!ped) return;
    static const uint32_t kCats[] = { kCatCostume, kCatMasks, kCatGloves, kCatShoes, kCatBelt };
    uint32_t cats[5], count = 0;
    for (uint32_t c : kCats) {
        bool own = false; // his own shoes or gloves are already back in this category
        if (keep) for (const auto& w : *keep) own |= w.cat == c;
        if (!own) cats[count++] = c;
    }
    if (!count) return;
    struct Slice { const uint32_t* cats; uint32_t count; uint32_t pad; };
    Slice s{cats, count, 0};
    __try { g_removeCats(ped, &s, nullptr, 0x1Du); } __except(1) {}
}

static void stripCategory(const Entity& player, uint32_t cat) {
    if (jasonGender(player)<0 || !g_resolveEntity || !g_removeCats) return;
    alignas(16) uint64_t ref[2] = {player.a, player.b};
    uint64_t ped = 0;
    __try { ped = g_resolveEntity(ref); } __except(1) { return; }
    if (!ped) return;
    struct Slice { const uint32_t* cats; uint32_t count; uint32_t pad; };
    Slice s{&cat, 1, 0};
    __try { g_removeCats(ped, &s, nullptr, 0x1Du); } __except(1) {}
}

// ============================================================
// Kit-pin helper
// ============================================================
static MKey g_lookKey;
static bool kitPin() {
    g_lookKey={};
    if (!ready() || !g_modelInfo || !g_defaultLook) return false;
    uint32_t modelNum = 0;
    void* rec = nullptr;
    __try { rec = g_modelInfo(kPolccModel, &modelNum, 0); } __except(1) {}
    if (!rec) { writeLog("furry: ie_polcc_m_00 not in model table"); return false; }
    __try { g_defaultLook(g_lookKey.b, modelNum, 0); } __except(1) {}
    if (g_lookKey.empty()) return false;
    if (!isResident(g_lookKey)) {
        requestAsset(g_lookKey);
        writeLog("furry: kit-pin requested for ie_polcc_m_00");
    }
    return true;
}

static bool waitKnown(uint32_t item, uint32_t pack, MKey& out, int maxMs = 8000) {
    for (int t = 0; t < maxMs/100; ++t) {
        if (buildKey(out, item, pack)) return true;
        if (t % 10 == 0 && !g_lookKey.empty()) requestAsset(g_lookKey);
        WAIT(100);
    }
    return false;
}

static bool waitLoaded(const MKey& k, int maxMs = 6000) {
    if (isResident(k)) return true;
    requestAsset(k);
    for (int t = 0; t < maxMs/100 && !isResident(k); ++t) WAIT(100);
    return isResident(k);
}

static BOOL wearOnPlayer(const MKey& k){
    auto p=playerNow();
    if(jasonGender(p)<0)return FALSE;
    __try{return vh::invoke<BOOL>(kNativeWear,p,k.lo(),uint64_t(k.hi()),TRUE);}__except(1){return FALSE;}
}

// ============================================================
// Outfit save / restore
// ============================================================
// Like Kerosene's MIT failsafe.cpp, use the game key builder for unkeyed clothing.
// Reconstructed keys belong to the backup only. They are not observed pack IDs.
static bool recoverKey(WornComp& w) {
    MKey key;
    if ((!w.resolvedPack || !buildKey(key,w.item,w.resolvedPack)) && !buildKey(key,w.item,0)) {
        // The shared Mascot/Chase shoes have an explicit non-base parent pack.
        const auto& shoes=kMascot[3];
        if (w.cat!=kCatShoes || w.item!=shoes.item || !buildKey(key,w.item,shoes.pack))
            return false;
    }
    memcpy(w.key,key.b,12);
    w.hasKey=true;
    return true;
}
static bool captureFailed(const char* reason) {
    writeLog(reason);
    if(g_api)g_api->notify(g_api->context,reason);
    return false;
}
// Read only clothing tokens in the Jason section of Kerosene's restore_point.ini.
// Never replay the body, character, inventory, or other parts of a restore point.
static int addStreetLayers(std::vector<WornComp>& saved,const char* tokens,int have){
    for(auto p=strchr(tokens,'=');p&&((have&3)!=3);p=strchr(p+1,'=')){
        WornComp w{};
        if(sscanf(p,"=%8x:%8x",&w.item,&w.cat)!=2||!w.item)continue;
        int layer=streetLayer(w.cat);
        if((layer==1||layer==2)&&!(have&layer)&&recoverKey(w)){
            saved.push_back(w);have|=layer;
        }
    }
    return have;
}
static void completeStreetOutfit(std::vector<WornComp>& saved){
    int have=0;
    for(auto& w:saved)have|=streetLayer(w.cat);
    if((have&3)!=3){
        if(!g_logDir[0])return;
        char path[600];
        snprintf(path,sizeof path,"%s..\\..\\restore_point.ini",g_logDir);
        FILE* f=fopen(path,"r");if(!f)return;
        char line[8192];
        while((have&3)!=3&&fgets(line,sizeof line,f)){
            if(strncmp(line,"jason_latest=",13)&&strncmp(line,"jason_golden=",13))continue;
            auto p=line;
            for(int i=0;i<5&&p;i++){p=strchr(p,'|');if(p)++p;}
            if(p)have=addStreetLayers(saved,p,have);
        }
        fclose(f);
        if((have&3)==3)writeLog("Take Off: filled missing street clothes from Kerosene's Jason restore point");
    }
    if((have&3)==3){
        // If Jason spawned in a suit, don't put the costume back over the clothes.
        for(auto it=saved.begin();it!=saved.end();){
            bool suit=false;
            for(auto set:{kMascot,kChase,kApex})for(int i=0;i<5;i++)suit|=it->item==set[i].item;
            if(suit)it=saved.erase(it);else ++it;
        }
    }
}
static bool saveOutfit() {
    if (g_outfitSaved) return true;
    static WornComp buf[kMaxComps];
    const auto player=playerNow();
    int n = readWorn(buf, kMaxComps);
    if (n <= 0 || jasonGender(player)<0) {
        return captureFailed("FURVERTS: Jason's outfit unavailable. Try again after loading.");
    }
    std::vector<WornComp> saved;
    char msg[160];
    int rebuilt=0;
    for (int i = 0; i < n; ++i) {
        auto& w=buf[i];
        const auto c=w.cat;
        if (!suitCategory(c)&&!streetLayer(c))continue;
        if (!w.hasKey) {
            if(!recoverKey(w)){
                snprintf(msg,sizeof msg,"FURVERTS: no restore key for %s %08X. Outfit unchanged.",catName(c)?catName(c):"clothing",w.item);
                return captureFailed(msg);
            }
            ++rebuilt;
            snprintf(msg,sizeof msg,"FURVERTS: rebuilt restore key %s %08X pack %08X (no embedded key)",
                     catName(c)?catName(c):"clothing",w.item,w.pack());
            writeLog(msg);
        }
        w.entry=0;
        saved.push_back(w);
    }
    completeStreetOutfit(saved);
    if(saved.empty())return captureFailed("FURVERTS: put on street clothes first so Take Off can restore them.");
    if(playerNow()!=player)return captureFailed("FURVERTS: player changed during capture");
    g_savedOutfit.swap(saved);
    g_outfitSaved = true;
    snprintf(msg,sizeof msg,"FURVERTS: saved %d affected pieces from %d components (%d rebuilt)",
             int(g_savedOutfit.size()),n,rebuilt);
    writeLog(msg);
    return true;
}

static bool restoreOutfit() {
    Entity player = playerNow();
    if(jasonGender(player)<0)return false;
    if(g_savedOutfit.empty())return captureFailed("FURVERTS: no street clothes saved. Use Kerosene Restore Jason.");
    for(const auto& w:g_savedOutfit){
        MKey k;memcpy(k.b,w.key,12);
        if(!w.hasKey||!waitLoaded(k)||player!=playerNow())return false;
    }
    // Clothes first, bottoms before the rest, and only then the suit off, so he is never undressed.
    int applied = 0;
    for(int pass=0;pass<2;pass++)for(const auto& w:g_savedOutfit){
        if((streetLayer(w.cat)==2)!=(pass==0))continue;
        MKey k;memcpy(k.b,w.key,12);
        if(player!=playerNow()||!isResident(k))return false;
        if (wearOnPlayer(k)) ++applied;
        WAIT(0);
    }
    stripFursuitCategories(player,&g_savedOutfit);
    // Dropping the suit can take a piece with it. Look, and put back what is missing.
    for(int round=0;round<3;round++){
        WAIT(150);
        if(player!=playerNow())return false;
        static WornComp now[kMaxComps];
        int n=readWorn(now,kMaxComps,true,true),missing=0;
        if(n<0)break;
        for(const auto& w:g_savedOutfit){
            bool on=false;
            for(int j=0;j<n;j++)on|=now[j].item==w.item;
            if(on)continue;
            missing++;
            MKey k;memcpy(k.b,w.key,12);
            if(isResident(k))wearOnPlayer(k);
            char line[96];snprintf(line,sizeof line,"furry: restoreOutfit: %s %08X was missing, put on again",catName(w.cat)?catName(w.cat):"piece",w.item);
            writeLog(line);
        }
        if(!missing)break;
    }
    char msg[80]; snprintf(msg, sizeof msg, "furry: restoreOutfit: %d/%d back on", applied, (int)g_savedOutfit.size());
    writeLog(msg);return applied==(int)g_savedOutfit.size();
}

// ============================================================
#include "studio.h"

// ============================================================
// Menu callbacks
// ============================================================
static void onEffectsOff(void*, const KeroEventV1*){
    stopStudio();
}

// ============================================================
// Tick + keyboard
// ============================================================
static void onTick(void*, double dt) {
    studioTick();
    policeTick();
    screen::tick(dt);
#ifndef FURRY_SIM
    cam::tick(dt, screen::shot());
#endif
}

// ============================================================
// Addon entry points
// ============================================================
extern "C" {

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = KEROSENE_ADDON_ABI_MINOR;
    snprintf(out->id,      sizeof out->id,      "furverts");
    snprintf(out->name,    sizeof out->name,    "FURVERTS");
    snprintf(out->version, sizeof out->version, "1.2.1");
    return KEROSENE_OK;
}

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (!api || api->abi_major != KEROSENE_ADDON_ABI_MAJOR || api->abi_minor<1 || !KEROSENE_API_HAS(api, add_header)) return KEROSENE_UNSUPPORTED_ABI;
    g_logDir[0]=0;
    g_api = api;
    void* c = api->context;
    if (setup::oldCopy) { // running both would dress him twice
        api->add_action(c, api->menu_create(c, "FURVERTS"), "Delete the old Furry.asi",
            "An older version is still in VODKA's plugins folder. Close the game, delete Furry.asi there, and start again. Your looks are kept.",
            [](void*){}, nullptr);
        api->notify(c, "FURVERTS: delete the old Furry.asi from the plugins folder, then restart.");
        return KEROSENE_OK;
    }

    if (KEROSENE_API_HAS(api, get_data_dir))
        api->get_data_dir(c, g_logDir, sizeof g_logDir);

    initGameFuncs();
    screen::init(api);

    {
        char msg[200];
        snprintf(msg, sizeof msg,
                 "FURVERTS 1.2.1: game=%u (%s); Kerosene %u.%u.%u (ABI %u.%u)",
                 getGameVersion(), g_ready ? "ready" : "WRONG BUILD",
                 api->kerosene_major, api->kerosene_minor, api->kerosene_patch,
                 api->abi_major, api->abi_minor);
        writeLog(msg);
        writeLog(faceLive::ownLimit?"Live face: asked VODKA to keep no old textures":
            faceLive::smallCache()?"Live face: the launcher keeps few old textures":"Live face: VODKA keeps old textures, face colours need a restart");
        if(!g_ready)api->log(c, KEROSENE_LOG_WARNING, msg); // wrong game version
    }

    if(g_ready)setup::start(g_logDir);

    // Build menu
    const KeroMenu page = api->menu_create(c, "FURVERTS");

    studioMenu(api,c,page);
    // --- Events ---
    if (KEROSENE_API_HAS(api, subscribe))
        api->subscribe(c, KEROSENE_EVENT_EFFECTS_OFF, onEffectsOff, nullptr);
    if (KEROSENE_API_HAS(api, register_tick))
        api->register_tick(c, onTick, nullptr);


    return KEROSENE_OK;
}

KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) {
    if (g_api && KEROSENE_API_HAS(g_api, register_tick))
        g_api->register_tick(g_api->context, nullptr, nullptr);

    if(!setup::oldCopy){screen::shutdown();shutdownStudio();}

    writeLog("furry: addon shutdown");
    g_savedOutfit.clear();
    g_outfitSaved = false;
    g_api = nullptr;
}

} // extern "C"

// VISE loads FURVERTS.asi as a plugin too. Its only use is drawing the editor on VISE's
// DX12 overlay, which works where Kerosene's widget overlay is not created. Always OK,
// so VISE keeps the module (and with it the Kerosene addon) loaded.
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    static const char name[] = "FURVERTS", version[] = "1.2.1", author[] = "ImWeeabooTrash";
    if (info) {
        info->size = sizeof *info;
        info->abi_major = VISE_ABI_MAJOR;
        info->abi_minor = 4;
        info->name = {name, sizeof name - 1};
        info->version = {version, sizeof version - 1};
        info->author = {author, sizeof author - 1};
    }
    bool ok = false;
#ifndef FURRY_SIM
    __try {
        setup::beforeFaces();
        if (!faceLive::ownLimit && !setup::oldCopy && faceLive::hostFolder[0]) faceLive::ownLimit = faceLive::askSmallCache(faceLive::hostFolder);
    } __except (1) {}
#endif
    __try { ok = screen::viseInit(host); } __except (1) { ok = false; }
    (void)ok;
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    screen::viseShutdown(host);
}
