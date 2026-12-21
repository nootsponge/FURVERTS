#pragma once
// The look he is editing, kept across suit swaps and launches. Nothing to press: autosave() writes it, and the
// face paint and fur pack, a moment after the last change.
static Part kept[2][5]{};          // [Mascot, Chase][part]: how each part looked when he last left that suit
static uint8_t keptMask[2]{};
static void forgetLook(){memset(kept,0,sizeof kept);keptMask[0]=keptMask[1]=0;}
// Another suit for one part. Colours and expression chosen earlier for that suit come back; the lock stays.
static void swapSource(int i,int source){
    auto& p=draft.parts[i];
    if(p.source==source)return;
    const uint8_t lock=p.locked&1;
    if(p.source<2){kept[p.source][i]=p;keptMask[p.source]|=uint8_t(1<<i);}
    if(source<2&&(keptMask[source]>>i&1))p=kept[source][i];
    else{p.source=uint8_t(source);p.locked=0;resetPart(p,i);}
    p.locked=uint8_t((p.locked&~1)|lock);
}
#pragma pack(push,1)
struct Look{
    char tag[4]={'L','O','O','K'};
    uint32_t version=1;
    Suit draft{};
    Part kept[2][5]{};
    uint8_t mask[2]{};
    uint16_t check=0;
};
#pragma pack(pop)
static uint16_t lookCheck(const Look& l){
    uint16_t c=0;auto* b=reinterpret_cast<const uint8_t*>(&l);
    for(size_t i=0;i<offsetof(Look,check);i++)c=uint16_t(c*31+b[i]);
    return c;
}
static Look lookNow(){
    Look l;l.draft=draft;memcpy(l.kept,kept,sizeof kept);memcpy(l.mask,keptMask,2);
    for(auto& p:l.draft.parts)p.locked&=~1; // the lock is for this session
    l.check=lookCheck(l);return l;
}
static bool lookPath(char (&path)[600]){return g_logDir[0]&&snprintf(path,sizeof path,"%slook-v1.dat",g_logDir)<590;}
static bool saveLook(const Look& l){
    char path[600],tmp[610];
    if(!lookPath(path))return false;
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    FILE* f=fopen(tmp,"wb");if(!f)return false;
    bool ok=fwrite(&l,sizeof l,1,f)==1;
    return fclose(f)==0&&ok&&MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
static bool loadLook(){
    char path[600];Look l;
    if(!lookPath(path))return false;
    FILE* f=fopen(path,"rb");if(!f)return false;
    bool ok=fread(&l,sizeof l,1,f)==1&&fgetc(f)==EOF;fclose(f);
    if(!ok||memcmp(l.tag,"LOOK",4)||l.version!=1||l.check!=lookCheck(l)||!validSuit(l.draft))return false;
    for(auto& p:l.draft.parts)if(p.source>1)return false;
    for(int s=0;s<2;s++)for(int i=0;i<5;i++)if(l.mask[s]>>i&1){
        Suit t=basic(s);t.parts[i]=l.kept[s][i];
        if(t.parts[i].source!=s||!validSuit(t))return false;
    }
    draft=l.draft;memcpy(kept,l.kept,sizeof kept);memcpy(keptMask,l.mask,2);refresh=true;return true;
}
static Look lookSeen,lookSaved;
static furpack::Plan paintSeen{};
static ULONGLONG editedAt=0;
static void startAutosave(){lookSeen=lookSaved=lookNow();paintSeen=furpack::design;editedAt=0;saveFailed=false;}
static bool unsavedPaint(){return furpack::unsaved()>0;}
static void autosave(ULONGLONG now){
    if(furpack::initial||furpack::working||furpack::loading||busy||!ready())return;
    const Look l=lookNow();
    if(memcmp(&l,&lookSeen,sizeof l)||memcmp(&paintSeen,&furpack::design,sizeof paintSeen)){
        lookSeen=l;paintSeen=furpack::design;editedAt=now;return;
    }
    if(!editedAt||now-editedAt<3000)return;
    editedAt=0; // one try per change
    if(memcmp(&l,&lookSaved,sizeof l)){if(saveLook(l))lookSaved=l;else saveFailed=true;}
    if(unsavedPaint())furpack::queue((void*)1);
}
