// His own hair pokes through the suit heads, so it comes off while one is on and goes back after. Included by studio.h.
// Never left bald: a style comes off only when its own key is loaded and written to hair-v1.dat first. The file stays until
// the hair is seen on him again, so a crash or a save load with the suit on is made good the next time he is loaded.
static bool hairCategory(uint32_t c){return c==0x864B03AE||c==0x7C3689DC||c==0xDCEE8C18;} // hair, althair, proxyhair (Kerosene, MIT)
static constexpr uint32_t kHairColour=0x83BC550A; // a piece of its own; the game resets it when a style goes on
struct HairPiece{uint32_t item=0,cat=0;uint8_t key[12]{};};
struct HairFile{char tag[4]={'H','A','I','R'};uint32_t version=4,count=0;HairPiece piece[3],colour;uint32_t check=0;};
static HairFile hisHair;
static int hairHides=0,hairTries=0;
static bool hairWorn=false; // we put a style on, so his colour has to follow
static ULONGLONG hairNext=0;
static uint32_t hairCheck(const HairFile& h){
    uint32_t c=2166136261u;auto* b=reinterpret_cast<const uint8_t*>(&h);
    for(size_t i=0;i<offsetof(HairFile,check);i++)c=(c^b[i])*16777619u;
    return c;
}
static bool hairPath(char (&path)[600]){return g_logDir[0]&&snprintf(path,sizeof path,"%shair-v1.dat",g_logDir)<590;}
static bool saveHair(HairFile h){
    char path[600],tmp[610];
    if(!hairPath(path))return false;
    if(!h.count)return DeleteFileA(path)||GetLastError()==ERROR_FILE_NOT_FOUND;
    h.check=hairCheck(h);
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    FILE* f=fopen(tmp,"wb");if(!f)return false;
    bool ok=fwrite(&h,sizeof h,1,f)==1;
    return fclose(f)==0&&ok&&MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
static void loadHair(){
    char path[600];HairFile h;
    hisHair=HairFile{};hairHides=hairTries=0;hairWorn=false;hairNext=0;
    if(!hairPath(path))return;
    FILE* f=fopen(path,"rb");if(!f)return;
    bool ok=fread(&h,sizeof h,1,f)==1&&fgetc(f)==EOF;fclose(f);
    if(!ok||memcmp(h.tag,"HAIR",4)||h.version!=4||!h.count||h.count>3||h.check!=hairCheck(h))return;
    for(unsigned i=0;i<h.count;i++)if(!h.piece[i].item||!hairCategory(h.piece[i].cat)||memcmp(h.piece[i].key,&h.piece[i].item,4))return;
    if(h.colour.item&&memcmp(h.colour.key,&h.colour.item,4))h.colour=HairPiece{};
    hisHair=h;
}
static bool hairOn(uint32_t cat){
    static WornComp worn[kMaxComps];
    int n=readWorn(worn,kMaxComps,true,true);
    for(int j=0;j<n;j++)if(worn[j].cat==cat&&worn[j].item)return true;
    return n<=0;
}
// Only with the suit head really on. A style he gets while the suit is on is the one that goes back later.
static void hideHair(const Suit& suit){
    static WornComp worn[kMaxComps];
    if(!g_outfitSaved||stopping||hairHides>=20||!sameJason())return;
    int n=readWorn(worn,kMaxComps,true,true);
    bool head=false;
    for(int j=0;j<n;j++)head|=worn[j].item==piece(1,suit.parts[1].source).item;
    if(!head)return;
    HairFile next=hisHair;unsigned off[3],count=0;bool newStyle=false;
    for(int j=0;j<n&&count<3;j++){
        auto& w=worn[j];
        if(!hairCategory(w.cat)||!w.item)continue;
        MKey k;
        if(!recoverKey(w)){hairHides=20;writeLog("Hair: no way to put this style back, leaving it on");return;}
        memcpy(k.b,w.key,12);
        if(!waitLoaded(k,1000)){hairHides++;return;}
        unsigned at=0;while(at<next.count&&next.piece[at].cat!=w.cat)at++;
        if(at==3)return;
        if(at==next.count)next.count++;
        newStyle|=next.piece[at].item!=w.item;
        next.piece[at].item=w.item;next.piece[at].cat=w.cat;memcpy(next.piece[at].key,w.key,12);
        off[count++]=w.item;
    }
    if(!count)return;
    // The colour that came with this style. Not read again for the same style: hiding it may have reset the colour.
    if(newStyle)for(int j=0;j<n;j++)if(worn[j].cat==kHairColour&&worn[j].item){
        auto& w=worn[j];
        if(!recoverKey(w)){hairHides=20;writeLog("Hair: no way to put his hair colour back, leaving the hair on");return;}
        next.colour.item=w.item;next.colour.cat=w.cat;memcpy(next.colour.key,w.key,12);
        break;
    }
    hairHides++; // give up if the game insists
    if(!sameJason()||stopping||!saveHair(next)){writeLog("Hair: could not note his style, leaving it on");return;}
    hisHair=next;hairTries=0;
    if(!parkOutfit())return;
    for(unsigned i=0;i<count;i++)removeItem(owner,off[i]);
    char line[80];snprintf(line,sizeof line,"Hair: %u piece(s) hidden under the suit head",count);writeLog(line);
}
// After a style went on: his colour on top of it, nothing comes off (his saved outfit is active again).
static void returnColour(){
    static WornComp worn[kMaxComps];
    const auto& c=hisHair.colour;
    if(!hairWorn||!c.item)return;
    MKey k;memcpy(k.b,c.key,12);
    char line[100];
    for(int t=0;t<3;t++){
        if(!waitLoaded(k,3000)||!sameJason())break;
        int n=readWorn(worn,kMaxComps,true,true);
        uint32_t was=0;
        for(int j=0;j<n;j++)if(worn[j].cat==kHairColour){if(!was)was=worn[j].item;}
        wearOnPlayer(k);WAIT(200);
        n=readWorn(worn,kMaxComps,true,true);
        bool on=false;
        for(int j=0;j<n;j++)on|=worn[j].item==c.item;
        if(!on)continue;
        snprintf(line,sizeof line,"Hair: colour %08X back on (was %08X)",c.item,was);writeLog(line);
        return;
    }
    snprintf(line,sizeof line,"Hair: colour %08X did not go back on",c.item);writeLog(line);
}
// The right way back: the game builds his look itself. A style worn by its key is only added on top of the look, in stock
// colour and looking like two styles merged, so that is just the fallback.
static bool gameReturnsHair(const std::vector<WornComp>& clothes){
    static WornComp worn[kMaxComps];
    if(!hisHair.count||!sameJason()||hairOn(hisHair.piece[0].cat))return true;
    if(!redress())return false;
    bool on=false;
    for(int t=0;t<40&&!on;t++){WAIT(100);if(!sameJason())return false;on=hairOn(hisHair.piece[0].cat);}
    WAIT(700); // the build lands in about a second; let it finish
    if(!sameJason())return false;
    int n=readWorn(worn,kMaxComps,true,true);
    for(const auto& w:clothes){ // the build can drop a piece that was not in the record
        bool there=n<=0;
        for(int j=0;j<n;j++)there|=worn[j].cat==w.cat&&worn[j].item;
        MKey k;memcpy(k.b,w.key,12);
        if(!there&&waitLoaded(k,3000)&&sameJason())wearOnPlayer(k);
    }
    writeLog(on?"Hair: the game built his look again":"Hair: no hair after the game's build, wearing it by key");
    return on;
}
// last: he is out of the suit, so once hair is seen on him the note is done with.
static bool returnHair(bool last){
    static WornComp worn[kMaxComps];
    if(!hisHair.count)return true;
    for(int round=0;round<4;round++){
        if(!sameJason())return false;
        int n=readWorn(worn,kMaxComps,true,true);
        if(n<=0)return false;
        unsigned missing=0;
        for(unsigned i=0;i<hisHair.count;i++){
            bool on=false;
            for(int j=0;j<n;j++)on|=worn[j].cat==hisHair.piece[i].cat&&worn[j].item;
            if(on)continue; // his, or a newer style: leave it
            missing++;
            MKey k;memcpy(k.b,hisHair.piece[i].key,12);
            if(round<3&&waitLoaded(k,3000)&&sameJason()&&wearOnPlayer(k))hairWorn=true;
        }
        if(!missing){
            if(last){returnColour();hisHair=HairFile{};hairHides=hairTries=0;hairWorn=false;saveHair(hisHair);writeLog("Hair: back on");}
            return true;
        }
        WAIT(150);
    }
    if(last)writeLog("Hair: not back yet, will try again");
    return false;
}
static bool hairOwed(){return hisHair.count&&!active&&!stopping&&hairTries<20&&GetTickCount64()>=hairNext;}
// No suit, but a style is still noted: an interrupted Take Off, or the game was closed with the suit on.
static void settleHair(){
    static WornComp worn[kMaxComps];
    if(!hairOwed())return;
    hairNext=GetTickCount64()+5000;
    const auto before=owner;owner=playerNow();
    if(sameJason()){
        int n=readWorn(worn,kMaxComps,true,true);
        bool head=n<=0;
        for(int j=0;j<n;j++)for(int s=0;s<2;s++)head|=worn[j].item==piece(1,s).item;
        if(!head){hairTries++;gameReturnsHair({});returnHair(true);}
    }
    owner=before;
}
