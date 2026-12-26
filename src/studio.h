#pragma once
// Fixed-size, versioned settings. No addresses, game keys or raw definitions on disk.
// locked: bit 0 = lock on outfit change. Bits 1-4 (head only) = head style + 1, 0 = the source's
// usual pack.
struct Part {
    uint8_t source,locked,palette,rows[3];
};
static bool isLocked(const Part& p){return p.locked&1;}
static int styleCode(const Part& p){return p.locked>>1&15;}
static int headStyle(int i,const Part& p){
    int c=styleCode(p);
    return c?c-1:defaultHeadStyle(i,p.source);
}
static void setHeadStyle(int i,Part& p,int s){
    int code=s==defaultHeadStyle(i,p.source)?0:s+1;
    p.locked=uint8_t((p.locked&1)|code<<1);
}
struct Suit { Part parts[5]; };
static_assert(sizeof(Suit)==30);
// Mascot, Chase and Apex are the game's painted suits. The tintable heads are the same Fox and Cat
// meshes with palette maps (global-kit masks 7 and 9), so all three colour slots recolour them live.
static const char* const sources[]={"Mascot","Chase","Mascot","Mascot","Mascot"};
static const char* const parts[]={"Body","Head","Handpaws","Footpaws","Tail"};
static const char* const regions[5][3]={
    {"Main fur","Arms and legs","Belly"},{"Whole-head tint","Second tint","Third tint"},
    {"Glove fur","Palm pads","Fingertips"},{"Foot fur","Toe pads","Soles"},
    {"Tail fur","Tail stripe","Third tint"}};
// Keep index 2 readable for pre-0.6.2 presets. FCEF23E3 disables tint.
static constexpr uint32_t palettes[]={0,kSuitPalette,kSuitPalette,0x385e3f0d,0xa7c8d8e0,0x05317603};
static const char* const paletteNames[]={"Original","Suit 1A5E6FBF","Legacy head (Suit)","Tail 385E3F0D","Generic clean","VStation generic"};
// Named selections use decimal garment_vibrant rows. Keep the raw sliders
// available for every row and preserve existing slots byte for byte.
static constexpr uint8_t swatches[]={0,2,6,8,233,49,57,42,85,89,96,101,112,115,128,144,154,172,182,198,255};
static const char* const swatchNames[]={
    "Custom","Black","Grey","White","Cream","Sand","Brown","Fox orange","Gold",
    "Red","Dark red","Pink","Berry","Lilac","Purple","Indigo","Blue","Sky blue",
    "Teal","Green","Lime","Off"};
