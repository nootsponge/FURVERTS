#pragma once
#include "vise.h" // VISE public C ABI (letilav0/VISE, MIT)
// The FURVERTS screen: a drawn editor screen (Kerosene addon API 1.3: HUD widget, hotkey, input capture).
// It edits the same draft, applied suit and slots as the Custom wardrobe pages, which stay as the
// fallback on older Kerosene. Rails: Home > Part > Picker, plus Saved presets. Everything shows live and saves itself.
// A part page lists every section for that part (look, live colours, face paint, fur strands) under
// headers, and every colour row opens the same picker.
// Swatch colours come from palette-vibrant.bin, written on this machine by setup.h. Nothing from
// the game is compiled in: without the file the picker shows numbered grey swatches.
#include "camera.h"
namespace screen {
enum Page:uint8_t{Wardrobe,PartPage,Picker,Presets,kPages};
enum Key:uint8_t{None,Up,Down,Left,Right,Accept,Back,PageUp,PageDown,Tab,TabBack,Stock};
enum Group:uint8_t{All,Warm,Cool,Neutral,kGroups};
static const char* const groupNames[]={"All","Warm","Cool","Neutral"};
static constexpr int kCols=8,kPerPage=40,kWidth=480,kHeight=660;

struct Swatch{uint8_t r,g,b,group;};
static Swatch colours[256];
static bool paletteLoaded=false;

struct State{
    bool open=false,pad=false;
    Page page=Wardrobe;
    int cursor[kPages]{};
    int part=0,zone=0;
    int group=All,pick=0;
    uint8_t kind=0,startValue=0,startPalette=0;
    int slot=0;
    bool naming=false;
    OutfitName edit{};
};
static State ui;
static uint8_t list[256];
static int listCount=0;
static KeroHud hud=0;
static KeroHotkey hotkey=0;

static uint8_t classify(uint8_t r,uint8_t g,uint8_t b){
    int hi=r>g?r:g,lo=r<g?r:g;
    if(b>hi)hi=b;
    if(b<lo)lo=b;
    int span=hi-lo;
    if(hi<28 || span*5<hi)return Neutral;
    int h;
    if(hi==r)h=60*(g-b)/span;
    else if(hi==g)h=120+60*(b-r)/span;
    else h=240+60*(r-g)/span;
    if(h<0)h+=360;
    return (h<75||h>=285)?Warm:Cool;
}
// FPAL v1: 20-byte header, 256 rows x 64 RGB ramp texels, 16-bit checksum (same scheme as wardrobe slots).
static bool loadPalette(const char* path){
    static uint8_t data[20+256*64*3+2];
    paletteLoaded=false;
    FILE* f=fopen(path,"rb");
    if(!f)return false;
    size_t n=fread(data,1,sizeof data,f);
    bool end=fgetc(f)==EOF;
    fclose(f);
    if(n!=sizeof data || !end || memcmp(data,"FPAL",4))return false;
    uint16_t version,rows,cols,column,check=0;uint32_t palette,build;
    memcpy(&version,data+4,2);memcpy(&rows,data+6,2);memcpy(&cols,data+8,2);memcpy(&column,data+10,2);
    memcpy(&palette,data+12,4);memcpy(&build,data+16,4);
    if(version!=1 || rows!=256 || cols!=64 || column>=64 || palette!=kSuitPalette || build!=kExpectedBuild)return false;
    for(size_t i=0;i<sizeof data-2;i++)check=uint16_t(check*31+data[i]);
    if(memcmp(data+sizeof data-2,&check,2))return false;
    for(int r=0;r<256;r++){
        const uint8_t* p=data+20+r*192+column*3;
        colours[r]={p[0],p[1],p[2],classify(p[0],p[1],p[2])};
    }
    colours[255].group=All; // 255 turns the slot off: listed under All only
    return paletteLoaded=true;
}
static void reloadPalette(){
    char path[600];
    if(!g_logDir[0])return;
    snprintf(path,sizeof path,"%spalette-vibrant.bin",g_logDir);
    loadPalette(path);
}
static uint32_t rgba(int row){
    auto s=colours[row];
    return uint32_t(s.r)<<24|uint32_t(s.g)<<16|uint32_t(s.b)<<8|0xFF;
}

// ---- editing (shared with the Kerosene pages through change / schedule / refresh) -----------------
static bool suitRows(int i){
    auto& p=draft.parts[i];
    return (p.palette?palettes[p.palette]:stockFor(i,p.source).palette)==kSuitPalette;
}
static void touched(int i){refresh=true;if(preview&&enabled)schedule(1u<<i);}
static void setRow(int i,int j,int row){
    auto& p=draft.parts[i];
    p.palette=1;p.rows[j]=uint8_t(row);
    touched(i);
}
static void cycleSource(int i,int d){
    constexpr int n=2;
    change((void*)intptr_t(i*6),(draft.parts[i].source+d+n)%n);
}
static int cycle(int v,int d,int n){return ((v+d)%n+n)%n;}
static int faceHead(){int s=draft.parts[1].source;return s<2?s:-1;} // painted heads only
static int strandOf(int i){return furpack::strandFamily(i,draft.parts[i].source);}

// ---- colour sets: live slots (game palette rows), face paint (256), fur strands (hair presets) ----
enum PickKind:uint8_t{PZone,PFace,PStrand};
static int pickCount(int kind){return kind==PZone?256:kind==PFace?furpack::kFaceColours:furpack::kStrandColours;}
static bool pickNone(int kind,int v){return kind==PZone?v==255:v==0;} // Off, or Stock
static uint32_t pickRgb(int kind,int v,int part){
    if(kind==PFace)return furpack::faceRgb(v);
    if(kind==PStrand)return furpack::rgb[v];
    (void)part; // choosing a live colour switches the part to the suit palette, so show its colours
    if(paletteLoaded)return uint32_t(colours[v].r)<<16|colours[v].g<<8|colours[v].b;
    uint32_t g=0x30+v/3;return g<<16|g<<8|g;
}
static uint32_t pickRgba(int kind,int v,int part){return pickRgb(kind,v,part)<<8|0xFF;}
static bool groupsReady(int kind){return kind!=PZone||paletteLoaded;}
static int pickGroup(int kind,int v,int part){
    if(pickNone(kind,v))return All;
    if(kind==PZone)return paletteLoaded?colours[v].group:All;
    uint32_t c=pickRgb(kind,v,part);
    return classify(uint8_t(c>>16),uint8_t(c>>8),uint8_t(c));
}
static void colourName(char* out,size_t n,int kind,int v,int part){
    static const char* const naturals[14]={"Ivory","Cream","Sand","Tan","Honey","Caramel","Ginger","Rust",
        "Chestnut","Chocolate","Dark brown","Ash brown","Taupe","Blush"};
    static const char* const hues[24]={"red","vermilion","orange","amber","yellow","lime yellow","lime",
        "leaf green","green","emerald","spring green","aquamarine","cyan","sky","azure","cornflower","blue",
        "indigo","violet","purple","magenta","fuchsia","rose","crimson"};
    static const char* const tones[9]={"Deep","Dark","Rich","Vivid","Bright","Soft","Pastel","Muted","Dusky"};
    if(kind==PZone){
        if(v==255){snprintf(out,n,"Off");return;}
        if(paletteLoaded){uint32_t c=pickRgb(kind,v,part);snprintf(out,n,"Row %d  %06X",v,c);}
        else snprintf(out,n,"Row %d",v);
        return;
    }
    if(kind==PStrand||v<14){snprintf(out,n,"%s",furpack::labels[v<int(_countof(furpack::labels))?v:0]);return;}
    if(v<26){snprintf(out,n,"Grey %d",v-13);return;}
    if(v<40){snprintf(out,n,"%s",naturals[v-26]);return;}
    v-=40;snprintf(out,n,"%s %s",tones[v/24],hues[v%24]);
}
static int pickValue(int kind,int i,int j){
    if(kind==PZone)return draft.parts[i].rows[j];
    if(kind==PFace){int h=faceHead();return h<0?0:furpack::design.face[h][j];}
    return furpack::design.strand[strandOf(i)][i];
}
static void setPick(int kind,int i,int j,int v){
    if(kind==PZone){setRow(i,j,v);return;}
    if(kind==PFace){int h=faceHead();if(h>=0&&!furpack::loading){
        furpack::edit((void*)intptr_t(h*14+j),v);touched(1);
    }}
    else {furpack::edit((void*)intptr_t(42+strandOf(i)*5+i),v);touched(i);return;} // live: the part is worn again
    refresh=true;
}
static void stockValue(int kind,int i,int j){
    if(kind!=PZone){setPick(kind,i,j,0);return;}
    auto& p=draft.parts[i];
    auto stock=stockFor(i,p.source);
    p.rows[j]=stock.row[j];
    if(!memcmp(p.rows,stock.row,3))p.palette=0;
    touched(i);
}

// ---- picker -------------------------------------------------------------------------------------
static void buildList(){
    listCount=0;
    for(int v=0;v<pickCount(ui.kind);v++)
        if(ui.group==All || (groupsReady(ui.kind) && pickGroup(ui.kind,v,ui.part)==ui.group))list[listCount++]=uint8_t(v);
}
static int find(int v){
    for(int k=0;k<listCount;k++)if(list[k]==v)return k;
    return -1;
}
static void openPicker(int kind,int j){
    ui.kind=uint8_t(kind);ui.zone=j;
    ui.startValue=uint8_t(pickValue(kind,ui.part,j));ui.startPalette=draft.parts[ui.part].palette;
    if(!groupsReady(kind))ui.group=All;
    buildList();
    int k=find(ui.startValue);
    if(k<0){ui.group=All;buildList();k=find(ui.startValue);}
    ui.pick=k<0?0:k;ui.page=Picker;
}
static void hover(int k){
    if(!listCount)return;
    ui.pick=k<0?0:k>=listCount?listCount-1:k;
    int v=list[ui.pick];
    if(pickValue(ui.kind,ui.part,ui.zone)!=v || (ui.kind==PZone&&draft.parts[ui.part].palette!=1))
        setPick(ui.kind,ui.part,ui.zone,v);
}
static void cancelPick(){
    int i=ui.part,j=ui.zone;
    if(ui.kind==PZone){
        auto& p=draft.parts[i];
        if(p.rows[j]!=ui.startValue || p.palette!=ui.startPalette){
            p.rows[j]=ui.startValue;p.palette=ui.startPalette;touched(i);
        }
    }else if(pickValue(ui.kind,i,j)!=ui.startValue)setPick(ui.kind,i,j,ui.startValue);
    ui.page=PartPage;
}
static void stockPick(){
    stockValue(ui.kind,ui.part,ui.zone);
    int k=find(pickValue(ui.kind,ui.part,ui.zone));
    if(k>=0)ui.pick=k;
}
static void scanSlots(void*){
    savedSlots=0;
    for(int s=0;s<4;s++){
        Suit tmp{};
        names[s]={};
        if(slotIO(s,tmp,false,nullptr,&names[s]))savedSlots|=1u<<s;
    }
}
static void hide();

// ---- rows ---------------------------------------------------------------------------------------
// Every page is one list. Headers name the sections and say when a change shows; the cursor skips them.
enum RowKind:uint8_t{RHeader,RPart,RApplyAll,RPresetsLink,RTakeOff,RSource,RVariant,RLock,RZone,RReset,
    RSection,RStrands,RBack,RSlot,RWearSlot,RSaveSlot};
enum Header:uint8_t{HSuit,HWear,HLook,HColours,HFace,HStrands,HDivider};
static const char* const headerNames[]={"SUIT","WEAR","LOOK","COLOURS","FACE PAINT","FUR STRANDS",""};
struct Row{RowKind kind;uint8_t arg;};
static constexpr int kMaxRows=40,kVisible=14;
static int rows(Row* out){
    int n=0,i=ui.part;
    auto add=[&](RowKind k,int a=0){out[n++]={k,uint8_t(a)};};
    switch(ui.page){
    case Wardrobe:
        add(RHeader,HSuit);for(int k:{1,0,2,4,3})add(RPart,k);
        add(RHeader,HWear);add(RApplyAll);add(RTakeOff);add(RPresetsLink);
        break;
    case PartPage:{
        int s=draft.parts[i].source;
        add(RHeader,HLook);add(RSource);
        if(i==1)add(RVariant);
        add(RLock);
        add(RHeader,HColours);
        for(int j=0;j<3;j++)if(zoneUsed(i,s,j))add(RZone,j);
        if(i==1 && faceHead()>=0){add(RHeader,HFace);for(int j=0;j<14;j++)add(RSection,j);}
        add(RHeader,HStrands);add(RStrands);
        add(RHeader,HDivider);add(RReset);add(RBack);
        break;}
    case Presets:
        add(RSlot);add(RWearSlot);add(RSaveSlot);add(RBack);
        break;
    default:break;
    }
    return n;
}
static int rowCount(){Row r[kMaxRows];return rows(r);}
// Move to the nearest selectable row in direction d (1 or -1), wrapping.
static int settle(const Row* r,int n,int c,int d){
    for(int k=0;k<n;k++){
        int at=cycle(c+k*d,0,n);
        if(r[at].kind!=RHeader)return at;
    }
    return 0;
}
static void enter(Page p){
    ui.page=p;
    Row r[kMaxRows];int n=rows(r);
    ui.cursor[p]=n?settle(r,n,0,1):0;
}
static void goBack(){
    if(ui.page==Wardrobe)hide();
    else if(ui.page==Picker)cancelPick();
    else ui.page=Wardrobe;
}
static void stepStyle(int i,int d){
    auto& p=draft.parts[i];
    int n=headStyleCount(i,p.source);
    if(!n)return;
    setHeadStyle(i,p,cycle(headStyle(i,p),d,n));touched(i);
}
static void styleText(char* out,size_t size,int i,const Part& p){
    int s=headStyle(i,p);
    snprintf(out,size,"%s",headStyleName(p.source,s));
}
static int kindOf(RowKind k){return k==RZone?PZone:k==RSection?PFace:PStrand;}
static void appendName(char c){
    auto n=strlen(ui.edit.text);
    if(n<20){ui.edit.text[n]=c;ui.edit.text[n+1]=0;}
}
static void nameKey(Key k){
    auto t=ui.edit.text;
    size_t n=strlen(t);
    if(k==Back)ui.naming=false;
    if(k==Left||k==Stock){if(n)t[n-1]=0;}
    if(k==Right)appendName('A');
    if(k==Up||k==Down){
        constexpr char chars[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_";
        if(!n){appendName('A');return;}
        auto at=strchr(chars,t[n-1]);
        t[n-1]=chars[cycle(at?int(at-chars):0,k==Up?1:-1,int(sizeof chars)-1)];
    }
    if(k==Accept){
        while(n&&t[n-1]==' ')t[--n]=0;
        if(!n)snprintf(t,sizeof ui.edit.text,"Outfit %d",ui.slot+1);
        slot=ui.slot;queueSlot(true,false,ui.edit);ui.naming=false;
    }
}
static void press(Key k,bool shift=false){
    if(!ui.open || k==None)return;
    if(ui.naming){nameKey(k);return;}
    if(ui.page==Picker){
        switch(k){
        case Left:hover(ui.pick-1);break;
        case Right:hover(ui.pick+1);break;
        case Up:if(ui.pick>=kCols)hover(ui.pick-kCols);break;
        case Down:if(ui.pick+kCols<listCount)hover(ui.pick+kCols);break;
        case PageUp:hover(ui.pick-kPerPage);break;
        case PageDown:hover(ui.pick+kPerPage<listCount?ui.pick+kPerPage:(listCount-1)/kPerPage*kPerPage);break;
        case Tab:case TabBack:{
            if(!groupsReady(ui.kind))break;
            int keep=pickValue(ui.kind,ui.part,ui.zone);
            ui.group=(ui.group+(k==Tab?1:kGroups-1))%kGroups;
            buildList();
            int at=find(keep);
            if(at>=0)ui.pick=at;else hover(0);
            break;}
        case Stock:stockPick();break;
        case Accept:ui.page=PartPage;break;
        case Back:cancelPick();break;
        default:break;
        }
        return;
    }
    Row items[kMaxRows];
    int n=rows(items),i=ui.part;
    if(!n)return;
    int& c=ui.cursor[ui.page];
    if(c>=n||items[c].kind==RHeader)c=settle(items,n,c<n?c:0,1);
    if(k==Up){c=settle(items,n,c-1,-1);return;}
    if(k==Down){c=settle(items,n,c+1,1);return;}
    if(k==PageUp){c=settle(items,n,c>=kVisible?c-kVisible:0,1);return;}
    if(k==PageDown){c=settle(items,n,c+kVisible<n?c+kVisible:n-1,-1);return;}
    if(k==Back){goBack();return;}
    auto row=items[c];
    auto& p=draft.parts[i];
    if(k==Stock){ // R: back to stock on any colour row
        if(row.kind==RZone||row.kind==RSection||row.kind==RStrands)stockValue(kindOf(row.kind),i,row.arg);
        return;
    }
    int d=k==Left?-1:k==Right?1:0;
    bool go=k==Accept;
    if(!d && !go)return;
    switch(row.kind){
    case RHeader:break;
    case RPart:
        if(go){ui.part=row.arg;enter(PartPage);}
        break;
    case RApplyAll:if(go)schedule(31);break;
    case RPresetsLink:if(go){if(g_api)g_api->post_job(g_api->context,"Read outfit names",scanSlots,nullptr);enter(Presets);}break;
    case RTakeOff:if(go)stopStudio();break;
    case RSource:cycleSource(i,d?d:1);break;
    case RVariant:stepStyle(i,d?d:1);break;
    case RLock:change((void*)intptr_t(i*6+1),!isLocked(p));break;
    case RZone:case RSection:case RStrands:{
        int kind=kindOf(row.kind),j=row.arg;
        if(go){openPicker(kind,j);break;}
        setPick(kind,i,j,cycle(pickValue(kind,i,j),d*(shift?16:1),pickCount(kind)));
        break;}
    case RReset:if(go&&!furpack::loading){ // every colour on this page
        resetPart(p,i);
        if(i==1&&faceHead()>=0)for(int j=0;j<14;j++)furpack::edit((void*)intptr_t(faceHead()*14+j),0);
        furpack::edit((void*)intptr_t(42+strandOf(i)*5+i),0);
        touched(i);
    }break;
    case RBack:if(go)goBack();break;
    case RSlot:ui.slot=cycle(ui.slot,d?d:1,4);break;
    case RWearSlot:if(go){slot=ui.slot;queueSlot(false,true);}break;
    case RSaveSlot:if(go){ui.edit=names[ui.slot];ui.naming=true;}break;
    }
}

// ---- open / close / input -------------------------------------------------------------------------
// Two ways to draw: VISE's DX12 overlay (register_hud, when VISE calls vise_plugin_init) and Kerosene's
// HUD widget. Kerosene's widget needs ViceHook's own overlay, which VISE setups may not create, so VISE
// wins when it draws. Input is captured only while some backend has drawn a frame recently, and a
// screen that no backend draws closes itself instead of holding the keyboard and pad.
static const vise_host_api_v1* vhost=nullptr;
static vise_handle_t viseHud{};
static volatile ULONGLONG lastFrame=0,lastViseFrame=0;
static volatile bool menuOpen=false;
static ULONGLONG openedAt=0;
static bool loggedBackend=false;
static bool available(){return g_api && KEROSENE_API_HAS(g_api,input_capture) && (hud || viseHud.id);}
static void show(){
    if(ui.open)return;
    if(!paletteLoaded)reloadPalette();
    ui.open=true;enter(Wardrobe);openedAt=GetTickCount64();
    if(g_api && hud)g_api->hud_set_visible(g_api->context,hud,1);
    writeLog(viseHud.id?"Studio: open (VISE overlay)":"Studio: open (Kerosene widget)");
    if(g_api && (g_api->get_state(g_api->context)&KEROSENE_STATE_MENU_OPEN))
        g_api->notify(g_api->context,"FURVERTS opens when you close the menu");
}
static void hide(){
    if(!ui.open)return;
    if(ui.page==Picker)cancelPick();
    ui.naming=false;ui.open=false;
    if(g_api && hud)g_api->hud_set_visible(g_api->context,hud,0);
}
static void toggle(){if(ui.open)hide();else show();}

static Key readKeys(bool& shift){
    auto a=g_api;auto c=a->context;
    auto hit=[&](uint32_t vk){return (a->key_state(c,vk)&(KEROSENE_INPUT_PRESSED|KEROSENE_INPUT_REPEATED))!=0;};
    shift=(a->key_modifiers(c)&KEROSENE_MOD_SHIFT)!=0;
    if(ui.naming){
        if(hit(VK_ESCAPE))return Back;
        if(hit(VK_RETURN))return Accept;
        if(hit(VK_BACK))return Stock;
        for(int c='A';c<='Z';c++)if(hit(c))appendName(char(c+(shift?0:32)));
        for(int c='0';c<='9';c++)if(hit(c))appendName(char(c));
        if(hit(VK_SPACE))appendName(' ');
        if(hit(VK_OEM_MINUS))appendName(shift?'_':'-');
        return None;
    }
    // Letters first: the Wooting 60HE has arrows and paging only on its Fn layer, and Home opens VISE.
    if(hit('W')||hit(VK_UP))return Up;
    if(hit('S')||hit(VK_DOWN))return Down;
    if(hit('A')||hit(VK_LEFT))return Left;
    if(hit('D')||hit(VK_RIGHT))return Right;
    if(hit(VK_RETURN)||hit(VK_SPACE))return Accept;
    if(hit(VK_ESCAPE)||hit(VK_BACK))return Back;
    if(hit('Q')||hit(VK_PRIOR))return PageUp;
    if(hit('E')||hit(VK_NEXT))return PageDown;
    if(hit(VK_TAB))return shift?TabBack:Tab;
    if(hit('R'))return Stock;
    return None;
}
static Key readPad(double dt){
    static uint32_t held=0;
    static double wait=0;
    KeroPadStateV1 p{};p.size=sizeof p;
    if(g_api->pad_state(g_api->context,&p)!=KEROSENE_OK || !p.connected){held=0;return None;}
    if(p.pressed)ui.pad=p.in_use!=0;
    auto mapDir=[](uint32_t b)->Key{
        return b&KEROSENE_PAD_UP?Up:b&KEROSENE_PAD_DOWN?Down:b&KEROSENE_PAD_LEFT?Left:b&KEROSENE_PAD_RIGHT?Right:None;
    };
    uint32_t dirs=p.buttons&0xF;
    if(p.pressed&0xF){held=p.pressed&0xF;wait=0.35;return mapDir(held);}
    if(held && (dirs&held)){
        wait-=dt;
        if(wait<=0){wait=0.07;return mapDir(held);}
    }else held=0;
    if(p.pressed&KEROSENE_PAD_A)return Accept;
    if(p.pressed&KEROSENE_PAD_B)return Back;
    if(p.pressed&KEROSENE_PAD_LB)return PageUp;
    if(p.pressed&KEROSENE_PAD_RB)return PageDown;
    if(p.pressed&KEROSENE_PAD_Y)return Tab;
    if(p.pressed&KEROSENE_PAD_X)return Stock;
    return None;
}
static void tick(double dt){
    if(!loggedBackend && lastViseFrame){loggedBackend=true;writeLog("Studio: VISE overlay is drawing");}
    if(!ui.open || !available())return;
    auto a=g_api;auto c=a->context;
    int32_t viseMenu=0;
    if(vhost)vhost->is_menu_open(vhost->ctx,&viseMenu);
    auto now=GetTickCount64();
    menuOpen=(a->get_state(c)&KEROSENE_STATE_MENU_OPEN)!=0 || viseMenu;
    if(menuOpen){openedAt=now;return;}
    if(now-lastFrame>500){
        if(now-openedAt>2000){
            hide();
            writeLog("Studio: closed, no overlay drew it (VISE overlay_draw and Kerosene widget both silent)");
            note("FURVERTS can't draw here. Check VISE and Kerosene.");
        }
        return;
    }
    a->input_capture(c,KEROSENE_CAPTURE_KEYBOARD|KEROSENE_CAPTURE_PAD|KEROSENE_CAPTURE_MOUSE);
    bool shift=false;
    Key k=readKeys(shift);
    if(k!=None)ui.pad=false;
    else {k=readPad(dt);shift=false;}
    press(k,shift);
}

// ---- drawing --------------------------------------------------------------------------------------
// Units: one unit is one pixel of a 1080-tall window, origin the panel's top left. Colours 0xRRGGBBAA.
struct Painter{
    virtual void rect(float x,float y,float w,float h,uint32_t c,float radius=0)=0;
    virtual void outline(float x,float y,float w,float h,uint32_t c,float radius,float width)=0;
    virtual void line(float x0,float y0,float x1,float y1,float width,uint32_t c)=0;
    virtual float measure(const char* s,float size)=0;
    virtual void text(float x,float y,const char* s,float size,uint32_t c,uint32_t flags=0)=0; // KEROSENE_TEXT_*
};
struct KeroPainter:Painter{
    const KeroseneApiV1* a;void* c;
    void rect(float x,float y,float w,float h,uint32_t col,float radius) override{
        if(radius<=0){a->draw_rect(c,x,y,w,h,col);return;}
        KeroBoxStyleV1 s{};s.size=sizeof s;s.fill=col;s.radius=radius;a->draw_box(c,x,y,w,h,&s);
    }
    void outline(float x,float y,float w,float h,uint32_t col,float radius,float width) override{
        KeroBoxStyleV1 s{};s.size=sizeof s;s.radius=radius;s.border=col;s.border_width=width;a->draw_box(c,x,y,w,h,&s);
    }
    void line(float x0,float y0,float x1,float y1,float width,uint32_t col) override{a->draw_line(c,x0,y0,x1,y1,width,col);}
    float measure(const char* s,float size) override{
        KeroTextStyleV1 t=KEROSENE_TEXT_STYLE(size,0xFFFFFFFF);return a->measure_text(c,s,&t,nullptr);
    }
    void text(float x,float y,const char* s,float size,uint32_t col,uint32_t flags) override{a->draw_text(c,x,y,s,size,col,flags);}
};
struct VisePainter:Painter{
    const vise_draw_api_v1* d;float k,ox,oy,base;
    static float ch(uint32_t c,int shift){return float(c>>shift&255)/255.f;}
    void rect(float x,float y,float w,float h,uint32_t c,float radius) override{
        d->draw_rect(d->ctx,ox+x*k,oy+y*k,w*k,h*k,ch(c,24),ch(c,16),ch(c,8),ch(c,0),radius*k);
    }
    void outline(float x,float y,float w,float h,uint32_t c,float radius,float width) override{
        d->draw_rect_outline(d->ctx,ox+x*k,oy+y*k,w*k,h*k,ch(c,24),ch(c,16),ch(c,8),ch(c,0),radius*k,width*k);
    }
    void line(float x0,float y0,float x1,float y1,float width,uint32_t c) override{
        d->draw_line(d->ctx,ox+x0*k,oy+y0*k,ox+x1*k,oy+y1*k,ch(c,24),ch(c,16),ch(c,8),ch(c,0),width*k);
    }
    float scale(float size){return size*k/base;}
    float measure(const char* s,float size) override{
        float w=0,h=0;d->measure_text(d->ctx,{s,strlen(s)},scale(size),&w,&h);return w/k;
    }
    void text(float x,float y,const char* s,float size,uint32_t c,uint32_t flags) override{
        float w=0,h=0;vise_str_view_t v{s,strlen(s)};
        d->measure_text(d->ctx,v,scale(size),&w,&h);
        float px=ox+x*k,py=oy+y*k;
        if((flags&3)==KEROSENE_TEXT_CENTER)px-=w/2;else if((flags&3)==KEROSENE_TEXT_RIGHT)px-=w;
        if((flags&12)==KEROSENE_TEXT_MIDDLE)py-=h/2;else if((flags&12)>=KEROSENE_TEXT_BASELINE)py-=h;
        d->draw_text(d->ctx,px,py,v,scale(size),ch(c,24),ch(c,16),ch(c,8),ch(c,0),VISE_TEXT_ALIGN_LEFT);
    }
};

// Neon night: hot pink marks where you are, cyan marks values and headings, yellow needs attention, on deep purple.
static constexpr uint32_t kPanel=0x160722F0,kHead=0x24083AF8,kPink=0xFF3D9AFF,kCyan=0x2DE2E6FF,kText=0xFFF1FBFF,
    kLabel=0xE3CFEEFF,kDim=0xAC90C2FF,kOff=0x614A75FF,kFocus=0xFF2E934D,kLine=0xFF3D9A38,kWarn=0xFFD319FF,kKey=0x3B1257FF;
static float chip(Painter& p,float x,float y,const char* key,const char* label){
    float w=p.measure(key,14)+14;
    p.rect(x,y,w,22,kKey,4);p.outline(x,y,w,22,kPink,4,1);
    p.text(x+w/2,y+11,key,14,kText,KEROSENE_TEXT_CENTER|KEROSENE_TEXT_MIDDLE);
    p.text(x+w+6,y+11,label,14,kDim,KEROSENE_TEXT_MIDDLE);
    return x+w+6+p.measure(label,14)+16;
}
// Word wrap into at most three lines.
static void wrapped(Painter& p,float x,float y,const char* s,float size,uint32_t c,float width){
    char line[160];int lines=0;
    while(*s && lines<3){
        int n=0,fit=0;
        for(;;){
            int end=n;while(s[end] && s[end]!=' ')end++;
            if(end>=int(sizeof line))break;
            memcpy(line,s,end);line[end]=0;
            if(fit && p.measure(line,size)>width)break;
            fit=end;n=end;
            if(!s[n])break;
            n++;
        }
        if(!fit)fit=n;
        memcpy(line,s,fit);line[fit]=0;
        p.text(x,y+lines*size*1.3f,line,size,c);
        s+=fit;while(*s==' ')s++;
        lines++;
    }
}
// What each colour does, shown under the list and in the picker.
static const char* faceHint(int j){
    static const char* const what[14]={"Colours the fur over most of the head.","Colours the fur on the cheeks and sides of the face.",
        "Colours the snout around the mouth.","Colours the tip of the nose.","Colours the inside of the ears.",
        "Colours the brows and the dark rims around the eyes.","Colours the tongue.","Colours the ring of the eye, around the pupil.",
        "Colours the centre of the eye.","Colours the white of the eye.","Colours the back and edges of the ears.",
        "Colours the small whisker spots on the snout.","Colours the teeth.","Colours the fur on top of the head, between the ears."};
    int h=faceHead();
    if(h<0||furpack::faceAtLaunch[h]==furpack::Digest{}||!faceLive::smallCache())
        return "Saved. Restart VODKA once to see face paint on this head.";
    if(faceLive::warned[h])return "Face paint can't show right now. Your colours are kept.";
    if(custom(1,draft.parts[1]))return "The whole-head tint is covering face paint. Reset it to stock to see this colour.";
    if(faceLive::stale)return "The game still shows the old face. Pick the colour again, away from others in this suit.";
    return j>=0&&j<14?what[j]:"";
}
static const char* zoneHint(int i,int source,int j){
    if(i==1)return "Tints the whole head in one colour. It goes over the face paint, so leave it on stock to paint the face.";
    if(i==0){
        if(source==1){
            static const char* const what[]={"Colours most of the body fur.","Colours the belly and the lighter markings.","Colours the fur on the arms and legs."};
            return what[j];
        }
        static const char* const what[]={"Colours most of the body fur.","Colours the fur on the arms and legs.","Colours the belly."};
        return what[j];
    }
    if(i==2){
        static const char* const what[]={"Colours the fur on the back of the handpaws.","Colours the pads on the palms.","Colours the tips of the fingers."};
        return what[j];
    }
    if(i==3){
        static const char* const what[]={"Colours the fur on the footpaws.","Colours the pads under the toes.","Colours the soles."};
        return what[j];
    }
    static const char* const what[]={"Colours most of the tail.","Colours the stripe and tip of the tail.","Colours the last tail detail."};
    return what[j];
}
static const char* strandHint(){return "Colours the long loose hairs that stick out of the fur, not the fur under them. The game has 13 of these colours.";}
static const char* hintFor(Row r){
    int i=ui.part;
    switch(r.kind){
    case RPart:return "Pick the suit for this part, and its colours.";
    case RApplyAll:return "Put on all five parts with your colours.";
    case RTakeOff:return "Take the suit off and put back what Jason wore before.";
    case RPresetsLink:return "Four slots to keep and wear whole outfits.";
    case RSource:return "Mascot or Chase. Each one remembers the colours you gave it.";
    case RVariant:return "Brows and eyelids. No ears takes the ears off.";
    case RLock:return "Put this part back on if a cutscene or outfit change removes it.";
    case RZone:return zoneHint(i,draft.parts[i].source,r.arg);
    case RReset:return i==1?"Put every head colour back to stock: the tint, face paint and fur strands.":"Put every colour of this part back to stock, fur strands too.";
    case RSection:return faceHint(r.arg);
    case RStrands:return strandHint();
    case RSlot:return "A / D choose the slot.";
    case RWearSlot:return "Put on the outfit in this slot. It replaces what you are editing.";
    case RSaveSlot:return ui.naming?(ui.pad?"Right adds a letter, up/down changes it, left erases. Cross saves, Circle cancels.":"Type a name (20 characters). Enter saves, Esc cancels."):"Name and save the outfit, colours and expression in this slot.";
    default:return "";
    }
}
static const char* rowHint(){
    Row items[kMaxRows];
    int n=rows(items),c=ui.cursor[ui.page];
    return n?hintFor(items[settle(items,n,c<n?c:n-1,1)]):"";
}
static int visibleRows(){int n=rowCount();return n<kVisible?n:kVisible;}
static void colourChip(Painter& P,float x,float y,float s,int kind,int v,int part){
    if(pickNone(kind,v)){
        P.rect(x,y,s,s,0x210C31FF,3);P.outline(x,y,s,s,kOff,3,1);
        if(kind==PZone)P.line(x+3,y+s-3,x+s-3,y+3,1.5f,0xC0504DFF);           // Off
        else P.text(x+s/2,y+s/2,"S",s*0.5f,kDim,KEROSENE_TEXT_CENTER|KEROSENE_TEXT_MIDDLE); // Stock
        return;
    }
    P.rect(x,y,s,s,pickRgba(kind,v,part),3);
    P.outline(x,y,s,s,0xFFFFFF30,3,1);
}
static void drawRows(Painter& P,float& y){
    char label[96],value[110];
    Row items[kMaxRows];
    int n=rows(items),focus=ui.cursor[ui.page],i=ui.part;
    if(focus>=n)focus=n-1;
    if(n)focus=settle(items,n,focus,1); // rows can change under the cursor
    int first=focus-kVisible/2;
    if(first>n-kVisible)first=n-kVisible;
    if(first<0)first=0;
    int last=first+kVisible<n?first+kVisible:n;
    if(first>0)P.text(kWidth/2,y-5,"^",12,kDim,KEROSENE_TEXT_CENTER|KEROSENE_TEXT_MIDDLE);
    for(int r=first;r<last;r++){
        auto row=items[r];
        if(row.kind==RHeader&&row.arg==HDivider){P.rect(18,y+17,kWidth-36,1,kLine);y+=34;continue;}
        if(row.kind==RHeader){
            const bool setup=row.arg==HFace&&faceHead()>=0&&furpack::faceAtLaunch[faceHead()]==furpack::Digest{};
            P.text(18,y+21,setup?"FACE PAINT  -  RESTART VODKA ONCE":headerNames[row.arg],13,kCyan,KEROSENE_TEXT_MIDDLE);
            P.rect(18,y+31,kWidth-36,1,kLine);
            y+=34;continue;
        }
        int kind=-1,v=0;bool arrows=false;
        value[0]=0;label[0]=0;
        auto& p=draft.parts[i];
        switch(row.kind){
        case RPart:snprintf(label,sizeof label,"%s",parts[row.arg]);snprintf(value,sizeof value,"%s  >",sources[draft.parts[row.arg].source]);break;
        case RApplyAll:snprintf(label,sizeof label,"Wear outfit now");break;
        case RPresetsLink:snprintf(label,sizeof label,"Saved presets");snprintf(value,sizeof value,">");break;
        case RTakeOff:snprintf(label,sizeof label,"Take off suit");break;
        case RSource:snprintf(label,sizeof label,"Base");snprintf(value,sizeof value,"%s",sources[p.source]);arrows=true;break;
        case RVariant:snprintf(label,sizeof label,"Expression");styleText(value,sizeof value,i,p);arrows=true;break;
        case RLock:snprintf(label,sizeof label,"Keep on if removed");snprintf(value,sizeof value,"%s",isLocked(p)?"On":"Off");break;
        case RZone:case RSection:case RStrands:
            kind=kindOf(row.kind);v=pickValue(kind,i,row.arg);
            if(row.kind==RZone)snprintf(label,sizeof label,"%s",zoneLabel(i,p.source,row.arg));
            else if(row.kind==RSection)snprintf(label,sizeof label,"%s",furpack::faceRegion(faceHead(),row.arg));
            else snprintf(label,sizeof label,"Strand colour");
            colourName(value,sizeof value,kind,v,i);
            if(row.kind==RZone && !p.palette)snprintf(value,sizeof value,"Stock"); // untouched slot
            arrows=true;break;
        case RReset:snprintf(label,sizeof label,"Reset colours to stock");break;
        case RBack:snprintf(label,sizeof label,"Back");break;
        case RSlot:
            snprintf(label,sizeof label,"Slot");
            snprintf(value,sizeof value,"%d of 4  -  %s",ui.slot+1,names[ui.slot].text[0]?names[ui.slot].text:savedSlots>>ui.slot&1?"saved":"empty");
            arrows=true;break;
        case RWearSlot:snprintf(label,sizeof label,"Wear preset");break;
        case RSaveSlot:
            if(ui.naming){snprintf(label,sizeof label,"Name");snprintf(value,sizeof value,"%s_",ui.edit.text);break;}
            snprintf(label,sizeof label,"%s",savedSlots>>ui.slot&1?"Replace and name outfit":"Save and name outfit");break;
        default:break;
        }
        bool f=r==focus;
        if(f){P.rect(10,y,kWidth-20,32,kFocus,4);P.rect(10,y+4,4,24,kPink);}
        P.text(24,y+16,label,17,f?kText:kLabel,KEROSENE_TEXT_MIDDLE);
        float right=kWidth-24;
        if(kind>=0){colourChip(P,right-22,y+5,22,kind,v,i);right-=32;}
        if(value[0]){
            char shown[128];
            if(f&&arrows)snprintf(shown,sizeof shown,"<  %s  >",value);
            else snprintf(shown,sizeof shown,"%s",value);
            P.text(right,y+16,shown,16,f?kCyan:kDim,KEROSENE_TEXT_RIGHT|KEROSENE_TEXT_MIDDLE);
        }
        y+=34;
    }
    if(last<n)P.text(kWidth/2,y-1,"v",12,kDim,KEROSENE_TEXT_CENTER|KEROSENE_TEXT_MIDDLE);
}
static void drawPicker(Painter& P,float& y){
    float tw=(kWidth-36)/4.f;
    bool ready=groupsReady(ui.kind);
    for(int g=0;g<kGroups;g++){
        bool on=g==ui.group,usable=g==All||ready;
        P.text(18+tw*g+tw/2,y+12,groupNames[g],16,on?kPink:usable?kDim:kOff,KEROSENE_TEXT_CENTER|KEROSENE_TEXT_MIDDLE);
        if(on)P.rect(18+tw*g+12,y+26,tw-24,2,kPink);
    }
    P.rect(18,y+29,kWidth-36,1,kLine);
    y+=40;
    int page=ui.pick/kPerPage,pages=(listCount+kPerPage-1)/kPerPage;
    float cell=52,x0=(kWidth-kCols*cell)/2+3;
    for(int k=page*kPerPage;k<listCount && k<(page+1)*kPerPage;k++){
        int at=k-page*kPerPage;
        float x=x0+at%kCols*cell,yy=y+at/kCols*cell;
        if(k==ui.pick)P.outline(x-4,yy-4,cell+2,cell+2,kPink,7,3);
        colourChip(P,x,yy,cell-6,ui.kind,list[k],ui.part);
        if(ui.kind==PZone && !paletteLoaded && list[k]!=255){
            char num[8];snprintf(num,sizeof num,"%d",list[k]);
            P.text(x+(cell-6)/2,yy+(cell-6)/2,num,13,kText,KEROSENE_TEXT_CENTER|KEROSENE_TEXT_MIDDLE);
        }
        if(list[k]==ui.startValue)P.rect(x+cell-17,yy+5,7,7,0xFFFFFFE0,3.5f);
    }
    y+=5*cell+6;
    char text[128],name[96];
    snprintf(text,sizeof text,"Page %d / %d  -  %s  -  %d colours",pages?page+1:0,pages,groupNames[ui.group],listCount);
    P.text(18,y+10,text,15,kDim,KEROSENE_TEXT_MIDDLE);
    if(ui.kind==PZone&&!paletteLoaded)P.text(kWidth-18,y+10,setup::settled()?"Colours missing: see the guide":"Reading colours...",14,kWarn,KEROSENE_TEXT_RIGHT|KEROSENE_TEXT_MIDDLE);
    y+=26;
    auto line=[&](const char* what,int v,bool lit){
        colourChip(P,18,y,22,ui.kind,v,ui.part);
        colourName(name,sizeof name,ui.kind,v,ui.part);
        snprintf(text,sizeof text,"%s  %s",what,name);
        P.text(50,y+11,text,16,lit?kText:kDim,KEROSENE_TEXT_MIDDLE);
        y+=28;
    };
    line("Was",ui.startValue,false);
    line("Now",pickValue(ui.kind,ui.part,ui.zone),true);
}
static const char* pickerHint(){
    return ui.kind==PFace?faceHint(ui.zone):ui.kind==PStrand?strandHint():zoneHint(ui.part,draft.parts[ui.part].source,ui.zone);
}
static Row focusRow(){
    Row items[kMaxRows];
    int n=rows(items),c=ui.cursor[ui.page];
    return n?items[settle(items,n,c<n?c:n-1,1)]:Row{RHeader,0};
}
static cam::Shot shot(){
    if(!ui.open)return cam::Off;
    if(ui.page!=PartPage&&ui.page!=Picker)return cam::Wide;
    constexpr cam::Shot of[]={cam::Body,cam::Head,cam::Paws,cam::Feet,cam::Tail};
    return of[ui.part];
}
static void paint(Painter& P){
    int i=ui.part;
    float body=ui.page==Picker?40+5*52+6+26+56:visibleRows()*34.f;
    float height=58+8+body+82+(ui.page==Picker?50:34);
    P.rect(4,6,kWidth,height,0x00000060,10);
    P.rect(0,0,kWidth,height,kPanel,8);
    P.rect(0,0,kWidth,58,kHead,8);
    P.rect(0,50,kWidth,8,kHead);
    P.rect(0,57,kWidth,2,kPink);P.rect(0,59,kWidth,1,kCyan);
    P.text(20,11.5f,"FURVERTS",24,0x2DE2E6B0);P.text(18,10,"FURVERTS",24,kPink); // neon, with a cyan ghost
    char crumb[128];
    switch(ui.page){
    case Wardrobe:snprintf(crumb,sizeof crumb,"Home");break;
    case PartPage:snprintf(crumb,sizeof crumb,"Home  >  %s",parts[i]);break;
    case Picker:{
        auto& p=draft.parts[i];
        const char* what=ui.kind==PZone?zoneLabel(i,p.source,ui.zone):ui.kind==PFace?furpack::faceRegion(faceHead(),ui.zone):"Fur strands";
        snprintf(crumb,sizeof crumb,"Home  >  %s  >  %s",parts[i],what);break;}
    case Presets:snprintf(crumb,sizeof crumb,"Home  >  Saved presets");break;
    default:crumb[0]=0;
    }
    P.text(18,36,crumb,15,kDim);
    const bool working=busy||pending||stopping;
    const char* status=working?(stopping?"Restoring":"Applying"):furpack::working?"Saving":saveFailed?"Not saved":active?"Wearing":"";
    if(status[0])P.text(kWidth-18,22,status,15,working||furpack::working||saveFailed?kWarn:kCyan,KEROSENE_TEXT_RIGHT|KEROSENE_TEXT_MIDDLE);
    float y=68;
    if(ui.page==Picker)drawPicker(P,y);else drawRows(P,y);
    P.rect(18,y+4,kWidth-36,1,kLine);
    wrapped(P,18,y+14,ui.page==Picker?pickerHint():rowHint(),15,0xCDB8DCFF,kWidth-36);
    y+=78;
    bool pad=ui.pad;
    if(ui.naming){
        float x=chip(P,18,y,pad?"A":"Enter","Save");
        x=chip(P,x,y,pad?"B":"Esc","Cancel");
        chip(P,x,y,pad?"X":"Backspace","Erase");
    }else if(ui.page==Picker){
        float x=chip(P,18,y,pad?"B":"Esc","Cancel");
        x=chip(P,x,y,pad?"X":"R","Stock");
        chip(P,x,y,pad?"A":"Enter","Choose");
        P.text(18,y+38,pad?"D-pad - colour,  LB / RB - page,  Y - group":
            "WASD - colour,  Q / E - page,  Tab - group",14,kDim,KEROSENE_TEXT_MIDDLE);
    }else{
        // Only the keys that do something on this row.
        const auto kind=focusRow().kind;
        const bool colour=kind==RZone||kind==RSection||kind==RStrands,choice=kind==RSource||kind==RVariant||kind==RLock||kind==RSlot;
        float x=18;
        if(!choice)x=chip(P,x,y,pad?"A":"Enter",kind==RPart||kind==RPresetsLink||colour?"Open":"Select");
        if(choice||colour)x=chip(P,x,y,pad?"D-pad":"A / D","Change");
        if(colour)x=chip(P,x,y,pad?"X":"R","Stock");
        chip(P,x,y,pad?"B":"Esc",ui.page==Wardrobe?"Close":"Back");
    }
}
static void KEROSENE_CALL draw(void*,const KeroHudFrameV1* frame){
    auto a=g_api;if(!a)return;
    bool editing=(frame->flags&KEROSENE_FRAME_EDITING)!=0;
    if(!ui.open && !editing)return;
    auto now=GetTickCount64();
    if(lastViseFrame && now-lastViseFrame<500)return; // VISE is drawing it
    lastFrame=now;
    KeroPainter p;p.a=a;p.c=a->context;
    paint(p);
}
static void VISE_CALL viseDraw(void*,const vise_draw_api_v1* d){
    if(!d || d->size<sizeof *d || !ui.open || menuOpen || d->viewport_height<=0)return;
    lastFrame=lastViseFrame=GetTickCount64();
    VisePainter p;p.d=d;p.k=d->viewport_height/1080.f;p.ox=p.oy=36*p.k;
    float w=0,h=0;d->measure_text(d->ctx,{"Hg",2},1.f,&w,&h);
    p.base=h>1?h:13.f;
    paint(p);
}
// Called from vise_plugin_init when VISE loads FURVERTS.asi.
static bool viseInit(const vise_host_api_v1* h){
    if(!h || h->abi_major!=VISE_ABI_MAJOR || h->abi_minor<4 ||
       h->size<offsetof(vise_host_api_v1,unregister_hud)+sizeof(h->unregister_hud))return false;
    int32_t present=0;
    if(h->query_capability(h->ctx,{"overlay_draw",12},&present)!=VISE_OK || !present)return false;
    if(h->register_hud(h->ctx,viseDraw,nullptr,&viseHud)!=VISE_OK){viseHud={};return false;}
    vhost=h;return true;
}
static void viseShutdown(const vise_host_api_v1* h){
    if(h && viseHud.id)h->unregister_hud(h->ctx,viseHud);
    viseHud={};vhost=nullptr;
}

static void KEROSENE_CALL onHotkey(void*,KeroHotkey,uint32_t event){
    if(event==KEROSENE_HOTKEY_DOWN)toggle();
}
// Call once from kerosene_addon_init, after get_data_dir.
static void init(const KeroseneApiV1* a){
    ui=State{};hud=0;hotkey=0;
    if(!KEROSENE_API_HAS(a,input_capture))return;
    auto c=a->context;
    reloadPalette();
    KeroHudDescV1 d{};
    d.size=sizeof d;d.id="studio";d.name="FURVERTS";
    d.description="The FURVERTS wardrobe editor. Open it with its hotkey or from its page in Kerosene.";
    d.width=kWidth;d.height=kHeight;d.anchor=KEROSENE_ANCHOR_TOP_LEFT;d.x=36;d.y=36;d.scale=1;
    d.redraw_hz=30;d.flags=KEROSENE_HUD_HIDE_IN_MENU;d.draw=draw;
    hud=a->hud_create(c,&d);
    if(hud)a->hud_set_visible(c,hud,0);
    KeroHotkeyDescV1 k{};
    k.size=sizeof k;k.id="studio";k.name="FURVERTS Key";
    k.description="Open or close the FURVERTS wardrobe editor.";
    // No default key or pad combo: each player picks one on the FURVERTS page or in Kerosene's hotkey settings.
    k.flags=KEROSENE_HOTKEY_KEEP_FROM_GAME|KEROSENE_HOTKEY_OFF_BY_DEFAULT;k.callback=onHotkey;
    hotkey=a->register_hotkey(c,&k);
    char msg[160];
    snprintf(msg,sizeof msg,"Studio: Kerosene widget %s, hotkey %s, VISE overlay %s, palette %s",
        hud?"ok":"refused",hotkey?"ok":"refused",viseHud.id?"ok":"unavailable",paletteLoaded?"loaded":"missing");
    writeLog(msg);
}
static void shutdown(){
#ifndef FURRY_SIM
    cam::shutdown();
#endif
    ui=State{};hud=0;hotkey=0;}
} // namespace screen