static_assert(_countof(swatchNames)==_countof(swatches)+1);
static_assert(_countof(swatchNames)<=KEROSENE_MAX_OPTIONS);
static int swatchIndex(int i,const Part& p,int j){
    if((p.palette?palettes[p.palette]:stockFor(i,p.source).palette)==kSuitPalette)
        for(int k=0;k<int(_countof(swatches));k++)if(p.rows[j]==swatches[k])return k+1;
    return 0;
}
// Slots whose colour map has no matching channel change nothing (FURSUIT-COLOURS.md section 9):
// the Apex body has no red channel and the Mascot and Chase tail maps have no blue channel.
static bool zoneUsed(int i,int source,int j){
    if(i==1)return j==0; // the second and third head tints change nothing on Jason
    if(i==0 && source==2 && j==1)return false;
    if(i==4 && source<2 && j==2)return false;
    return j>=0 && j<3;
}
static const char* zoneLabel(int i,int source,int j){
    static const char* const fox[]={"Main fur","Cheeks and jaw","Brow markings"};
    static const char* const cat[]={"Main fur","Extra tint 1 (untested)","Extra tint 2 (untested)"};
    static const char* const chase[]={"Main fur","Belly and markings","Arms and legs"};
    if(i==0 && source==1)return chase[j];
    if(i==4 && source==2 && j>0)return j==1?"Accent 1":"Accent 2";
    if(i==1 && source>=3)return (source==3?fox:cat)[j];
    return regions[i][j];
}
static void resetPart(Part& p,int i){
    p.palette=0;
    auto stock=stockFor(i,p.source);
    memcpy(p.rows,stock.row,3);
}
static Suit basic(int source){
    Suit s{};
    for(int i=0;i<5;i++){s.parts[i].source=uint8_t(source);resetPart(s.parts[i],i);}
    return s;
}
static Piece wornPiece(int i,const Part& p){
    Piece w=piece(i,p.source);
    int c=styleCode(p);
    if(c && c<=headStyleCount(i,p.source))w.pack=kHeadStyles[c-1];
    return w;
}
static Colour selected(int i,Part p){
    auto c=stockFor(i,p.source);
    if(p.palette)c.palette=palettes[p.palette];
    memcpy(c.row,p.rows,3);return c;
}
static bool custom(int i,Part p){
    auto c=selected(i,p);
    auto original=stockFor(i,p.source);
    return memcmp(&c,&original,7)!=0;
}
static bool validSuit(const Suit& s){
    for(int i=0;i<5;i++){
        const auto& p=s.parts[i];
        if(!validSource(i,p.source) || p.locked>31 || styleCode(p)>headStyleCount(i,p.source) ||
           p.palette>=_countof(palettes))return false;
    }
    return true;
}
#include "regions/paint.h"
struct OutfitName{char text[21]{};};
static OutfitName names[4],queuedName;
static unsigned savedSlots=0;
static bool slotIO(int slot,Suit& suit,bool save,furpack::Plan* extras=nullptr,OutfitName* name=nullptr){
    if(!g_logDir[0] || slot<0 || slot>=4)return false;
    char path[600],tmp[610];
    snprintf(path,sizeof path,"%swardrobe-%d.fur",g_logDir,slot+1);
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    constexpr size_t v2=36+sizeof(furpack::Plan);
    uint8_t data[v2+sizeof(OutfitName)]={'F','U','R',1};
    size_t length=extras?(name?sizeof data:v2):36;
    FILE* f=nullptr;
    if(save){
        if(!validSuit(suit))return false;
        memcpy(data+4,&suit,sizeof suit);
        if(extras){
            if(!furpack::valid(*extras))return false;
            data[3]=2;memcpy(data+34,extras,sizeof *extras);
            if(name){data[3]=3;memcpy(data+v2-2,name,sizeof *name);}
        }
    }else{
        f=fopen(path,"rb");if(!f)return false;
        length=fread(data,1,sizeof data,f);
        bool ok=!ferror(f) && fgetc(f)==EOF;
        fclose(f);
        if(!ok || memcmp(data,"FUR",3) ||
           !((length==36 && data[3]==1)||(length==v2 && data[3]==2)||(length==sizeof data && data[3]==3)))return false;
    }
    OutfitName label{};
    if(data[3]==3){
        memcpy(&label,data+v2-2,sizeof label);
        if(label.text[20])return false;
        for(char c:label.text)if(c&&(c<32||c>126))return false;
    }
    uint16_t check=0;
    for(size_t i=0;i<length-2;i++)check=uint16_t(check*31+data[i]);
    if(!save){
        if(memcmp(data+length-2,&check,2))return false;
        furpack::Plan plan{};
        if(data[3]>=2)memcpy(&plan,data+34,sizeof plan);
        Suit s;memcpy(&s,data+4,sizeof s);
        if(!validSuit(s)||!furpack::valid(plan))return false;
        if(extras)*extras=plan;
        if(name)*name=label;
        suit=s;return true;
    }
    memcpy(data+length-2,&check,2);
    f=fopen(tmp,"wb");if(!f)return false;
    bool ok=fwrite(data,1,length,f)==length;
    return fclose(f)==0 && ok && MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
static Suit draft=basic(0),applied=basic(0);
// Colour editing and live preview are always on in game. The flags stay for the offline checks.
static bool enabled=true,preview=true,busy=false,stopping=false,active=false,refresh=false;
static bool autoRecovery=true,recoveryPaused=false;
static Entity owner{};
static unsigned pending=0;
static ULONGLONG due=0,nextCheck=0;
static int slot=0;
static void note(const char* s){ // every alert starts with the name
    char named[200];
    snprintf(named,sizeof named,"%s%s",strncmp(s,"FURVERTS",8)?"FURVERTS: ":"",s);
    writeLog(s);if(g_api)g_api->notify(g_api->context,named);
}
#include "regions/menu.h"
#include "regions/live.h"
#include "setup.h"
#include "regions/face.h"
#include "look.h"
static bool studioBusy(){return busy||active||stopping||pending||g_outfitSaved;}
static void schedule(unsigned mask){
    if(stopping)return;
    pending|=active?mask:31u;due=GetTickCount64()+300;
}
static void change(void* context,int32_t v){
    int code=int(intptr_t(context)),i=code/6,j=code%6;
    if(code<0 || i>=5 || v<0 || v>255 || (!j && !validSource(i,v)) ||
       (j==2 && unsigned(v)>=_countof(palettes)))return;
    auto& p=draft.parts[i];
    if(j==0){swapSource(i,v);refresh=true;}
    if(j==1){
        p.locked=uint8_t((p.locked&~1)|(v!=0));
        applied.parts[i].locked=uint8_t((applied.parts[i].locked&~1)|(p.locked&1));
        refresh=true;return;
    }
    if(j==2)p.palette=uint8_t(v);
    if(j>=3)p.rows[j-3]=uint8_t(v);
    refresh=true;
    if(preview && enabled)schedule(1u<<i);
}
static void pickColour(void* context,int32_t v){
    int code=int(intptr_t(context));
    refresh=true;
    if(code<0 || code>=15 || v<0 || unsigned(v)>_countof(swatches))return;
    auto& p=draft.parts[code/3];
    // Skip the custom readout when wrapping around the ends of the list.
    if(!v)v=swatchIndex(code/3,p,code%3)==1?int(_countof(swatches)):1;
    p.palette=1;p.rows[code%3]=swatches[v-1];
    if(preview && enabled)schedule(1u<<(code/3));
}
static void dye(Part& p,uint8_t main,uint8_t second,uint8_t third){
    p.palette=1;p.rows[0]=main;p.rows[1]=second;p.rows[2]=third;
}
static void tryFur(void* user){
    if(!enabled){g_api->notify(g_api->context,"FURVERTS: colour editing is off");return;}
    int action=int(intptr_t(user));
    auto& h=draft.parts[1];auto& b=draft.parts[0];
    if(action==0){
        // The Mascot body displays black limbs and white belly with 0 / 6.
        if(!b.source)dye(b,57,0,6);else dye(b,57,6,0);
        schedule(1);
    }else{
        if(action==1 || action==2){
            h.source=uint8_t(action+2);
            if(action==1)dye(h,57,6,0);else dye(h,233,232,6);
        }else if(action==3){
            if(h.source<3)h.source=h.source==2?4:3;
            dye(h,85,154,198);
        }else{
            if(h.source<3)h.source=h.source==2?4:3;
            h.palette=b.palette?b.palette:1;
            h.rows[0]=b.rows[0];
            h.rows[1]=b.rows[b.source?1:2];h.rows[2]=b.rows[b.source?2:1];
            if(action==5){
                auto& tail=draft.parts[4];
                tail.palette=h.palette;memcpy(tail.rows,h.rows,3);
            }
        }
        schedule(action==5?0x13u:2u);
    }
    refresh=true;
}
static bool sameJason(){return owner.valid()&&playerNow()==owner&&jasonGender(owner)>=0;}
// Some worn entries have no embedded key. In that case confirm item + category
// after a successful wear, without treating an inferred default as an observed pack.
static WornComp* findWorn(WornComp* list,int n,int i,const Piece& p){
    WornComp* unkeyed=nullptr;
    bool otherPack=false;
    for(int j=0;j<n;j++){
        auto& w=list[j];
        if(w.item!=p.item || w.cat!=identity[0][i].category)continue;
        if(!w.hasKey)unkeyed=&w;
        else if(w.pack()==p.pack)return &w;
        else otherPack=true;
    }
    return otherPack?nullptr:unkeyed;
}
// The last suit taken off this session. Putting its head back on (the same loadout button) wears all of it again.
static Suit lastSuit{};
static bool canReturn=false,headAway=false;
static void resetTakeOff();
static void requestRestore(){
    resetTakeOff();
    if(active){lastSuit=applied;canReturn=true;headAway=false;}
    pending=0;nextCheck=0;stopping=true;recoveryPaused=false;refresh=true;
    for(auto& p:applied.parts)p.locked&=~1;
    for(auto& p:draft.parts)p.locked&=~1;
}
static void KEROSENE_CALL setAutoRecovery(void*,int32_t value){
    autoRecovery=value!=0;
    if(autoRecovery&&recoveryPaused)requestRestore();
}
static void stopStudio(){
    requestRestore();
}
static void startSuit(int idx){
    if(busy||stopping)return;
    for(int i=0;i<5;i++)swapSource(i,idx==3?0:idx);
    refresh=true;schedule(31);
}
static void removeItem(const Entity& ped,uint32_t item){
    __try{vh::invoke<void>(kNativeRemove,ped,item);}__except(EXCEPTION_EXECUTE_HANDLER){}
}
// Taking a piece off also takes it out of the wardrobe outfit that is active in the game (seen live, 1794606036).
// So while the suit is on, the game's own unsaved outfit is the active one, and his is made active again after.
static constexpr uint32_t kJasonId=0x072B3FF4,kUnsavedOutfit=0x9D26590D;
static uint32_t hisOutfit=0;
#ifdef FURRY_SIM
static uint32_t simOutfit=0;static bool simOutfitStuck=false;
#endif
static uint32_t activeOutfit(){
#ifdef FURRY_SIM
    return simOutfit;
#else
    __try{return vh::invoke<uint32_t>(0x191BF9A5317725A0ull,kJasonId,FALSE);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
#endif
}
static bool activateOutfit(uint32_t outfit){
#ifdef FURRY_SIM
    if(!simOutfitStuck)simOutfit=outfit;
#else
    __try{vh::invoke<void>(0xD6F4C201E1AFE58Eull,kJasonId,outfit,FALSE);}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
#endif
    return activeOutfit()==outfit;
}
static bool parkOutfit(){
    if(!ready()||!sameJason())return false;
    const auto now=activeOutfit();
    if(!now||now==kUnsavedOutfit)return true; // no wardrobe outfit to protect
    if(!activateOutfit(kUnsavedOutfit)){writeLog("Wardrobe: could not set his saved outfit aside");return false;}
    hisOutfit=now;
    char line[96];snprintf(line,sizeof line,"Wardrobe: saved outfit %08X set aside while the suit is on",now);
    writeLog(line);
    return true;
}
static void unparkOutfit(){
    if(!hisOutfit)return;
    WAIT(600); // let the game finish with the pieces that just changed
    if(!ready()||!sameJason())return;
    const auto his=hisOutfit;hisOutfit=0;
    if(activeOutfit()!=kUnsavedOutfit)return; // he picked another outfit, or a save was loaded
    writeLog(activateOutfit(his)?"Wardrobe: his saved outfit is active again":"Wardrobe: his saved outfit did not become active again");
}
static WornComp* currentPiece(int i,const Piece& p){
    static WornComp seen[kMaxComps];
    int n=readWorn(seen,kMaxComps);
    return findWorn(seen,n,i,p);
}
// Plain boxers for the moment the suit body has to come off and on again. Never waits for them:
// they are requested when a wear starts and skipped if not loaded.
static constexpr Piece kBoxers={0x4BBE8720,0x44E21C90,"Boxers"};
static bool boxersReady(MKey& k){
    if(!buildKey(k,kBoxers.item,kBoxers.pack))return false;
    if(isResident(k))return true;
    requestAsset(k);return false;
}
static bool wornNow(uint32_t item,uint32_t cat=0){
    static WornComp list[kMaxComps];
    int n=readWorn(list,kMaxComps);
    for(int j=0;j<n;j++)if(item?list[j].item==item:list[j].cat==cat)return true;
    return false;
}
struct EquipDiagnostic {
    const char* stage="unknown";
    MKey key{};
    int wornCount=-2;
    uint32_t observedItem=0,observedPack=0;
    int observedHasKey=-1;
};
static bool equipFailed(int i,const Part& part,const Piece& p,bool force,const EquipDiagnostic& d){
    char msg[400];
    snprintf(msg,sizeof msg,
        "Wear failed: part=%s stage=%s item=%08X pack=%08X key=%08X/%08X/%08X custom=%d force=%d enabled=%d stopping=%d kit=%d ready=%d builder=%d game=%u wornCount=%d observedItem=%08X observedPack=%08X observedHasKey=%d",
        p.label,d.stage,p.item,p.pack,word(d.key.b),word(d.key.b+4),word(d.key.b+8),
        int(custom(i,part)),int(force),int(enabled),int(stopping),int(!g_lookKey.empty()),
        int(ready()),int(g_buildKey!=nullptr),getGameVersion(),d.wornCount,d.observedItem,d.observedPack,d.observedHasKey);
    if(g_api && KEROSENE_API_HAS(g_api,log) && g_api->log)
        g_api->log(g_api->context,KEROSENE_LOG_WARNING,msg);
    writeLog(msg);
    return false;
}
static WornComp* rewear(int i,const Piece& p,const MKey& k,bool tinted,EquipDiagnostic& d){
    if(!sameJason()){d.stage="player changed before removal";return nullptr;}
    if(stopping){d.stage="stopped before removal";return nullptr;}
    struct Boxers{ // off again on every way out, if the suit body did not already replace them
        bool on=false;
        ~Boxers(){
            if(!on||!sameJason()||!wornNow(0,kCatCostume)||!wornNow(kBoxers.item))return;
            removeItem(owner,kBoxers.item);
        }
    } boxers;
    MKey under;
    const bool bare=i==0&&wornNow(0,kCatCostume)&&boxersReady(under);
    stripCategory(owner,identity[0][i].category);
    if(bare)boxers.on=wearOnPlayer(under)!=FALSE;
    // Let the removal reach the renderer before wearing the same key.
    WAIT(80);
    if(!sameJason()){d.stage="player changed after removal";return nullptr;}
    if(stopping){d.stage="stopped after removal";return nullptr;}
    if(!wearOnPlayer(k)){d.stage="wear call failed or faulted";return nullptr;}
    for(int t=0;t<20;t++){
        WAIT(tinted && !t?250:100);
        if(!sameJason()){d.stage="player changed while confirming wear";return nullptr;}
        if(stopping){d.stage="stopped while confirming wear";return nullptr;}
        if(auto* w=currentPiece(i,p))return w;
    }
    d.stage="worn piece not confirmed after 20 polls";
    static WornComp seen[kMaxComps];
    d.wornCount=readWorn(seen,kMaxComps);
    for(int j=0;j<d.wornCount;j++)if(seen[j].cat==identity[0][i].category){
        d.observedItem=seen[j].item;d.observedPack=seen[j].pack();d.observedHasKey=int(seen[j].hasKey);break;
    }
    return nullptr;
}
// force: the part's strands changed in memory, so wear it again even when it is already on.
static bool equip(int i,Part& part,bool& colourSkipped,bool force=false){
    const auto p=wornPiece(i,part);
    EquipDiagnostic diagnostic;
    // The player may have spawned in this exact costume. Never stream,
    // strip or queue a second wear for a matching unchanged stock piece.
    if(!force&&!custom(i,part)&&!backups[i].active&&!stopping&&sameJason()){
        auto* w=currentPiece(i,p);
        if(w && w->pack()==p.pack)return true;
    }
    auto& k=diagnostic.key;
    if(!waitKnown(p.item,p.pack,k,3000)){diagnostic.stage="key unresolved after 3000ms";return equipFailed(i,part,p,force,diagnostic);}
    if(!waitLoaded(k,5000)){diagnostic.stage="asset not resident after 5000ms";return equipFailed(i,part,p,force,diagnostic);}
    if(!sameJason()){diagnostic.stage="player changed after streaming";return equipFailed(i,part,p,force,diagnostic);}
    if(stopping){diagnostic.stage="stopped after streaming";return equipFailed(i,part,p,force,diagnostic);}
    if(!undoColour(i)){diagnostic.stage="previous colour restore failed";return equipFailed(i,part,p,force,diagnostic);}
    if(!custom(i,part)){
        if(rewear(i,p,k,false,diagnostic))return true;
        return equipFailed(i,part,p,force,diagnostic);
    }
    if(!enabled){diagnostic.stage="colour editing disabled";return equipFailed(i,part,p,force,diagnostic);}
    // A preset can change source and colour together. Resolve the new item
    // on Jason first so we never edit the outgoing component's material.
    auto* worn=currentPiece(i,p);
    if(!worn)worn=rewear(i,p,k,false,diagnostic);
    for(int attempt=0;worn && attempt<2;attempt++){
        if(!enabled){diagnostic.stage="colour editing disabled during tint";return equipFailed(i,part,p,force,diagnostic);}
        if(stopping){diagnostic.stage="stopped during tint";return equipFailed(i,part,p,force,diagnostic);}
        if(!sameJason()){diagnostic.stage="player changed during tint";return equipFailed(i,part,p,force,diagnostic);}
        if(!tint(i,part.source,*worn,selected(i,part))){
            char msg[128];
            snprintf(msg,sizeof msg,"Tint refused for %08X. Could not validate writable worn material.",p.item);
            writeLog(msg);break;
        }
        worn=rewear(i,p,k,true,diagnostic);
        if(worn && colourStillApplied(i,*worn)){
            traceColour(backups[i].material,backups[i].custom,"verified on worn material");
            return true;
        }
        if(!undoColour(i)){diagnostic.stage="tint restore failed";return equipFailed(i,part,p,force,diagnostic);}
        if(worn && !attempt)writeLog("Tint cache changed on wear. Retrying on current material.");
    }
    if(!worn)return equipFailed(i,part,p,force,diagnostic);
    if(stopping){diagnostic.stage="stopped after tint";return equipFailed(i,part,p,force,diagnostic);}
    if(!enabled){diagnostic.stage="colour editing disabled after tint";return equipFailed(i,part,p,force,diagnostic);}
    if(!sameJason()){diagnostic.stage="player changed after tint";return equipFailed(i,part,p,force,diagnostic);}
    // Keep the working suit if a material cannot be edited. Retain the
    // user's draft, but do not let the lock retry an unsupported tint.
    resetPart(part,i);
    colourSkipped=true;
    if(rewear(i,p,k,false,diagnostic))return true;
    return equipFailed(i,part,p,force,diagnostic);
}
// Run only in the wardrobe job. Changing expression alone keeps the same diffuse.
// Briefly wear a palette head so the game can drop the painted head's streamed levels.
// Always return through equip() with the user's actual expression, tint and lock.
static bool refreshFace(const Part& head,const furpack::Plan& plan){
    int h=head.source;
    if(!enabled||stopping||!faceLive::different(h,plan))return false;
    bool switched=false;
    try{
        furpack::Bytes pixels;
        if(!faceLive::prepare(h,plan,pixels))throw "Live face: check VISE build and launch pack";
        if(stopping||!enabled||!sameJason()||!ready())return false;
        if((pending&2)&&(draft.parts[1].source!=h||memcmp(plan.face[h],furpack::design.face[h],14)))return false;
        static WornComp worn[kMaxComps];
        int n=readWorn(worn,kMaxComps);
        bool same=false;
        for(int j=0;j<n;j++)same|=worn[j].item==piece(1,h).item;
        if(same){
            Part temp{};temp.source=h==2?4:3;resetPart(temp,1);
            bool skipped=false;
            switched=true;
            if(!equip(1,temp,skipped,true))throw "Live face: temporary head unavailable";
            WAIT(600);
        }
        if(stopping||!enabled||!sameJason()||!ready())return switched;
        if((pending&2)&&(draft.parts[1].source!=h||memcmp(plan.face[h],furpack::design.face[h],14)))return switched;
        if(!faceLive::commit(h,plan,pixels))throw "Live face: changed or unavailable VISE pixels";
        return true;
    }catch(const char* why){writeLog(why);}
    catch(...){writeLog("Live face: template or pack error");}
    if(!faceLive::warned[h]&&!stopping){
        faceLive::warned[h]=true;
        note(furpack::faceAtLaunch[h]==furpack::Digest{}?
            "FURVERTS: restart VODKA once to load this head's face paint.":
            "Face preview unavailable. Check that VISE is running.");
    }
    return switched;
}
// After the painted head is back on: did VODKA read the texture again? If not, stay away longer once.
// Only worth waiting for when VODKA is not keeping old textures.
static bool headEdited(int h,const furpack::Plan& plan){
    return stopping||!enabled||!sameJason()||
        ((pending&2)&&(draft.parts[1].source!=h||memcmp(plan.face[h],furpack::design.face[h],14)));
}
static bool faceRead(int h,int before,const furpack::Plan& plan){
    for(int t=0;t<8;t++){
        WAIT(250);
        int now=-1;
        if(headEdited(h,plan))return true;
        if(faceLive::locate(h,&now)&&now>before)return true;
    }
    return false;
}
static void confirmFace(Part& head,const furpack::Plan& plan){
    const int h=head.source,before=faceLive::initialReads;
    if(faceLive::tracked!=h||!faceLive::smallCache()||before<0)return;
    if(faceRead(h,before,plan))return;
    bool skipped=false;
    Part temp{};temp.source=h==2?4:3;resetPart(temp,1);
    writeLog("Live face: no fresh read, trying a longer head swap");
    if(equip(1,temp,skipped,true))for(int t=0;t<12&&!headEdited(h,plan);t++)WAIT(250);
    if(stopping)return;
    if(!equip(1,head,skipped,true)){writeLog("Live face: head did not return, will retry");pending|=2;return;}
    if(!faceRead(h,before,plan)){faceLive::stale=true;refresh=true;writeLog("Live face: still no fresh read. The game kept the texture loaded.");}
}
// Seated check follows Kerosene's game.cpp (MIT). The current vehicle alone
// can still be the last car after exit. Door count is the cabin heuristic.
static bool cabin=false;
#ifdef FURRY_SIM
static bool simulatedCabin=false;
#endif
static bool inCabin(){
    if(!ready())return cabin;
#ifdef FURRY_SIM
    return simulatedCabin;
#else
    __try{
        if(!vh::invoke<BOOL>(0xE2DA35F466854298ull,owner,FALSE,FALSE,FALSE))return false;
        if(vh::invoke<BOOL>(0x94C74948338D2A83ull,owner))return false;
        Entity v=vh::invoke<Entity>(0xE5D157829F6B52FEull,owner,FALSE);
        if(!v.valid())return cabin;
        auto model=vh::invoke<uint32_t>(0x6DEF2C9A2589560Cull,v);
        if(vh::invoke<BOOL>(0xA48BC4EA86630383ull,model)||vh::invoke<BOOL>(0x3E120E8B03F73707ull,model))return false;
        return vh::invoke<int>(0x187C68171888220Cull,v)>0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return cabin;}
#endif
}
static bool hideTail(){
    if(!ready()||!sameJason()||!undoColour(4))return false;
    for(int s=0;s<2;s++){
        auto& tail=piece(4,s);
        if(!currentPiece(4,tail))continue;
        __try{vh::invoke<void>(kNativeRemove,owner,tail.item);}
        __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    return true;
}
// The game shows a suit head as a Novelty Mask in the items loadout, with its own Take Off (X). When only
// the head has gone that way, the whole suit comes off. Two checks in a row, and never when another
// mask took its place or the body went too (a cutscene or respawn dresses Jason from scratch).
static bool headSeen=false;
static int headGone=0;
static bool headTakenOff(const Suit& suit,const WornComp* list,int n){
    if(n<=0)return false; // unreadable: keep what is known
    bool head=false,mask=false,body=false;
    for(int j=0;j<n;j++){
        const auto& w=list[j];
        if(w.cat==identity[0][1].category){mask=true;head|=w.item==piece(1,suit.parts[1].source).item;}
        body|=w.item==piece(0,suit.parts[0].source).item;
    }
    if(head)headSeen=true;
    if(mask||!body||!headSeen){headGone=0;return false;}
    return ++headGone>=2;
}
// Wearing the suit body makes the game drop the street clothes, but its loadout can dress Jason again on
// top of the suit. Take those same pieces off again. They are in the saved outfit, so Take Off returns them.
static int undressed=0;
static void clearStreetClothes(const Suit& suit){
    static WornComp worn[kMaxComps];
    if(!g_outfitSaved||stopping||undressed>=20||!sameJason())return;
    int n=readWorn(worn,kMaxComps,true,true);
    bool body=false;
    for(int j=0;j<n;j++)body|=worn[j].item==piece(0,suit.parts[0].source).item;
    if(!body)return; // the game dressed him from scratch: those are his clothes now
    int removed=0;
    for(int j=0;j<n;j++){
        const auto& w=worn[j];
        if(suitCategory(w.cat)||!streetLayer(w.cat))continue;
        bool his=false;
        for(const auto& old:g_savedOutfit)his|=old.item==w.item&&old.cat==w.cat;
        if(!his)continue;
        if(!parkOutfit())return;
        __try{vh::invoke<void>(kNativeRemove,owner,w.item);removed++;}
        __except(EXCEPTION_EXECUTE_HANDLER){return;}
    }
    if(!removed)return;
    undressed++; // give up if the game insists
    char line[96];snprintf(line,sizeof line,"Suit: took %d street piece(s) off from under it",removed);
    writeLog(line);
    if(undressed==20)writeLog("Suit: the game keeps dressing him, leaving the clothes on");
}
#include "redress.h"
#include "hair.h"
// True when the last suit's head went back on by itself. The lone head comes off first, so it is never
// saved as part of the street clothes; the normal wear then puts the whole suit on.
static bool headPutBack(WornComp* list){
    const auto headCategory=identity[0][1].category;
    int n=readWorn(list,kMaxComps,true);
    if(n<0)return false;
    bool head=false,mask=false,body=false;
    for(int j=0;j<n;j++){
        const auto& w=list[j];
        if(w.cat==headCategory){mask=true;head|=w.item==piece(1,lastSuit.parts[1].source).item;}
        body|=w.item==piece(0,lastSuit.parts[0].source).item;
    }
    if(!mask)headAway=true;
    if(!headAway||!head||body)return false;
    headAway=false; // one try each time the head goes on
    if(!enabled)for(int i=0;i<5;i++)if(custom(i,lastSuit.parts[i])){
        note("Turn on Colour editing to wear this suit's colours");return false;
    }
    stripCategory(owner,headCategory);
    for(int t=0;t<10;t++){
        WAIT(100);
        if(!sameJason()||stopping||pending)return false;
        n=readWorn(list,kMaxComps,true);
        mask=n<0;
        for(int j=0;j<n;j++)mask|=list[j].cat==headCategory;
        if(!mask)return true;
    }
    writeLog("Loadout: the lone head did not come off, suit not worn");
    return false;
}
// A Take Off that could not finish: he was Lucia, or a save was loaded and Jason is a new ped. Tried again quietly.
static int leftTries=0;static bool leftTold=false;
static void resetTakeOff(){leftTries=0;leftTold=false;}
static bool suitOn(){
    static WornComp worn[kMaxComps];
    int n=readWorn(worn,kMaxComps,true);
    for(int j=0;j<n;j++)for(int i=0;i<2;i++)for(int s=0;s<2;s++)if(worn[j].item==piece(i,s).item)return true;
    return n<=0; // unreadable: do not call it gone
}
static void takeOffLater(const char* why){
    if(!leftTold&&playerNow().valid()){leftTold=true;note(why);}
    active=stopping=false;nextCheck=GetTickCount64()+3000;busy=false;
}
static void studioWorker(void*){
    static WornComp seen[kMaxComps];
    if(stopping){
        cabin=headSeen=false;headGone=0;
        faceLive::restore();
        furlive::restore();
        if(!undoAll()){note("FURVERTS: can't restore yet, trying again");nextCheck=GetTickCount64()+3000;busy=false;return;}
        if(g_outfitSaved){
            bool dressed=false;
            if(!sameJason()){
                const auto now=playerNow();
                if(jasonGender(now)<0){takeOffLater("FURVERTS: the suit comes off when you are Jason again");return;}
                owner=now;
                dressed=!suitOn(); // the loaded save has him in his own clothes: leave them alone
                writeLog(dressed?"Suit: Jason was loaded without it":"Suit: Jason was loaded with it on, taking it off");
            }
            if(!dressed&&!restoreOutfit()){
                leftTries++;takeOffLater("FURVERTS: could not take the suit off yet, trying again");return;
            }
            leftTold=false;
            const auto clothes=g_savedOutfit;
            g_savedOutfit.clear();g_outfitSaved=false;
            unparkOutfit(); // first, so the game builds from his own outfit
            if(!dressed&&gameReturnsHair(clothes)&&suitOn()&&sameJason()){
                writeLog("Suit: the build brought a suit piece back, taking it off");stripFursuitCategories(owner,&clothes);
            }
            returnHair(true);
        }
        active=stopping=false;owner={};busy=false;writeLog("Suit off, street clothes back");return;
    }
    if(recoveryPaused){
        if(!sameJason()){requestRestore();busy=false;return;}
        if(!pending){busy=false;return;}
        recoveryPaused=false;
    }
    if(!active&&g_outfitSaved){
        const auto now=playerNow();
        const bool jason=jasonGender(now)>=0;
        if(!pending){
            if(jason&&leftTries<5)stopping=true;else nextCheck=GetTickCount64()+3000;
            busy=false;return;
        }
        if(jason&&!(now==owner)){
            owner=now;
            if(!suitOn()){g_savedOutfit.clear();g_outfitSaved=false;}
        }
    }
    settleHair();
    if(!active&&!pending&&!g_outfitSaved){
        if(!canReturn){busy=false;return;}
        owner=playerNow();
        if(jasonGender(owner)<0||!headPutBack(seen)){
            if(!pending)owner={};
            busy=false;return;
        }
        writeLog("Head put back on in the loadout: wearing the whole suit");
        draft=lastSuit;pending=31;refresh=true;
    }
    unsigned mask=pending;
    bool repair=!mask;
    Suit target=repair?applied:draft;
    const auto paint=furpack::design;
    pending=0;
    if(!validSuit(target)){busy=false;return;}
    if(!active && !g_outfitSaved)owner=playerNow();
    if(!sameJason()){
        if(active)requestRestore();
        else note("FURVERTS: switch to Jason first");
        busy=false;return;
    }
    if(enabled)faceLive::reportReads();
    bool inside=inCabin();
    bool transition=inside!=cabin;
    if(transition){
        for(int i:{1,4})if(!(mask&(1u<<i)))target.parts[i]=applied.parts[i];
        mask|=18u;
    }
    const Part intendedHead=target.parts[1],intendedTail=target.parts[4];
    static bool cabinPlain=false; // the no-ears head refused his tint: do not retry it until he gets out
    if(!inside||transition||(mask&2))cabinPlain=false;
    if(inside&&headStyleCount(1,target.parts[1].source)==9)setHeadStyle(1,target.parts[1],8);
    if(!repair||transition){headSeen=false;headGone=0;}
    if(repair&&!transition){
        if(active&&headTakenOff(applied,seen,readWorn(seen,kMaxComps,true))){
            writeLog("Head taken off in the loadout: taking off the whole suit");
            requestRestore();busy=false;return;
        }
        if(headGone){busy=false;return;} // decide before a lock puts the head back
        clearStreetClothes(applied);
        hideHair(applied);
        bool locked=false;
        for(auto part:target.parts)locked|=isLocked(part);
        if(!locked&&!inside){busy=false;return;}
        int n=readWorn(seen,kMaxComps,!locked);
        if(n>0)for(int i=0;i<5;i++){
            if(inside&&i==4){
                for(int s=0;s<2;s++)if(findWorn(seen,n,4,piece(4,s)))mask|=16u;
                continue;
            }
            auto p=target.parts[i];
            if(!isLocked(p)&&!(inside&&i==1))continue;
            auto* worn=findWorn(seen,n,i,wornPiece(i,p));
            if(!worn || (custom(i,p) && !(inside&&i==1&&cabinPlain) && !colourStillApplied(i,*worn)))mask|=1u<<i;
        }
        if(!mask){busy=false;return;}
    }
    for(int i=0;i<5;i++)if((mask>>i&1)&&custom(i,target.parts[i])&&!enabled){
        note("FURVERTS: enable Experimental Colours before wearing edited rows");busy=false;return;
    }
    if(!saveOutfit()){busy=false;return;}
    if(!parkOutfit()){
        note("FURVERTS: could not protect your saved outfit, suit not changed");
        if(!active){g_savedOutfit.clear();g_outfitSaved=false;owner={};}
        busy=false;return;
    }
    if(inside&&(mask&18u)){
        if(!hideTail()){note("FURVERTS: could not hide tail");busy=false;return;}
        applied.parts[4]=target.parts[4];
        mask&=~16u;
    }
    for(int i=0;i<5;i++)if((mask>>i&1)&&target.parts[i].source>0&&target.parts[i].source<3){kitPin();break;}
    // Live strands: write the draft's strand presets first, so this wear builds them. A part whose
    // file is not loaded yet (not worn before) is written after its wear and worn once more.
    unsigned force=transition?2u:0u,late=0;
    bool scanned=false;
    if(enabled)for(int i=0;i<5;i++)if(mask>>i&1){
        int r=furlive::applyPart(i,scanned);
        if(r>0)force|=1u<<i;else if(r<0)late|=1u<<i;
    }
    bool colourSkipped=false;
    {MKey k;boxersReady(k);}
    for(int i=0;i<5&&!stopping;i++)if(mask>>i&1){
        if(i==1&&!repair&&refreshFace(target.parts[1],paint))force|=2;
        if(stopping)break;
        if(!equip(i,target.parts[i],colourSkipped,(force>>i&1)!=0)){
            if(stopping){busy=false;return;}
            char message[160];
            if(autoRecovery){
                snprintf(message,sizeof message,"FURVERTS: %s failed. Restoring outfit.",piece(i,target.parts[i].source).label);
                note(message);requestRestore();break;
            }
            pending=0;recoveryPaused=true;
            snprintf(message,sizeof message,"FURVERTS: %s failed. Use Take off suit to restore.",piece(i,target.parts[i].source).label);
            note(message);busy=false;return;
        }
        if(i==1&&!repair)confirmFace(target.parts[1],paint);
        if(stopping)break;
        // Back out of the car and a colour did not take: one more try with his own look before settling for stock.
        const Part& wish=i==1?intendedHead:intendedTail;
        if(transition&&!inside&&(i==1||i==4)&&custom(i,wish)&&!custom(i,target.parts[i])){
            WAIT(400);colourSkipped=false;target.parts[i]=wish;
            if(!equip(i,target.parts[i],colourSkipped,true)){pending|=1u<<i;target.parts[i]=wish;}
        }
        applied.parts[i]=target.parts[i];
        if(i==1){
            applied.parts[i].locked=intendedHead.locked;
            if(inside&&custom(1,intendedHead)&&!custom(1,target.parts[1])){ // only the car's head is plain
                applied.parts[i]=intendedHead;cabinPlain=true;colourSkipped=false;
            }
        }
        applied.parts[i].locked=uint8_t((applied.parts[i].locked&~1)|(draft.parts[i].locked&1));
    }
    if(late&&!stopping){
        bool rescanned=false;
        for(int i=0;i<5&&!stopping;i++)if(late>>i&1){
            int r=furlive::applyPart(i,rescanned);
            if(r>0)equip(i,target.parts[i],colourSkipped,true);
            else if(r<0){
                char line[96];snprintf(line,sizeof line,"Live strands: no loaded copy for %s",parts[i]);writeLog(line);
            }
        }
    }
    if(!stopping){
        if(transition)writeLog(inside?"Cabin: hiding ears and tail":"Cabin: restoring head and tail");
        cabin=inside;
        active=true;canReturn=false;
        if(!repair)undressed=0;
        clearStreetClothes(applied);
        if(!repair)hairHides=0;
        hideHair(applied);
        if(colourSkipped)note("FURVERTS: some colours unavailable. Kept stock colours.");
        else if(!repair&&!preview)note("FURVERTS: outfit worn");
        if(repair&&!transition)writeLog("Lock: reapplied missing components");
    }
    busy=false;
}
static bool slotBusy=false,slotWear=false;
static void normalizeLegacy(Suit& suit){
        for(int i=0;i<5;i++){
            auto& part=suit.parts[i];
            if(part.source>1){part.source=0;resetPart(part,i);}
        }
}
static void studioTick(){
    if(!g_api)return;
    const bool filesReady=setup::tick();
    if(furpack::initial && ready() && filesReady){
        furpack::queue((void*)3);
        if(furpack::working)furpack::initial=false;
    }
    // New files: put the faces in place now, so one restart is enough for live face paint.
    else if(setup::made && !furpack::initial && !furpack::working){setup::made=false;furpack::queue((void*)1);}
    refresh=false;
    if(busy)return;
    auto now=GetTickCount64();
    autosave(now);
    if(stopping){if(now<nextCheck)return;}
    else if(pending){if(now<due)return;}
    else {
        if((!active&&!canReturn&&!hairOwed()&&!(g_outfitSaved&&leftTries<5)&&!recoveryPaused)||now<nextCheck)return;
    }
    nextCheck=now+500;
    busy=true;
    if(g_api->post_job(g_api->context,"FURVERTS wardrobe",studioWorker,nullptr)!=KEROSENE_OK)busy=false;
}
static void shutdownStudio(){
    if(!furpack::initial)saveLook(lookNow());
    faceLive::shutdown();
    furlive::shutdown();
    if(!undoAll())writeLog("FURVERTS: unresolved colour changes during shutdown");
    cabin=busy=active=stopping=headSeen=canReturn=headAway=recoveryPaused=false;headGone=0;pending=0;hisOutfit=0;owner={};
}
static Suit queuedSuit;
static furpack::Plan queuedPlan;
static void slotJob(void* arg){
    int code=int(intptr_t(arg));
    bool save=code>=4;
    bool wear=slotWear;
    slotBusy=slotWear=false;
    if(!slotIO(code%4,queuedSuit,save,&queuedPlan,&queuedName)){note(save?"FURVERTS: save failed":"FURVERTS: empty or invalid slot");return;}
    names[code%4]=queuedName;savedSlots|=1u<<(code%4);
    if(save)note("FURVERTS: outfit saved");
    else {
        normalizeLegacy(queuedSuit);
        draft=queuedSuit;furpack::design=queuedPlan;pending=0;refresh=true;
        if(wear)schedule(31);
    }
}
static void queueSlot(bool save,bool wear=false,OutfitName label={}){
    if(!g_api)return;
    if(slotBusy||furpack::working||(!save&&(busy||stopping))){
        g_api->notify(g_api->context,"FURVERTS: wardrobe busy");return;
    }
    queuedName=label;queuedSuit=draft;queuedPlan=furpack::design;slotWear=wear&&!save;
    slotBusy=g_api->post_job(g_api->context,"Wardrobe slot",slotJob,(void*)intptr_t(slot+(save?4:0)))==KEROSENE_OK;
    if(!slotBusy){slotWear=false;g_api->notify(g_api->context,"FURVERTS: queue full");}
}
#include "police.h"
static void policeTick(){
    const auto now=GetTickCount64();
    if(!ready()||!g_resolveEntity||now<police::nextLook)return;
    uint32_t handle=0;
    const Entity him=playerNow();
    if(him.valid()){
        alignas(16) uint64_t ref[2]={him.a,him.b};
        __try{if(auto p=g_resolveEntity(ref))handle=*(const uint32_t*)(p+kEcsOff);}__except(EXCEPTION_EXECUTE_HANDLER){handle=0;}
    }
    police::tick(handle,now);
}
#include "screen.h"
// Kerosene's page keeps only the way in. The drawn screen is the whole editor.
static void recoveryMenu(const KeroseneApiV1* a,void* c,KeroMenu page){
    auto recovery=a->add_toggle(c,page,"Automatic recovery",
        "Restore Jason's outfit if a suit part fails. Off leaves the partial look; use Take off suit to restore.",1,setAutoRecovery,nullptr);
    if(!recovery){a->notify(c,"FURVERTS: automatic recovery option unavailable.");return;}
    if(!KEROSENE_API_HAS(a,item_set_saved) || !a->item_set_saved || a->item_set_saved(c,recovery,1)!=KEROSENE_OK)
        a->notify(c,"FURVERTS: automatic recovery setting could not be saved.");
}
static void studioMenu(const KeroseneApiV1* a,void* c,KeroMenu page){
    draft=applied=basic(0);slot=0;slotBusy=slotWear=false;nextCheck=0;furpack::reset();
    autoRecovery=true;recoveryPaused=false;
    forgetLook();loadLook();startAutosave();loadHair();
    if(!KEROSENE_API_HAS(a,input_capture)){
        a->add_action(c,page,"FURVERTS needs Kerosene 0.14","Update Kerosene to use the drawn wardrobe editor.",
            [](void*){},nullptr);
        return;
    }
    a->add_action(c,page,"Open FURVERTS","Suits, expressions, colours, face paint and fur strands. Opens when you close this menu.",
        [](void*){screen::show();},nullptr);
    recoveryMenu(a,c,page);
    if(screen::hotkey && KEROSENE_API_HAS(a,add_hotkey_row))a->add_hotkey_row(c,page,screen::hotkey);
}
