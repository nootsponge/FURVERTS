// Offline test. Simulated entity, component blocks, key records and item database.
#define FURRY_SIM
#include <windows.h>
#include <cassert>
#include <type_traits>
#include <string>
#include "types.h"
struct VhPad {WORD buttons;BYTE leftTrigger,rightTrigger;};
static unsigned version=1794606036,wears=0,strips=0,rejectItem=0;
static bool assetResident=true,refuseWear=false,unconfirmedWear=false;
static std::string equipLog;
static uint8_t ped[256],model[640],meta[512],blocks[2][120],items[5][88],keys[5][48],worn[5][128];
alignas(8) static uint8_t slots[5][104],replacement[104];
static uint64_t rendered[5];
static bool replaceSlot=false;
static uint8_t*& material(int i){return *(uint8_t**)(blocks[i/3]+i%3*40+24);}
static uint64_t& liveTint(int i){return *(uint64_t*)(material(i)+0x50);}
uint32_t getGameVersion(){return version;}
void* getGameBase(){return nullptr;}
void logLine(const char*){}
void keyboardHandlerRegister(...){}
void keyboardHandlerUnregister(...){}
static int* fakeReads=nullptr;static int waitsLeft=0,waitCount=0;
static void(*onWait)()=nullptr;
void WAIT(int ms){waitCount++;if(onWait)onWait();if(fakeReads&&ms==250&&waitsLeft>0&&!--waitsLeft)++*fakeReads;}
static uint8_t* fakeDefinition(unsigned g,unsigned id){
    if(g==0)for(auto& d:items)if(*(uint32_t*)d==id)return d;
    return nullptr;
}
static void switchHead(uint32_t item);
static bool carTest=false;
static void replaceTestPiece(uint32_t item);
static bool realStrip=false;
static unsigned boxerWears=0,nakedWaits=0;
static void stripTest(const void* list);
static unsigned outfitEdits=0;static void wardrobeLoses();
static void removeTestPiece(unsigned item);
static void gameDresses(int i,uint32_t item,uint32_t cat);
static unsigned simCount=5;static uint8_t simHair[128];static uint8_t simTint[128];static bool hairStuck=false; // a sixth piece: his hair
static BOOL simulateWear(uint64_t lo,uint64_t hi){
    if(refuseWear)return FALSE;
    if(unconfirmedWear && uint32_t(lo)==0x6DF7E091)return TRUE;
    if(realStrip&&uint32_t(lo)==0x4BBE8720){gameDresses(0,0x4BBE8720,0x768BC00A);boxerWears++;return TRUE;}
    if(realStrip&&uint32_t(lo)==0xF1C72AB8){gameDresses(0,0xF1C72AB8,0x1D4C528A);wears++;return TRUE;}
    if(realStrip&&uint32_t(lo)==0xF2180BBE){gameDresses(3,0xF2180BBE,0xD7C6BADD);wears++;return TRUE;}
    if(realStrip&&uint32_t(lo)==0xBC75E802){gameDresses(2,0xBC75E802,0xB7174333);wears++;return TRUE;}
    if(uint32_t(lo)==0x4FDCECF8){
        if(!hairStuck){uint32_t h[2]={0x4FDCECF8,0x864B03AE};memcpy(simHair+80,h,8);uint32_t t[2]={0xCA00E972,0x83BC550A};memcpy(simTint+80,t,8);}
        return !hairStuck; // a style goes on with the stock colour
    }
    if(simCount==7&&uint32_t(lo)==0x09002D44){uint32_t t[2]={0x09002D44,0x83BC550A};memcpy(simTint+80,t,8);return TRUE;}
    if(carTest)replaceTestPiece(uint32_t(lo));
    switchHead(uint32_t(lo));
    for(int i=0;i<5;i++)if(*(uint32_t*)items[i]==uint32_t(lo)){
        if(replaceSlot && !i){
            replaceSlot=false;material(i)=replacement+8;
        }
        if(i==4)*(unsigned*)(meta+0x160)=simCount;
        rendered[i]=liveTint(i);
        memcpy(keys[i],&lo,8);memcpy(keys[i]+8,&hi,4);wears++;return TRUE;
    }
    return FALSE;
}
namespace vh {
template<class R> R invoke(uint64_t,Entity={}){
    if constexpr(std::is_same_v<R,Entity>)return Entity{1,2};
    else return 0x072B3FF4;
}
template<class R> R invoke(uint64_t,Entity,uint64_t lo,uint64_t hi,int){return simulateWear(lo,hi);}
template<class R> R invoke(uint64_t hash,Entity,unsigned item){
    assert(hash==0xD91AA37E72B91618ull);
    wardrobeLoses();
    if(item!=*(unsigned*)items[4]){assert(realStrip);removeTestPiece(item);return;}
    *(unsigned*)(meta+0x160)=4;
}
}
static size_t queries=0;
static SIZE_T countedQuery(const void* p,PMEMORY_BASIC_INFORMATION info,SIZE_T n){
    queries++;return VirtualQuery(p,info,n);
}
#define VirtualQuery countedQuery
#include "furverts.cpp"
#undef VirtualQuery
static void wardrobeLoses(){if(simOutfit&&simOutfit!=kUnsavedOutfit)outfitEdits++;}
static void replaceTestPiece(uint32_t item){
    for(auto set:{kMascot,kChase})for(int i=0;i<5;i++)if(set[i].item==item){
        memcpy(items[i],&item,4);memcpy(worn[i]+80,&item,4);
        memcpy(worn[i]+84,&identity[0][i].category,4);
    }
}
// The game took this piece off by itself: its entry no longer has an item or a category.
static void gameRemoves(int i){memset(worn[i]+80,0,8);}
static void stripTest(const void* list){wardrobeLoses();
    auto cats=*(const uint32_t* const*)list;auto n=((const uint32_t*)list)[2];
    for(unsigned c=0;c<n;c++)for(int i=0;i<5;i++)if(!memcmp(worn[i]+84,cats+c,4))gameRemoves(i);
}
static unsigned clothesRemoved=0;
static void removeTestPiece(unsigned item){
    if(simCount==7&&!memcmp(simHair+80,&item,4)){memset(simHair+80,0,8);return;}
    if(simCount==7&&!memcmp(simTint+80,&item,4)){memset(simTint+80,0,8);return;}
    for(int i=0;i<5;i++)if(!memcmp(worn[i]+80,&item,4)){gameRemoves(i);clothesRemoved++;return;}
    assert(!"removed a piece that is not worn");
}
static void gameDresses(int i,uint32_t item,uint32_t cat){
    memcpy(worn[i]+80,&item,4);memcpy(worn[i]+84,&cat,4);g_buildKey(keys[i],item,0,0x44E21C90);
}
static void gameWears(int i,const Piece& p){replaceTestPiece(p.item);g_buildKey(keys[i],p.item,0,p.pack);}
static void testModLinks(){
    namespace fs=std::filesystem;
    const auto root=fs::absolute(".tools/link-test-"+std::to_string(GetCurrentProcessId()));
    const auto real=root/"real",link=root/"link",base=link/"vodka";
    fs::create_directories(real/"vodka/mods");
    fs::create_directories(real/"other");
    constexpr DWORD flags=SYMBOLIC_LINK_FLAG_DIRECTORY|0x2;
    assert(CreateSymbolicLinkW(link.c_str(),real.c_str(),flags));
    furpack::noLinks(base/"mods/textures/furverts/face.dgtex",base);
    furpack::noLinks(base/"mods/textures/face.dgtex",link/"VODKA");
    bool refused=false;
    try{furpack::noLinks(base/"mods/textures/face.dgtex",link);}
    catch(const char* e){refused=strstr(e,"Linked mod folder:")!=nullptr;}
    assert(refused);
    const auto inner=base/"mods/linked";
    assert(CreateSymbolicLinkW(inner.c_str(),(real/"other").c_str(),flags));
    refused=false;
    try{furpack::noLinks(inner/"face.dgtex",base);}
    catch(const char* e){refused=strstr(e,"Linked mod folder:")!=nullptr;}
    assert(refused);
    refused=false;
    try{furpack::noLinks(root/"elsewhere",base);}
    catch(const char* e){refused=!strcmp(e,"Invalid mod folder");}
    assert(refused);
    assert(RemoveDirectoryW(inner.c_str()));
    assert(RemoveDirectoryW(link.c_str()));
    fs::remove_all(root);
    puts("PASS - link checks allow VODKA parent links but reject links inside it");
}
static void testPack(){
    using namespace furpack;
    Path data=".tools";
    if(!fs::exists(data/"regions-080/face-0.bin")){
        puts("SKIP - the files from setup are missing");return;
    }
    auto tmp=fs::absolute(data/("sim-pack-"+std::to_string(GetCurrentProcessId())));
    assert(fs::create_directory(tmp));
    auto mods=tmp/"mods";
    fs::copy(data/"regions-080",tmp/"regions-080",fs::copy_options::recursive);
    Plan p{};
    for(int j=0;j<5;j++){
        p.strand[0][j]=5;p.strand[1][j]=9;
    }
    for(auto& h:p.face)h[7]=10;
    enabled=true;
    try{
        publish(tmp,mods,{},false);
        for(int h=0;h<2;h++)assert(read(mods/assets[6+h].target)==makeAsset(data/"regions-080",6+h,{}));
        publish(tmp,mods,p,false);
        for(int h=0;h<2;h++){
            auto file=read(mods/assets[h+6].target),base=read(data/"regions-080"/assets[h+6].name);
            assert(file.size()==512+texBytes && !memcmp(base.data(),file.data(),512));
            int blocks=0;
            for(size_t i=0;i<texBytes;i+=8){
                if(!memcmp(&file[512+i],&base[512+i],8))continue;
                assert(memchr(&base[512+texBytes+2*i],8,16));blocks++;
            }
            assert(blocks>250 && blocks<3000);
            if(getenv("FURRY_EXPORT_TEST")!=nullptr)
                writeNew(data/("preview-"+std::to_string(h)+".dgtex"),file);
            printf("Iris %d changed %d BC1 blocks, all inside selection\n",h,blocks);
        }
        assert(!fs::exists(mods/assets[5].target));
        for(int i=0;i<5;i++){
            auto file=read(mods/assets[i].target),base=read(data/"regions-080"/assets[i].name);
            assert(stockPso(file));
            for(int k=0;k<2;k++){
                assert(word(file.data()+strandPos[i][k])==hair[k?9:5]);
                memcpy(file.data()+strandPos[i][k],base.data()+strandPos[i][k],4);
            }
            assert(!memcmp(base.data(),file.data(),file.size()-8));
        }
        for(auto& h:p.face)for(int j=0;j<14;j++)h[j]=uint8_t(j%13+1);
        p.face[1][0]=255;p.face[2][0]=40;
        publish(tmp,mods,p,false);
        auto mat=read(mods/assets[5].target);assert(stockPso(mat));
        auto saved=loadState(tmp/"regions-v1.dat");assert(!memcmp(&saved.plan,&p,sizeof p));
        assert(!exists(mods/assets[8].target));auto head=mods/assets[7].target;auto copy=read(head);
        auto other=mods/assets[0].target;auto first=read(other);
        fs::remove(head);writeNew(head,Bytes{1,2,3});
        bool refused=false;
        try{publish(tmp,mods,{},true);}catch(const char*){refused=true;}
        assert(refused && read(head).size()==3 && read(other)==first);
        fs::remove(head);writeNew(head,copy);
        publish(tmp,mods,{},true);
        for(auto& a:assets)assert(!fs::exists(mods/a.target));
        version=0;refused=false;
        try{publish(tmp,mods,p,false);}catch(const char*){refused=true;}
        version=kExpectedBuild;assert(refused);
        puts("PASS - 10 strand assignments, 3 BC1 templates, PSO readback, ownership, removal and build gate");
    }catch(const char* e){fprintf(stderr,"FAIL %s\n",e);exit(1);}
    if(tmp.parent_path()==fs::absolute(data) && tmp.filename().string().find("sim-pack-")==0)
        fs::remove_all(tmp);
}
alignas(8) static uint8_t extraHeads[2][104];
static void switchHead(uint32_t item){
    if(item==word(items[1]))return;
    int source=item==kMascot[1].item?0:item==zoneHeads[0].item?3:item==zoneHeads[1].item?4:-1;
    if(source<0)return;
    auto stock=stockFor(1,source);
    auto slot=source?extraHeads[source-3]:slots[1];
    if(!word(slot)){
        memcpy(slot,&item,4);
        *(uint64_t*)(slot+8)=0x1501+source;
        *(uint64_t*)(slot+0x58)=packedTint(stock);
    }
    material(1)=slot+8;
    memcpy(items[1],&item,4);memcpy(worn[1]+0x50,&item,4);
    memcpy(worn[1]+0x5c,&stock,7);
    *(uint64_t*)(worn[1]+0x10)=0x1201+source;
}
// Synthetic FPAL file: greys, warm, cool and green bands. No game data.
static void writePalette(const char* path,int flip=-1){
    std::string d(20+256*64*3+2,'\0');
    uint16_t head[4]={1,256,64,29};uint32_t tail[2]={kSuitPalette,kExpectedBuild};
    memcpy(&d[0],"FPAL",4);memcpy(&d[4],head,8);memcpy(&d[12],tail,8);
    for(int r=0;r<256;r++)for(int x=0;x<64;x++){
        uint8_t* p=(uint8_t*)&d[20+r*192+x*3];
        int v=x*4;
        if(r<64){p[0]=p[1]=p[2]=uint8_t(v);}
        else if(r<128){p[0]=uint8_t(v);p[1]=uint8_t(v/3);p[2]=0;}
        else if(r<192){p[0]=0;p[1]=uint8_t(v/3);p[2]=uint8_t(v);}
        else {p[0]=uint8_t(v/4);p[1]=uint8_t(v);p[2]=uint8_t(v/4);}
    }
    uint16_t check=0;
    for(size_t i=0;i<d.size()-2;i++)check=uint16_t(check*31+uint8_t(d[i]));
    memcpy(&d[d.size()-2],&check,2);
    if(flip>=0)d[flip]^=1;
    FILE* f=fopen(path,"wb");assert(f);fwrite(d.data(),1,d.size(),f);fclose(f);
}
// Two synthetic VISE pools, including two independent faces sharing a single data vector.
static void testFaces(){
    using namespace furpack;
    if(!fs::exists(".tools/regions-080/face-0.bin")){puts("SKIP - live face templates missing");return;}
    reset();
    snprintf(g_logDir,sizeof g_logDir,".tools");
    struct Span{uint64_t offset,length,key;};
    struct Pool{
        std::string rel;
        uint8_t metadata[168]{};
        Bytes pixels;
        std::vector<Span> spans;
        uint8_t pad[24]{};int reads=7;
    } pool[2];
    static_assert(offsetof(Pool,pixels)==200 && offsetof(Pool,spans)==224);
    std::vector<Pool*> pools={pool,pool+1};
    faceLive::simulated={uintptr_t(&pools),sizeof pools};
    atLaunch.face[0][6]=12;
    for(int h=0;h<3;h++){
        auto& p=pool[h!=0];
        p.rel=h?"data\\ttdb\\peds\\ttdb_peds_1_3.ttpf":"data\\ttdb\\peds\\ttdb_peds_2_3.ttpf";
        auto b=makeAsset(".tools/regions-080",6+h,atLaunch);
        faceAtLaunch[h]=digest(b);
        p.spans.push_back({p.pixels.size(),texBytes,wide(b.data()+16)});
        p.pixels.insert(p.pixels.end(),b.begin()+512,b.end());
    }
    auto original=pool[0].pixels,pair=pool[1].pixels;
    design=atLaunch;enabled=preview=true;draft=basic(0);
    pending=31;studioWorker(nullptr);assert(active);
    auto count=wears;
    draft.parts[1].locked=1;
    screen::setPick(screen::PFace,1,6,5);
    screen::setPick(screen::PFace,1,6,7);
    assert(pending==2);studioWorker(nullptr);
    assert(wears==count+2 && word(items[1])==kMascot[1].item && isLocked(applied.parts[1]));
    assert(faceLive::tracked==0&&faceLive::initialReads==7);
    faceLive::checkAfter=0;faceLive::reportReads();assert(faceLive::tracked==-1);
    auto expected=makeAsset(".tools/regions-080",6,design);
    assert(pool[0].pixels!=original && !memcmp(pool[0].pixels.data(),expected.data()+512,texBytes));
    pending=2;studioWorker(nullptr);assert(wears==count+2);
    screen::ui.kind=screen::PFace;screen::ui.part=1;screen::ui.zone=6;screen::ui.startValue=12;
    screen::cancelPick();assert(pending==2);studioWorker(nullptr);
    assert(pool[0].pixels==original);
    screen::setPick(screen::PFace,1,6,7);studioWorker(nullptr);
    // Launcher Texture cache at 1: one swap when VODKA reads again, one longer retry when it does not.
    SetEnvironmentVariableA("LARP_KEPT_MIPS_MB","512");assert(!faceLive::smallCache());
    {
        namespace fs=std::filesystem;
        auto root=fs::absolute(".tools/keep-test"),pack=root/"mods/textures/furverts";
        fs::remove_all(root);
        assert(!faceLive::askSmallCache(root.c_str()));                    // the launcher's value stays
        SetEnvironmentVariableA("LARP_KEPT_MIPS_MB",nullptr);
        assert(!faceLive::askSmallCache(root.c_str())&&!faceLive::smallCache()); // no painted head: nothing changes
        fs::create_directories(pack);fclose(fopen((pack/"Chase.dgtex").string().c_str(),"wb"));
        assert(faceLive::askSmallCache(root.c_str())&&faceLive::smallCache());
        assert(!faceLive::askSmallCache(root.c_str()));                    // once
        fs::remove_all(root);
    }
    SetEnvironmentVariableA("LARP_KEPT_MIPS_MB","1");assert(faceLive::smallCache());
    count=wears;fakeReads=&pool[0].reads;waitsLeft=6;
    screen::setPick(screen::PFace,1,6,8);studioWorker(nullptr);
    assert(wears==count+2&&pool[0].reads==8&&word(items[1])==kMascot[1].item);
    count=wears;fakeReads=nullptr;waitCount=0;
    screen::setPick(screen::PFace,1,6,9);studioWorker(nullptr);
    assert(wears==count+4&&waitCount<60&&word(items[1])==kMascot[1].item&&active&&isLocked(applied.parts[1]));
    assert(faceLive::stale);
    SetEnvironmentVariableA("LARP_KEPT_MIPS_MB",nullptr);assert(!faceLive::smallCache());
    for(int h=1;h<3;h++){
        for(int j=0;j<14;j++)design.face[h][j]=uint8_t(255-j);
        Bytes out;assert(faceLive::prepare(h,design,out));
        version=0;assert(!faceLive::commit(h,design,out));version=kExpectedBuild;
        auto& span=pool[1].spans[h-1];span.length--;
        assert(!faceLive::commit(h,design,out));span.length++;
        pool[1].pixels[span.offset]^=1;
        assert(!faceLive::commit(h,design,out));pool[1].pixels[span.offset]^=1;
        assert(faceLive::commit(h,design,out));
        if(h==1)assert(!memcmp(pair.data()+texBytes,pool[1].pixels.data()+texBytes,texBytes));
    }
    assert(pool[1].pixels!=pair);
    stopStudio();studioWorker(nullptr);
    assert(pool[0].pixels==original && pool[1].pixels==pair);
    Bytes out;assert(faceLive::prepare(0,design,out)&&faceLive::commit(0,design,out));
    faceLive::shutdown();assert(pool[0].pixels==original);
    faceLive::simulated={};reset();g_logDir[0]=0;
    puts("PASS - Live face: automatic head swap, coalescing, locks, three textures, shared pool, guards and Take Off");
}
// Live strands: a synthetic copy in its own pages, with validated neighbours and undo.
static void testLive(){
    furpack::Bytes b(40896);
    for(size_t k=0;k<b.size();k++)b[k]=uint8_t(k*131+7);
    memcpy(b.data(),"PSIN",4);
    for(int f=0;f<2;f++)memcpy(b.data()+furpack::strandPos[1][f],&furpack::hair[0],4);
    assert(furlive::shapeFrom(1,b));
    for(int i=0;i<5;i++)if(i!=1)furlive::shapes[i].size=0x7fffffff;
    furlive::shapesReady=true;
    auto mem=static_cast<uint8_t*>(VirtualAlloc(nullptr,65536,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    assert(mem);
    auto copy=mem+8192;
    memcpy(copy,b.data(),b.size());
    memset(b.data(),0,b.size()); // only the paged copy may match
    uint64_t loaded=uint64_t(uintptr_t(copy+0x50));memcpy(copy+16,&loaded,8); // the game's load pointer
    assert(furlive::scan());
    assert(furlive::foundCount[1]==1 && furlive::copies[1][0]==uintptr_t(copy));
    auto at=[&](int f){uint32_t v;memcpy(&v,copy+furpack::strandPos[1][f],4);return v;};
    uint32_t want[2]={furpack::hair[12],furpack::hair[0]};
    assert(furlive::set(1,want)==1 && at(0)==furpack::hair[12] && at(1)==furpack::hair[0]);
    assert(furlive::set(1,want)==0 && furlive::written(1));
    uint32_t foreign[2]={0x12345678,furpack::hair[0]};
    assert(furlive::set(1,foreign)==0 && at(0)==furpack::hair[12]);
    furlive::restore();
    assert(at(0)==furpack::hair[0] && !furlive::written(1));
    copy[furpack::strandPos[1][0]-1]^=1;
    assert(furlive::set(1,want)==-1 && at(0)==furpack::hair[0]);
    VirtualFree(mem,0,MEM_RELEASE);
    furlive::shapesReady=false;memset(furlive::copies,0,sizeof furlive::copies);memset(furlive::shapes,0,sizeof furlive::shapes);
    puts("PASS - live strands: found in memory, preset-only writes, neighbour check, restore");
}
static void testScreen(){
    using namespace screen;
    char path[600];snprintf(path,sizeof path,"sim-%lu-palette.bin",GetCurrentProcessId());
    writePalette(path,500);assert(!loadPalette(path)&&!paletteLoaded);
    writePalette(path);assert(loadPalette(path)&&paletteLoaded);remove(path);
    assert(colours[10].group==Neutral && colours[100].group==Warm && colours[150].group==Cool && colours[220].group==Cool);
    assert(colours[100].r==29*4 && colours[100].g==29*4/3 && colours[255].group==All);
    draft=applied=basic(0);enabled=preview=true;pending=0;active=busy=stopping=false;furpack::design=furpack::saved={};
    ui=State{};show();assert(ui.open && ui.page==Wardrobe && ui.cursor[Wardrobe]==1 && rowCount()==10);
    ui.naming=true;press(Right);press(Up);assert(!strcmp(ui.edit.text,"B"));
    press(Left);for(int i=0;i<24;i++)appendName('w');assert(strlen(ui.edit.text)==20);
    press(Back);assert(!ui.naming&&ui.open);
    press(Up);assert(ui.cursor[Wardrobe]==9);              // wraps, skipping the SUIT header
    press(Down);assert(ui.cursor[Wardrobe]==1);
    press(Right);assert(draft.parts[1].source==0);
    press(Left);assert(draft.parts[0].source==0);
    for(int k=0;k<5;k++)press(Down);assert(ui.cursor[Wardrobe]==7); // Tail, then past the WEAR header
    pending=0;ui.cursor[Wardrobe]=2;press(Accept);
    assert(ui.page==PartPage && ui.part==0 && ui.cursor[PartPage]==1 && rowCount()==12);
    press(Down);press(Accept);assert(draft.parts[0].locked && applied.parts[0].locked);
    press(Down);assert(ui.cursor[PartPage]==4);              // past the COLOURS header
    const auto stock=stockFor(0,0);
    press(Accept);assert(ui.page==Picker && ui.kind==PZone && ui.startValue==stock.row[0] && list[ui.pick]==stock.row[0]);
    press(Right);assert(draft.parts[0].rows[0]==stock.row[0]+1 && draft.parts[0].palette==1 && pending);
    press(Down);assert(draft.parts[0].rows[0]==stock.row[0]+1+kCols);
    press(Back);assert(ui.page==PartPage && !memcmp(draft.parts[0].rows,stock.row,3) && !draft.parts[0].palette);
    press(Accept);press(Tab);assert(ui.group==Warm && listCount==64);
    for(int k=0;k<listCount;k++)assert(colours[list[k]].group==Warm);
    assert(draft.parts[0].rows[0]==list[0]);
    press(Right);press(Right);press(Accept);
    assert(ui.page==PartPage && draft.parts[0].rows[0]==66 && draft.parts[0].palette==1);
    press(Accept);press(TabBack);assert(ui.group==All && listCount==256 && list[ui.pick]==66);
    press(PageDown);assert(list[ui.pick]==106);press(PageDown);press(PageDown);press(PageDown);
    press(PageDown);press(PageDown);assert(ui.pick==240);press(PageDown);assert(ui.pick==240);
    press(PageUp);assert(ui.pick==200);
    press(Stock);assert(!memcmp(draft.parts[0].rows,stock.row,3) && !draft.parts[0].palette && list[ui.pick]==stock.row[0]);
    press(Accept);
    press(Right);assert(draft.parts[0].rows[0]==uint8_t(stock.row[0]+1));
    press(Right,true);assert(draft.parts[0].rows[0]==uint8_t(stock.row[0]+17));
    press(Stock);assert(!memcmp(draft.parts[0].rows,stock.row,3) && !draft.parts[0].palette); // R on a colour row
    press(Right);ui.cursor[PartPage]=8;press(Right);assert(furpack::design.strand[0][0]==1); // strands, then the reset
    furpack::design.strand[0][4]=2;press(Down);assert(ui.cursor[PartPage]==10);press(Accept);
    assert(!memcmp(draft.parts[0].rows,stock.row,3) && !draft.parts[0].palette && !furpack::design.strand[0][0]);
    assert(furpack::design.strand[0][4]==2);furpack::design.strand[0][4]=0;                 // other parts stay
    ui.cursor[PartPage]=11;press(Accept);assert(ui.page==Wardrobe);
    // Slots that change nothing are hidden: Apex body slot 2, Mascot and Chase tail slot 3.
    draft.parts[0].source=2;ui.part=0;enter(PartPage);assert(rowCount()==11);
    draft.parts[0].source=0;ui.part=4;enter(PartPage);assert(rowCount()==11);
    draft.parts[4].source=2;assert(rowCount()==12);draft.parts[4].source=0;ui.page=Wardrobe;
    int order[]={1,0,2,4,3};
    for(int i=0;i<5;++i){
        ui.cursor[Wardrobe]=i+1;press(Accept);assert(ui.part==order[i]);
        press(Left);assert(draft.parts[ui.part].source==1);
        press(Left);assert(draft.parts[ui.part].source==0);press(Back);
    }
    // Closing in the picker cancels the preview.
    enabled=true;ui.part=4;enter(PartPage);ui.cursor[PartPage]=5;
    auto before=draft.parts[4];press(Accept);assert(ui.page==Picker);press(Right);hide();
    assert(!ui.open && !memcmp(&draft.parts[4],&before,sizeof before));
    press(Down);assert(ui.cursor[PartPage]==5); // Ignored while closed.
    paletteLoaded=false;show();ui.part=0;enter(PartPage);ui.cursor[PartPage]=4;press(Accept);press(Tab);assert(ui.group==All);
    hide();
    // The local export from palette.py, when present, must load.
    if(GetFileAttributesA(".tools\\palette-vibrant.bin")!=INVALID_FILE_ATTRIBUTES){
        assert(loadPalette(".tools\\palette-vibrant.bin") && rgba(0)==0x151515FF);
        puts("PASS - local palette export loads");
    }
    // Head: expression, strands and face paint on one page.
    draft=applied=basic(0);enabled=preview=true;pending=0;furpack::design=furpack::saved={};forgetLook();
    show();ui.cursor[Wardrobe]=1;press(Accept);
    assert(ui.page==PartPage && ui.part==1 && rowCount()==26 && ui.cursor[PartPage]==1);
    // Expression: Mascot usual style is 0, Chase 4; style 8 (no ears) only on Chase-mesh heads.
    assert(headStyle(1,draft.parts[1])==0 && styleCode(draft.parts[1])==0);
    press(Down);press(Right);assert(headStyle(1,draft.parts[1])==1 && validSuit(draft));
    assert(wornPiece(1,draft.parts[1]).pack==kHeadStyles[1] && wornPiece(1,draft.parts[1]).item==kMascot[1].item);
    press(Left);press(Left);assert(headStyle(1,draft.parts[1])==8 && wornPiece(1,draft.parts[1]).pack==0x04400361);
    press(Down);press(Accept);assert(isLocked(draft.parts[1]) && headStyle(1,draft.parts[1])==8);
    press(Accept);assert(!isLocked(draft.parts[1]) && headStyle(1,draft.parts[1])==8);
    {auto s=draft;s.parts[0].locked=2;assert(!validSuit(s));s=draft;s.parts[1].locked=1|10<<1;assert(!validSuit(s));
     s=draft;s.parts[1].source=2;s.parts[1].locked=9<<1;assert(!validSuit(s));s.parts[1].locked=8<<1;assert(validSuit(s));}
    ui.cursor[PartPage]=2;press(Right);assert(headStyle(1,draft.parts[1])==0 && styleCode(draft.parts[1])==0); // wraps to usual
    ui.cursor[PartPage]=1;press(Right);assert(draft.parts[1].source==1 && styleCode(draft.parts[1])==0);
    assert(headStyle(1,draft.parts[1])==4 && wornPiece(1,draft.parts[1]).pack==kChase[1].pack);
    ui.cursor[PartPage]=2;press(Right);assert(headStyle(1,draft.parts[1])==5 && styleCode(draft.parts[1])==6);
    ui.cursor[PartPage]=1;press(Right);assert(draft.parts[1].source==0 && styleCode(draft.parts[1])==0);
    ui.cursor[PartPage]=22;press(Right);assert(furpack::design.strand[0][1]==1);            // Fox mesh strands
    press(Left);press(Left);assert(furpack::design.strand[0][1]==furpack::kStrandColours-1);
    press(Accept);assert(ui.page==Picker && ui.kind==PStrand && listCount==furpack::kStrandColours);
    press(Stock);assert(furpack::design.strand[0][1]==0);press(Right);assert(furpack::design.strand[0][1]==1);
    press(Back);assert(ui.page==PartPage && furpack::design.strand[0][1]==furpack::kStrandColours-1);
    assert(furpack::unsaved()==1);
    ui.cursor[PartPage]=1;press(Right);press(Right);assert(draft.parts[1].source==0 && rowCount()==26);
    ui.cursor[PartPage]=12;                                                                 // Brows and eye rims
    press(Right);press(Right);assert(furpack::design.face[0][5]==2);
    press(Left,true);assert(furpack::design.face[0][5]==242);
    press(Accept);assert(ui.page==Picker && ui.kind==PFace && listCount==256 && list[ui.pick]==242);
    press(Right);assert(furpack::design.face[0][5]==243);
    press(Tab);assert(ui.group==Warm && listCount>20);
    for(int k=0;k<listCount;k++)assert(pickGroup(PFace,list[k],1)==Warm && !pickNone(PFace,list[k]));
    press(Accept);assert(ui.page==PartPage && furpack::unsaved()==2);
    pending=0;draft.parts[1].palette=1;draft.parts[1].rows[0]=57;furpack::design.face[1][3]=9;
    ui.cursor[PartPage]=24;press(Accept);                                                   // one reset for the whole head
    for(int j=0;j<14;j++)assert(!furpack::design.face[0][j]);
    assert(pending && !draft.parts[1].palette && !furpack::design.strand[0][1] && furpack::design.face[1][3]==9);
    furpack::design.face[1][3]=0;assert(!furpack::unsaved());
    ui.cursor[PartPage]=20;press(Down);assert(ui.cursor[PartPage]==22);                     // past FUR STRANDS
    press(Down);assert(ui.cursor[PartPage]==24);ui.cursor[PartPage]=22;                     // past the divider
    press(PageDown);assert(ui.cursor[PartPage]==25);press(Down);assert(ui.cursor[PartPage]==1);
    press(Up);assert(ui.cursor[PartPage]==25);
    // Only the head tint that works is listed, and every colour says what it does without extra talk.
    assert(zoneUsed(1,0,0)&&!zoneUsed(1,0,1)&&!zoneUsed(1,1,2));
    memset(furpack::faceAtLaunch,1,sizeof furpack::faceAtLaunch);SetEnvironmentVariableA("LARP_KEPT_MIPS_MB","0");
    for(int c=0;c<26;c++){
        ui.cursor[PartPage]=c;assert(strlen(rowHint())>0||focusRow().kind==RBack);
        assert(!strstr(rowHint(),"as you move")&&!strstr(rowHint(),"now"));
    }
    for(int j=0;j<14;j++)for(int q=0;q<j;q++)assert(strcmp(faceHint(j),faceHint(q)));
    memset(furpack::faceAtLaunch,0,sizeof furpack::faceAtLaunch);SetEnvironmentVariableA("LARP_KEPT_MIPS_MB",nullptr);
    assert(shot()==cam::Head);press(Back);assert(shot()==cam::Wide);
    ui.part=3;enter(PartPage);assert(shot()==cam::Feet);
    {char t[64];
     colourName(t,64,PFace,0,1);assert(!strcmp(t,"Stock"));colourName(t,64,PFace,5,1);assert(!strcmp(t,"Orange"));
     colourName(t,64,PFace,14,1);assert(!strcmp(t,"Grey 1"));colourName(t,64,PFace,26,1);assert(!strcmp(t,"Ivory"));
     colourName(t,64,PFace,40,1);assert(!strcmp(t,"Deep red"));colourName(t,64,PFace,255,1);assert(!strcmp(t,"Dusky crimson"));
     colourName(t,64,PStrand,9,1);assert(!strcmp(t,"Blue"));colourName(t,64,PZone,255,0);assert(!strcmp(t,"Off"));}
    assert(furpack::faceRgb(0)==0 && furpack::faceRgb(5)==furpack::rgb[5] && furpack::faceRgb(26)==0xfff6e5);
    assert(furpack::faceRgb(14)==0x101010 && furpack::faceRgb(25)==0xeaeaea && furpack::faceRgb(40)==0x590000);
    for(int v=1;v<256;v++)assert(furpack::faceRgb(v)!=0 || v==0);
    {furpack::Plan q{};q.face[2][13]=255;assert(furpack::valid(q));q.strand[1][4]=14;assert(!furpack::valid(q));}
    hide();
    // The style pack reaches the wear key; restore keeps the style choice.
    draft=basic(0);draft.parts[1].locked=1|9<<1;applied=draft;pending=31;enabled=true;studioWorker(nullptr);
    assert(active && word(keys[1])==kMascot[1].item && word(keys[1]+4)==0x04400361);
    stopStudio();assert(draft.parts[1].locked==9<<1);studioWorker(nullptr);assert(!active);
    {char t[64];Part q{};q.source=1;styleText(t,sizeof t,1,q);assert(!strcmp(t,"Angry"));
     q.locked=9<<1;styleText(t,sizeof t,1,q);assert(!strcmp(t,"No ears"));}
    furpack::design=furpack::saved={};
    // VISE overlay path: a fake host and draw table. Every primitive must land inside the viewport.
    static vise_hud_fn hudFn=nullptr;
    static int calls=0,outside=0,texts=0;
    static FILE* svg=nullptr; // FURRY_SVG=<folder> writes each drawn page as SVG for a visual check
    auto col=[](float r,float g,float b,float a){static char t[48];snprintf(t,sizeof t,"rgba(%d,%d,%d,%.2f)",int(r*255),int(g*255),int(b*255),a);return (const char*)t;};
    static decltype(col) colour=col;
    vise_host_api_v1 host{};host.size=sizeof host;host.abi_major=VISE_ABI_MAJOR;host.abi_minor=10;
    host.query_capability=[](void*,vise_str_view_t n,int32_t* out){*out=n.len==12;return VISE_OK;};
    host.register_hud=[](void*,vise_hud_fn fn,void*,vise_handle_t* h){hudFn=fn;*h={1,1};return VISE_OK;};
    host.unregister_hud=[](void*,vise_handle_t){hudFn=nullptr;return VISE_OK;};
    assert(viseInit(&host) && hudFn && viseHud.id);
    vise_draw_api_v1 d{};d.size=sizeof d;d.viewport_width=2560;d.viewport_height=1440;
    d.draw_rect=[](void*,float x,float y,float w,float h,float r,float g,float b,float a,float rad){
        calls++;if(x<0||y<0||x+w>2560||y+h>1440||w<0||h<0)outside++;
        if(svg)fprintf(svg,"<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' rx='%.1f' fill='%s'/>\n",x,y,w,h,rad,colour(r,g,b,a));};
    d.draw_rect_outline=[](void*,float x,float y,float w,float h,float r,float g,float b,float a,float rad,float t){
        calls++;if(x<0||y<0||x+w>2560||y+h>1440)outside++;
        if(svg)fprintf(svg,"<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' rx='%.1f' fill='none' stroke='%s' stroke-width='%.1f'/>\n",x,y,w,h,rad,colour(r,g,b,a),t);};
    d.draw_line=[](void*,float x0,float y0,float x1,float y1,float r,float g,float b,float a,float t){calls++;if(x0<0||y0<0)outside++;
        if(svg)fprintf(svg,"<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s' stroke-width='%.1f'/>\n",x0,y0,x1,y1,colour(r,g,b,a),t);};
    d.draw_text=[](void*,float x,float y,vise_str_view_t t,float s,float r,float g,float b,float a,int32_t){
        calls++;texts++;if(x<0||y<0||x>2560||y>1440||s<=0||!t.len)outside++;
        if(svg){fprintf(svg,"<text x='%.1f' y='%.1f' font-family='Segoe UI,Arial' font-size='%.1f' fill='%s' textLength='%.1f' lengthAdjust='spacingAndGlyphs'>",
            x,y+s*13*0.8f,s*13,colour(r,g,b,a),7*s*t.len*0.92f);
            for(size_t k=0;k<t.len;k++){char ch=t.data[k];if(ch=='<')fputs("&lt;",svg);else if(ch=='>')fputs("&gt;",svg);else if(ch=='&')fputs("&amp;",svg);else fputc(ch,svg);}
            fputs("</text>\n",svg);}};
    d.measure_text=[](void*,vise_str_view_t t,float s,float* w,float* h){*w=7*s*t.len;*h=13*s;};
    hudFn(nullptr,&d);assert(!calls);              // closed: nothing drawn
    show();ui.part=1;
    for(Page pg:{Wardrobe,PartPage,Presets}){enter(pg);calls=texts=0;hudFn(nullptr,&d);assert(calls>20&&texts>8&&!outside);}
    for(int c=0;c<26;c++){ui.cursor[PartPage]=c;ui.page=PartPage;calls=0;hudFn(nullptr,&d);assert(calls>20&&!outside);}
    ui.cursor[PartPage]=10;press(Accept);calls=0;hudFn(nullptr,&d);assert(ui.page==Picker && ui.kind==PFace && calls>80 && !outside);
    press(Back);ui.cursor[PartPage]=22;press(Accept);calls=0;hudFn(nullptr,&d);assert(ui.kind==PStrand && calls>30 && !outside);
    press(Back);ui.part=0;enter(PartPage);ui.cursor[PartPage]=4;press(Accept);calls=0;hudFn(nullptr,&d);
    assert(ui.page==Picker && ui.kind==PZone && calls>80 && !outside && lastViseFrame);
    paletteLoaded=false;calls=0;hudFn(nullptr,&d);assert(calls>80 && !outside);
    if(auto dir=getenv("FURRY_SVG")){
        loadPalette(".tools\\palette-vibrant.bin");
        auto shot=[&](const char* name){
            char f[600];snprintf(f,sizeof f,"%s\\%s.svg",dir,name);
            svg=fopen(f,"w");assert(svg);
            fputs("<svg xmlns='http://www.w3.org/2000/svg' width='800' height='1100' style='background:#3a4a3a'>\n",svg);
            hudFn(nullptr,&d);fputs("</svg>\n",svg);fclose(svg);svg=nullptr;
        };
        d.viewport_height=1080;d.viewport_width=1920;
        furpack::design.face[0][5]=150;furpack::design.strand[0][1]=5;enabled=true;preview=true;
        hide();show();shot("1-home");
        ui.cursor[Wardrobe]=1;press(Accept);shot("2-head");
        ui.cursor[PartPage]=13;shot("3-head-face");
        ui.cursor[PartPage]=22;shot("4-head-strands");
        ui.cursor[PartPage]=13;press(Accept);shot("5-picker-face");press(Back);
        ui.cursor[PartPage]=22;press(Accept);shot("6-picker-strand");press(Back);
        ui.cursor[PartPage]=5;press(Accept);shot("7-picker-live");press(Back);
        press(Back);ui.part=3;enter(PartPage);shot("8-feet");enter(Presets);shot("9-presets");
        furpack::design={};
    }
    hide();viseShutdown(&host);assert(!hudFn && !viseHud.id);
    draft=applied=basic(0);enabled=preview=false;pending=0;forgetLook();
    puts("PASS - studio screen pages, sources, lock, picker groups, pages, stock, cancel and palette file checks");
}
static void testLook(){
    // Each suit remembers its own colours, part by part, and the look survives a restart.
    forgetLook();draft=basic(0);enabled=preview=true;pending=0;active=busy=stopping=false;furpack::initial=false;
    furpack::design=furpack::saved={};
    for(int i=0;i<5;i++){
        change((void*)intptr_t(i*6+3),40+i);if(draft.parts[i].palette==0)draft.parts[i].palette=1;
        draft.parts[i].locked|=1;auto mine=draft.parts[i];
        change((void*)intptr_t(i*6),1);
        assert(draft.parts[i].source==1&&isLocked(draft.parts[i])&&!memcmp(draft.parts[i].rows,stockFor(i,1).row,3)&&!draft.parts[i].palette);
        change((void*)intptr_t(i*6+3),90+i);auto chase=draft.parts[i];
        change((void*)intptr_t(i*6),0);assert(!memcmp(&draft.parts[i],&mine,sizeof mine));
        change((void*)intptr_t(i*6),1);assert(!memcmp(&draft.parts[i],&chase,sizeof chase));
        change((void*)intptr_t(i*6),0);
    }
    auto look=draft;
    startSuit(1);assert(draft.parts[0].source==1&&draft.parts[0].rows[0]==90);
    startSuit(3);assert(!memcmp(&draft,&look,sizeof look));
    char keep[sizeof g_logDir];memcpy(keep,g_logDir,sizeof keep);
    snprintf(g_logDir,sizeof g_logDir,"sim-%lu-",GetCurrentProcessId());
    char path[600];assert(lookPath(path));
    draft=basic(0);forgetLook();startAutosave();
    autosave(1000);autosave(9000);assert(GetFileAttributesA(path)==INVALID_FILE_ATTRIBUTES); // nothing changed: nothing written
    draft=look;autosave(10000);autosave(12000);assert(GetFileAttributesA(path)==INVALID_FILE_ATTRIBUTES);
    autosave(13500);assert(GetFileAttributesA(path)!=INVALID_FILE_ATTRIBUTES&&!saveFailed);
    draft=basic(1);assert(loadLook()&&draft.parts[0].rows[0]==40&&!isLocked(draft.parts[0]));
    assert(!memcmp(draft.parts[2].rows,look.parts[2].rows,3)&&draft.parts[4].source==0);
    FILE* f=fopen(path,"r+b");assert(f);fseek(f,12,SEEK_SET);fputc(7,f);fclose(f);
    draft=basic(1);assert(!loadLook()&&draft.parts[0].source==1);                 // damaged file: ignored
    remove(path);memcpy(g_logDir,keep,sizeof keep);
    draft=applied=basic(0);forgetLook();pending=0;enabled=preview=false;
    puts("PASS - look: each suit keeps its colours, saves by itself, damaged file ignored");
}
static void testCamera(){
    using namespace cam;
    Body3 b{v3(100,200,30),v3(0,1,0),v3(100,200,30.7f),v3(100,200,29.1f),true};
    // Where does a point land in the picture? -1..1 across and up, for a 16:9 window.
    auto seen=[](const Frame& f,Vector3 p,float& x,float& y){
        float pitch,yaw;angles(f,pitch,yaw);pitch*=0.01745329f;yaw*=0.01745329f;
        auto d=plus(p,f.at,-1);
        Vector3 fw=v3(-std::sin(yaw)*std::cos(pitch),std::cos(yaw)*std::cos(pitch),std::sin(pitch)),rt=v3(std::cos(yaw),std::sin(yaw),0);
        Vector3 up=v3(rt.y*fw.z-rt.z*fw.y,rt.z*fw.x-rt.x*fw.z,rt.x*fw.y-rt.y*fw.x);
        auto dot=[](Vector3 a,Vector3 c){return a.x*c.x+a.y*c.y+a.z*c.z;};
        float z=dot(d,fw),t=std::tan(f.fov*0.5f*0.01745329f);
        x=dot(d,rt)/(z*t*1.7778f);y=dot(d,up)/(z*t);return z>0.2f;
    };
    float x,y;
    for(float turn:{0.f,1.1f,2.9f,-2.f}){
        b.forward=v3(std::sin(turn),std::cos(turn),0);
        auto in=[&](Shot s,Vector3 p){assert(seen(frameFor(s,b),p,x,y));assert(x>-0.45f&&x<0.95f&&y>-0.98f&&y<0.98f);};
        in(Wide,v3(100,200,29));in(Wide,v3(100,200,31.05f));             // feet to ears
        in(Head,v3(100,200,30.55f));in(Head,v3(100,200,31));
        in(Body,v3(100,200,29.8f));in(Body,v3(100,200,30.5f));in(Paws,v3(100,200,29.8f));
        in(Tail,plus(v3(100,200,29.8f),b.forward,-0.3f));
        auto f=frameFor(Head,b);auto d=plus(f.at,b.origin,-1);assert(d.x*b.forward.x+d.y*b.forward.y>1); // in front
        f=frameFor(Tail,b);d=plus(f.at,b.origin,-1);assert(d.x*b.forward.x+d.y*b.forward.y<-1);           // behind
        in(Feet,v3(100,200,29.05f));
    }
    // On his back: from past the soles, low, looking at them.
    b.head=v3(100.f,198.6f,29.2f);b.foot=v3(100,200.2f,29.15f);assert(lyingDown(b));
    auto f=frameFor(Feet,b);assert(f.at.y>b.foot.y+1&&f.at.z<b.foot.z+0.7f&&seen(f,b.foot,x,y)&&x>-0.45f&&x<0.95f&&std::fabs(y)<0.5f);
    // Lying down takes three seconds here. The camera holds still all that time, then moves once, and breathing does not move it.
    {
        Director d;Body3 up{v3(100,200,30),v3(0,1,0),v3(100,200,30.7f),v3(100,200,29.1f),true};
        unsigned long long t=1000;int moves=0;Vector3 last{};
        auto step=[&](Shot want,const Body3& p,bool going){t+=16;d.aim(want,p,t,going);if(apart(d.goal.at,last)>0.001f){moves++;last=d.goal.at;}};
        for(int k=0;k<100;k++)step(Wide,up,false);
        assert(moves==1&&d.shot==Wide);
        for(int k=0;k<190;k++){
            float q=k/190.f,wobble=0.4f*std::sin(k*0.2f);
            Body3 p=up;p.origin=plus(up.origin,v3(0,-0.6f*q+wobble,-0.7f*q));
            p.head=plus(up.head,plus(b.head,up.head,-1),q);p.head.y+=wobble;p.foot=plus(up.foot,plus(b.foot,up.foot,-1),q);p.foot.y+=wobble;
            step(Feet,p,true);
        }
        assert(moves==1&&d.shot==Wide);
        for(int k=0;k<200;k++){Body3 p=b;p.head.z+=0.01f*std::sin(k*0.1f);p.foot.z+=0.01f*std::sin(k*0.1f);step(Feet,p,true);}
        assert(moves==2&&d.shot==Feet&&lyingDown(b));
        // Leaving: it goes to the next part at once, framed for him standing, and does not chase him getting up.
        for(int k=0;k<190;k++){
            float q=1-k/190.f;Body3 p=up;p.origin=plus(up.origin,v3(0,-0.6f*q,-0.7f*q));
            p.head=plus(up.head,plus(b.head,up.head,-1),q);p.foot=plus(up.foot,plus(b.foot,up.foot,-1),q);step(Tail,p,false);
        }
        for(int k=0;k<100;k++)step(Tail,up,false);
        assert(moves==3&&d.shot==Tail);
        // He cannot lie down here: his feet from in front, once the time is up.
        for(int k=0;k<50;k++)step(Feet,up,true);assert(moves==3);
        for(int k=0;k<50;k++)step(Feet,up,false);assert(moves==4&&d.shot==Feet);
    }
    b.bones=false;assert(!lyingDown(b));
    auto a=frameFor(Wide,b),c=frameFor(Head,b);assert(apart(ease(a,c,0).at,a.at)<0.001f&&apart(ease(a,c,1).at,c.at)<0.001f);
    puts("PASS - camera: every part in the free side of the picture, tail from behind, soles from below, still while he moves");
}
static void testHair(){
    constexpr uint32_t his=0x4FDCECF8,cut=0xCCE8414E,cat=0x864B03AE;
    char keep[sizeof g_logDir];memcpy(keep,g_logDir,sizeof keep);
    char dir[MAX_PATH],path[600];assert(GetTempPathA(sizeof dir,dir));
    snprintf(g_logDir,sizeof g_logDir,"%sfurry-hair-%lu-",dir,GetCurrentProcessId());assert(hairPath(path));
    auto noted=[&]{return GetFileAttributesA(path)!=INVALID_FILE_ATTRIBUTES;};
    auto has=[]{return word(simHair+80);};
    auto give=[&](uint32_t item){uint32_t h[2]={item,cat};memcpy(simHair+80,h,8);};
    static WornComp seen[kMaxComps];
    shutdownStudio();loadHair();enabled=realStrip=true;simulatedCabin=false;g_savedOutfit.clear();g_outfitSaved=false;
    furpack::design={};faceLive::shutdown();
    auto e=blocks[1]+80;*(uintptr_t*)e=uintptr_t(simHair);*(uintptr_t*)(e+8)=0;
    static uint8_t extra[120];*(uintptr_t*)(meta+0x168+16)=uintptr_t(extra);*(uintptr_t*)extra=uintptr_t(simTint);
    simCount=7;*(unsigned*)(meta+0x160)=7;
    constexpr uint32_t dye=0x09002D44;uint32_t dyed[2]={dye,kHairColour};
    auto colour=[]{return word(simTint+80);};memcpy(simTint+80,dyed,8);
    for(int i=0;i<5;i++)gameWears(i,piece(i,0));
    gameRemoves(1);give(his);
    assert(readWorn(seen,kMaxComps,true,true)==6);                       // polled along with the clothes
    static int bald;bald=0;constexpr uint32_t mine=0xE251A9C6;
    for(int s=0;s<2;s++){                                               // both suits, his saved outfit never edited
        simOutfit=mine;outfitEdits=0;
        draft=basic(s);pending=31;studioWorker(nullptr);assert(active&&!has()&&noted()&&hisHair.count==1&&!outfitEdits);
        for(int k=0;k<3;k++)studioWorker(nullptr);assert(active&&!has());
        onWait=[]{if(!word(simHair+80)&&!word(worn[1]+80))bald++;};
        stopStudio();studioWorker(nullptr);onWait=nullptr;
        assert(colour()==dye);
        assert(!active&&has()==his&&!noted()&&!hisHair.count&&!outfitEdits&&simOutfit==mine);
    }
    simOutfit=0;
    // The game gives it back while the suit is on: hidden again, but not for ever.
    draft=basic(1);pending=31;studioWorker(nullptr);
    give(his);studioWorker(nullptr);assert(!has());
    for(int k=0;k<40;k++){give(his);studioWorker(nullptr);}
    assert(active&&has()==his&&hairHides==20);
    stopStudio();studioWorker(nullptr);assert(has()==his&&!noted());
    // A new haircut while the suit is on is the one that is noted.
    draft=basic(1);pending=31;studioWorker(nullptr);give(cut);studioWorker(nullptr);
    assert(!has()&&hisHair.count==1&&hisHair.piece[0].item==cut);
    give(cut);stopStudio();studioWorker(nullptr);assert(has()==cut&&!noted());
    // No key for this style, or nowhere to note it: it stays on, the suit still works.
    give(his);rejectItem=his;draft=basic(1);pending=31;studioWorker(nullptr);assert(active&&has()==his&&!noted());
    stopStudio();studioWorker(nullptr);rejectItem=0;assert(!active&&has()==his);
    char at[sizeof g_logDir];memcpy(at,g_logDir,sizeof at);strcpy(g_logDir,"Z:\\no such folder\\x\\");
    draft=basic(1);pending=31;studioWorker(nullptr);assert(active&&has()==his&&!hisHair.count);
    stopStudio();studioWorker(nullptr);memcpy(g_logDir,at,sizeof at);assert(!active&&has()==his);
    // It does not go back at first: clothes still come back, and it is tried again.
    draft=basic(1);pending=31;studioWorker(nullptr);assert(!has());
    hairStuck=true;stopStudio();studioWorker(nullptr);assert(!active&&!g_outfitSaved&&!has()&&noted()&&hairOwed());
    hairStuck=false;studioWorker(nullptr);assert(has()==his&&colour()==dye&&!noted()&&!hairOwed());
    // The game is closed with the suit on, and loads without his hair: back from the note, once no suit head is on.
    draft=basic(1);pending=31;studioWorker(nullptr);assert(!has()&&noted());
    shutdownStudio();g_savedOutfit.clear();g_outfitSaved=false;loadHair();assert(hisHair.count==1&&hairOwed());
    studioWorker(nullptr);assert(!has()&&noted());                       // still wearing the suit head
    for(int i=0;i<5;i++)gameWears(i,piece(i,0));gameRemoves(1);
    hairNext=0;studioWorker(nullptr);assert(has()==his&&colour()==dye&&!noted());
    // The game builds his look again: Furry wears neither style nor colour by key, and a piece the build drops goes back on.
    for(int i=0;i<5;i++)gameWears(i,piece(i,0));gameRemoves(1);gameDresses(2,0xBC75E802,0xB7174333);
    draft=basic(1);pending=31;studioWorker(nullptr);assert(active&&!has());
    static int byGame;byGame=0;
    simRedress=[]{uint32_t h[2]={0x4FDCECF8,0x864B03AE},t[2]={0x5A5A5A5A,kHairColour};memcpy(simHair+80,h,8);memcpy(simTint+80,t,8);gameRemoves(2);byGame++;return true;};
    stopStudio();studioWorker(nullptr);simRedress=nullptr;
    assert(!active&&byGame==1&&!hairWorn&&has()==his&&colour()==0x5A5A5A5A&&!noted()&&word(worn[0]+80)==kMascot[0].item&&word(worn[2]+80)==0xBC75E802);
    memcpy(simTint+80,dyed,8);
    // A save is loaded with the suit on: Jason is a new ped. The suit comes off, or his loaded clothes are left alone.
    for(bool suited:{true,false}){
        draft=basic(1);pending=31;studioWorker(nullptr);assert(active&&g_outfitSaved);
        owner=Entity{8,9};
        if(!suited){for(int i=0;i<5;i++)gameWears(i,piece(i,0));gameRemoves(0);gameRemoves(1);}
        auto before=wears;
        for(int k=0;k<4;k++)studioWorker(nullptr);
        assert(!active&&!stopping&&!g_outfitSaved&&has()==his&&(suited||wears==before));
        for(int i=0;i<5;i++)gameWears(i,piece(i,0));gameRemoves(1);
    }
    // Take Off keeps failing: a few quiet tries, then it waits for him to press it again.
    draft=basic(1);pending=31;studioWorker(nullptr);assert(active);
    g_isResident=[](const uint8_t*){return false;};stopStudio();
    for(int k=0;k<30;k++)studioWorker(nullptr);
    assert(leftTries==5&&!stopping&&g_outfitSaved);
    g_isResident=[](const uint8_t*){return true;};stopStudio();studioWorker(nullptr);
    assert(!active&&!g_outfitSaved&&has()==his&&!noted());
    // Damaged note: ignored.
    hisHair.count=1;hisHair.piece[0].item=his;hisHair.piece[0].cat=cat;assert(saveHair(hisHair));
    FILE* f=fopen(path,"r+b");assert(f);fseek(f,14,SEEK_SET);fputc(9,f);fclose(f);
    loadHair();assert(!hisHair.count);remove(path);
    simCount=5;*(unsigned*)(meta+0x160)=5;memset(simHair,0,sizeof simHair);
    shutdownStudio();realStrip=false;enabled=false;draft=applied=basic(0);g_savedOutfit.clear();g_outfitSaved=false;
    for(int i=0;i<5;i++)gameWears(i,piece(i,0));
    memcpy(g_logDir,keep,sizeof keep);
    puts("PASS - hair: hidden under the suit head, never bald, style and colour back after Take Off, a failure or a crash");
}
// A small copy of the game's tables: his live look, the three areas in his crime record and two search records.
// The first start, on folders of its own. FURVERTS_GAME=<game folder> also makes the real files and compares them.
static void testSetup(){
    namespace fs=std::filesystem;
    const auto root=fs::absolute(".tools/setup-test"),addons=root/"plugins/Kerosene/addons",faces=root/"mods/textures";
    auto write=[](const fs::path& p,const char* text){fs::create_directories(p.parent_path());auto f=_wfopen(p.c_str(),L"wb");assert(f);fputs(text,f);fclose(f);};
    auto text=[](const fs::path& p){std::string s;if(auto f=_wfopen(p.c_str(),L"rb")){char b[64];s.assign(b,fread(b,1,64,f));fclose(f);}return s;};
    auto old=[&]{
        fs::remove_all(root);
        write(addons/"someone.furry/look-v1.dat","look");write(addons/"someone.furry/regions-080/face-0.bin","f");
        write(faces/"someone.furry/Chase.dgtex","chase");write(addons/"other.mod/look-v1.dat","not ours");write(faces/"other/a.dgtex","a");
    };
    const auto self=(root/"plugins/FURVERTS.asi").wstring();
    // Upgrade: everything moves, nothing else is touched. The second start has nothing to do.
    old();setup::atLoad(root.wstring(),self);
    assert(!setup::oldCopy&&text(addons/"furverts/look-v1.dat")=="look"&&text(faces/"furverts/Chase.dgtex")=="chase");
    assert(fs::exists(addons/"furverts/regions-080/face-0.bin")&&!fs::exists(addons/"someone.furry")&&!fs::exists(faces/"someone.furry"));
    assert(text(addons/"other.mod/look-v1.dat")=="not ours"&&fs::exists(faces/"other/a.dgtex"));
    assert(!setup::carryOver(root.wstring())&&text(addons/"furverts/look-v1.dat")=="look");
    // An empty new folder is no obstacle, one with looks in it is: then neither folder moves.
    old();fs::create_directories(addons/"furverts");assert(setup::carryOver(root.wstring())&&text(addons/"furverts/look-v1.dat")=="look");
    old();write(addons/"furverts/look-v1.dat","new");assert(!setup::carryOver(root.wstring()));
    assert(text(addons/"furverts/look-v1.dat")=="new"&&fs::exists(faces/"someone.furry/Chase.dgtex")&&!fs::exists(faces/"furverts"));
    // The old mod file next to the new one: nothing moves until it is gone.
    old();write(root/"plugins/Furry.asi","x");setup::atLoad(root.wstring(),self);assert(setup::oldCopy&&fs::exists(addons/"someone.furry"));
    setup::atLoad(root.wstring(),(root/"plugins/.vise-hot/Furry.3.1234.asi").wstring());assert(!setup::oldCopy); // only renamed, not two files
    // A folder that isn't ours, and a new PC.
    fs::remove_all(root);write(addons/"cat.furry/readme.txt","x");assert(!setup::carryOver(root.wstring()));
    fs::remove_all(root);assert(!setup::carryOver(root.wstring()));setup::oldCopy=false;
    // The game folder: from the command line, with spaces, then the text file. Never a folder without the game.
    const auto game=root/"My Games/GTA VI";write(game/"game_scarlett_master.exe","x");const auto data=addons/"furverts";fs::create_directories(data);
    std::wstring found;const auto exe=(game/"game_scarlett_master.exe").wstring();
    assert(setup::findGame((L"\"C:\\x\\vodka.exe\" run \""+exe+L"\" --execute --console series-s").c_str(),data.wstring(),found)&&found==game.wstring());
    found.clear();SetEnvironmentVariableW(L"LARP_GAME_DIR",nullptr);assert(!setup::findGame(L"vodka.exe run C:\\nowhere\\game.exe",data.wstring(),found)&&found.empty());
    SetEnvironmentVariableW(L"LARP_GAME_DIR",game.c_str());assert(setup::findGame(L"vodka.exe",data.wstring(),found)&&found==game.wstring());
    SetEnvironmentVariableW(L"LARP_GAME_DIR",nullptr);found.clear();
    write(data/"game-folder.txt",("\xEF\xBB\xBF\""+game.u8string()+"\"\r\n").c_str());assert(setup::findGame(L"vodka.exe",data.wstring(),found)&&found==game.wstring());
    // A game that can't be read says why, leaves no half-made palette, and is tried again next time.
    assert(!setup::complete(data)&&setup::make(L"vodka.exe",data.wstring())==setup::Failed&&setup::reason[0]&&!fs::exists(data/"palette-vibrant.bin"));
    fs::remove(data/"game-folder.txt");assert(setup::make(L"vodka.exe",data.wstring())==setup::Failed&&strstr(setup::reason,"not found"));
    if(const wchar_t* real=_wgetenv(L"FURVERTS_GAME")){
        fs::remove_all(root);fs::create_directories(data);
        const auto from=GetTickCount64();
        const int got=setup::make((L"vodka.exe run \""+std::wstring(real)+L"\\game_scarlett_master.exe\"").c_str(),data.wstring());
        if(got!=setup::Done)puts(setup::reason);
        assert(got==setup::Done&&setup::made&&setup::complete(data));
        printf("Files made from the game in %.1f s\n",(GetTickCount64()-from)/1000.0);
        assert(furpack::read(data/"palette-vibrant.bin")==furpack::read(".tools/palette-vibrant.bin"));
        assert(setup::make(L"vodka.exe",data.wstring())==setup::Done); // nothing to do the second time
        // One damaged file is made again.
        write(data/"regions-080/face-1.bin","broken");assert(!setup::complete(data));
        assert(setup::make((L"vodka.exe run \""+std::wstring(real)+L"\"").c_str(),data.wstring())==setup::Done&&setup::complete(data));
        setup::made=false;
        // The very first start, before the faces are listed: files, both faces and the receipt, no restart left to ask for.
        fs::remove_all(root);setup::state=setup::Idle;version=0;enabled=true; // ViceHook does not know the game yet
        const auto line=L"vodka.exe run \""+std::wstring(real)+L"\\game_scarlett_master.exe\"";
        assert(!setup::firstStart(root.wstring(),line.c_str())&&!fs::exists(addons)); // no Kerosene here
        write(root/"plugins/Kerosene.asi","k");
        waitCount=0;const auto t0=GetTickCount64();assert(setup::firstStart(root.wstring(),line.c_str())&&setup::state==setup::Done&&!waitCount);
        printf("First start took %.1f s\n",(GetTickCount64()-t0)/1000.0);
        version=kExpectedBuild;
        const auto receipt=furpack::loadState(data/"regions-v1.dat");
        for(int h=0;h<2;h++){
            const auto file=furpack::read(root/"mods"/furpack::assets[6+h].target);
            assert(furpack::digest(file)==receipt.owned[6+h]&&file==furpack::makeAsset(data/"regions-080",6+h,{}));
        }
        assert(!fs::exists(root/"mods/platform")&&!furpack::atStart&&!setup::making&&!setup::made);
        setup::state=setup::Idle;assert(!setup::firstStart(root.wstring(),line.c_str())&&setup::state==setup::Idle); // only once
        // Something in the way: nothing half-made that would block the normal way.
        fs::remove_all(root);write(root/"plugins/Kerosene.asi","k");
        assert(!setup::firstStart(root.wstring(),L"vodka.exe run C:\\nowhere")&&setup::state==setup::Idle&&!fs::exists(data/"regions-v1.dat"));
        setup::state=setup::Done;
    }
    fs::remove_all(root);setup::making=false;setup::reason[0]=0;
    puts("PASS - setup: older files carried over, two copies refused, game folder found, failures explained");
}
static void testPolice(){
    using namespace police;
    const uint32_t handle=0x60007;
    auto img=(uint8_t*)VirtualAlloc(nullptr,0xABD0000,MEM_RESERVE,PAGE_NOACCESS);
    assert(img&&VirtualAlloc(img+0xABB0000,0x20000,MEM_COMMIT,PAGE_READWRITE));
    auto heap=(uint8_t*)VirtualAlloc(nullptr,0x40000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);assert(heap);
    size_t used=0x1000;
    auto room=[&](size_t n){auto p=heap+used;used+=(n+63)&~size_t(63);assert(used<0x40000);return p;};
    auto put=[](void* at,auto v){memcpy(at,&v,sizeof v);};
    auto table=[&](uint8_t* t,uint32_t stride){
        auto index=room(16*stride*2),pools=room(stride*16);memset(index,0xff,16*stride*2);
        put(t+0x14,stride);put(t+0x20,index);put(t+0x30,pools);return t;
    };
    auto store=[&](uint8_t* t,uint32_t col,uint32_t size,uint32_t handle=0x60007){ // the entity's part is number 1 in this pool
        auto index=*(uint8_t**)(t+0x20),pools=*(uint8_t**)(t+0x30);auto pool=room(size*2);
        put(index+2*((handle&0x1ffff)*dword(uintptr_t(t+0x14))+col),uint16_t(1));
        put(pools+col*16,pool);put(pools+col*16+8,uint64_t(size));return pool+size;
    };
    auto types=table(img+0xABBF3B0+3*0x238,20),players=table(img+0xABBEEB8,0x50);
    types[0x63]=4;types[0x6D]=9;
    auto look=store(types,4,0x200)+0xE0,heat=store(types,9,0x100),crimes=store(players,0x4A,0x6000);
    auto map=[&](uint8_t* at,uint8_t* value,uint32_t key=0){ // one entry, in the second group
        auto d=room(0x220);memset(d,0x80,16);memset(d+0x110,0x80,16);d[0x110+5]=0x21;
        put(at,uint32_t(2));put(at+8,d);put(d+0x110+16+5*16,key);put(d+0x110+16+5*16+8,value);
    };
    auto areas=room(16),list=room(16),records=room(16);
    uint8_t* record[2]={room(0x200),room(0x200)};
    map(heat+0x58,areas);map(areas,list);
    put(list+4,uint32_t(2));put(list+8,records);
    for(int i=0;i<2;i++){put(records+i*8,record[i]);put(record[i],uint32_t(1));put(record[i]+4,uint32_t(1));}
    auto person=[](uint32_t hair,uint32_t mask,uint32_t top,uint32_t trousers,uint32_t flags){
        Desc d{};d.w[0]=hair;d.w[1]=0x6BFBDC1A;d.w[6]=mask;d.w[7]=mask?0x44E21C90:0;d.w[8]=top;d.w[9]=trousers;
        d.w[11]=0x18D5FA97;d.w[12]=flags|1;d.w[13]=top^5;d.w[18]=hair^9;d.w[22]=77;return d;
    };
    const Desc suit=person(0,kChase[1].item,kChase[0].item,0,0x01010100),street=person(0xAE3D0233,0,0xAF37AC21,0x1915B216,0),
        other=person(0xAE3D0233,0,0x1234,0x5678,0),bare=person(0,0,0,0,0);
    auto wear=[&](const Desc& d){memcpy(look,&d,sizeof d);};
    auto know=[&](uint8_t* at,Desc d,uint32_t time){d.w[22]=time;d.w[23]=0x00010001;d.w[11]=0xA00FC1E4;memcpy(at,&d,sizeof d);};
    auto copy=[](const uint8_t* at){Desc d;memcpy(&d,at,sizeof d);return d;};
    auto area=[&](int i){return crimes+0x56F0+i*0x1E0+0x20;};
    ULONGLONG t=1000000;
    auto run=[&](int ms){int n=0;for(int k=0;k<ms;k+=100){t+=100;n+=tick(handle,t);}return n;};
    auto knows=[&](const uint8_t* at,const Desc& d){return sameFace(d,copy(at))&&sameClothes(d,copy(at));};
    auto knowsAny=[&](const uint8_t* at,const Desc& d){return sameFace(d,copy(at))||sameClothes(d,copy(at));};
    uint8_t* const all[]={area(0),record[0]+0x10,record[1]+0x10};
    auto spot=[&](const Desc& d,uint32_t time){for(auto p:all)know(p,d,time);};
    auto clear=[&]{for(auto p:{area(0),area(1),area(2),record[0]+0x10,record[1]+0x10})memset(p,0,0x60);};
    simBase=uintptr_t(img);forget();
    uintptr_t at[kMaxKnown];assert(known(handle,at)==5);
    const Desc chase=suit,mascot=person(0,kMascot[1].item,kMascot[0].item,0,0x01010100);
    // The story: a crime in the suit, then out of it. Clothes they never saw hide him.
    wear(suit);spot(suit,11);assert(run(3000)==0);
    wear(street);assert(run(3000)==0);for(auto p:all)assert(!knowsAny(p,street));
    // They spot him in those. Out of sight the suit goes back on: they know it, everywhere they keep him.
    spot(street,12);assert(run(1000)==0);
    wear(bare);run(1000);
    wear(suit);assert(run(1000)==3&&run(3000)==0);for(auto p:all)assert(knows(p,chase));
    // Weapon, time and "known" are not touched, and the look is exactly what they had written down.
    for(auto p:all){
        auto d=copy(p);assert(d.w[11]==0xA00FC1E4&&d.w[12]==0x01010101&&d.w[22]==12&&d.w[23]==0x00010001);
        assert(d.w[7]==suit.w[7]&&d.w[13]==suit.w[13]&&d.w[18]==suit.w[18]);
    }
    // And back again, as often as he likes.
    for(int k=0;k<3;k++){
        wear(street);assert(run(1000)==3);for(auto p:all)assert(knows(p,street)&&copy(p).w[12]==1);
        wear(suit);assert(run(1000)==3);for(auto p:all)assert(knows(p,suit));
    }
    // Other clothes were never seen, but his bare face was. With a hat and glasses nothing gives him away.
    Desc hidden=other;hidden.w[2]=0x51;hidden.w[4]=0x52;hidden.w[12]=0x01010001;
    wear(hidden);assert(run(3000)==0);for(auto p:all)assert(!knowsAny(p,hidden));
    wear(other);assert(run(3000)==3);for(auto p:all)assert(sameFace(other,copy(p))&&!sameClothes(other,copy(p)));
    // Nor was the other suit.
    wear(mascot);assert(run(3000)==0);for(auto p:all)assert(!sameClothes(mascot,copy(p)));
    // Until they are. Then all of them are known.
    spot(mascot,13);run(1000);wear(other);run(500);spot(other,14);run(1000);
    for(auto look:{suit,street,mascot,other}){wear(look);run(1000);for(auto p:all)assert(knows(p,look));}
    // A chase in the suit, stars lost, then the search only holds the last look: the suit is still remembered.
    clear();run(11000);assert(!faces.n&&!outfits.n);
    wear(suit);know(area(0),suit,20);run(1000);wear(street);know(area(0),street,21);run(1000);
    memset(area(0),0,0x60);run(3000);know(record[0]+0x10,street,22);know(record[1]+0x10,street,22);
    wear(suit);assert(run(1000)==2&&knows(record[0]+0x10,suit)&&knows(record[1]+0x10,suit));
    assert(!isKnown(copy(area(0)))); // an empty record stays empty
    // A late report of the street clothes doesn't make them forget the suit.
    know(record[0]+0x10,street,23);assert(run(500)==1&&knows(record[0]+0x10,suit));
    // No player for a moment (a cutscene): nothing is forgotten.
    know(record[0]+0x10,street,24);run(300);
    for(int k=0;k<200;k++)assert(tick(k%2?0:0x40007,t+=100)==0);
    know(record[0]+0x10,street,25);assert(run(500)==1&&knows(record[0]+0x10,suit));
    // Search over: all forgotten, the next case starts clean.
    clear();run(11000);wear(street);spot(street,30);run(1000);wear(suit);assert(run(3000)==0);
    for(auto p:all)assert(!sameClothes(suit,copy(p)));
    // Seen from afar in the suit, clothes only: his face isn't made up.
    clear();run(11000);wear(suit);know(area(0),suit,31);memset(area(0),0,32);run(500);
    wear(street);know(area(0),street,32);run(500);wear(suit);run(500);
    assert(sameClothes(suit,copy(area(0)))&&copy(area(0)).w[0]==street.w[0]&&!copy(area(0)).w[6]);
    // More looks than there is room for: the oldest go first, nothing breaks.
    clear();run(11000);for(uint32_t k=0;k<40;k++){know(area(0),person(k+1,0,0x9000+k,0x77,0),33);run(300);}
    assert(faces.n==kSeen&&outfits.n==kSeen&&outfits.list[kSeen-1].w[8]==0x9000+39);
    clear();run(11000);
    // What his car is known by, and only the part about him.
    {
        const uint32_t car=0xA0003,him=0x5A0002;auto peds=room(64),marks=room(64),body=room(0x600);
        put(img+0xABB6918,peds);put(peds,body);put(peds+8,uint32_t(0x200));put(peds+0x28,marks);put(marks+2*4,uint32_t(0x5A1234));
        put(crimes+8,uintptr_t(body+2*0x200)|3);
        auto carTypes=table(img+0xABBF3B0+5*0x238,20);carTypes[0x6D]=2;
        auto seat=store(players,0x47,0x900),seen=store(carTypes,2,0x100,car),vehicle=room(0x100);
        memset(seat,0,0x900);put(vehicle+0x9C,car);put(seat+0x10,uint32_t(0x20));put(seat+0x898,vehicle);
        auto carAreas=room(16),carList=room(16),carRecords=room(16),mine=room(0x200);
        map(carAreas,carList);put(carList+4,uint32_t(1));put(carList+8,carRecords);put(carRecords,mine);put(mine,uint32_t(1));put(mine+4,uint32_t(1));
        map(seen+0x58,carAreas,him);
        assert(pedNumber(uintptr_t(body+2*0x200))==him&&known(handle,at)==6);
        know(mine+0x10,suit,40);wear(suit);run(500);wear(street);know(mine+0x10,street,41);run(500);
        wear(suit);run(500);assert(knows(mine+0x10,suit));memset(mine+0x10,0,0x60);
        map(seen+0x58,carAreas,him+1);assert(known(handle,at)==5); // about someone else
        map(seen+0x58,carAreas,him);put(seat+0x10,uint32_t(0x800));put(seat+0x8E8,vehicle);assert(known(handle,at)==6);
        put(seat+0x10,uint32_t(0));assert(known(handle,at)==5);put(seat+0x578,vehicle);assert(known(handle,at)==6);
        put(seat+0x578,uint64_t(0x7ff0000000001234));assert(known(handle,at)==5);put(seat+0x578,uint64_t(0));
    }
    // Another character starts clean.
    clear();run(11000);wear(suit);spot(suit,50);run(500);wear(street);spot(street,51);run(500);
    assert(outfits.n==2);assert(tick(0x60009,t+=5000)==0&&!outfits.n&&!faces.n);
    // A broken map and a bad pointer do nothing.
    put(records,uint8_t(1));put(records+8,uint64_t(0x7ff0000000001234));assert(known(handle,at)<=4);
    put(heat+0x58,uint32_t(77));assert(known(handle,at)==3);
    types[0x6D]=0xff;assert(known(handle,at)==3);types[0x63]=0xff;Desc none;assert(!current(handle,none));
    assert(sizeof(Desc)==0x60);
    simBase=0;assert(known(handle,at)==0);forget();
    VirtualFree(img,0,MEM_RELEASE);VirtualFree(heap,0,MEM_RELEASE);
    puts("PASS - police: every outfit they saw stays known until the search ends, unseen ones hide him, bad data ignored");
}
int main(){
    assert(isVodkaHost(L"vodka.exe"));
    assert(isVodkaHost(L"VODKA.EXE"));
    assert(isVodkaHost(L"vodka-continued.exe"));
    assert(isVodkaHost(L"VODKA-CONTINUED.EXE"));
    assert(!isVodkaHost(L"vodka-continued.exe.bak"));
    assert(!isVodkaHost(L"other.exe"));
    assert(!isVodkaHost(L""));
    g_ready=true;
    g_resolveEntity=[](const uint64_t*){return uint64_t(ped);};
    g_getMetaPed=[](uint32_t){return uint64_t(meta);};
    g_isResident=[](const uint8_t*){return assetResident;};
    g_requestAsset=[](uint8_t*,const uint8_t*,uint32_t,const float*,const void*,const void*){};
    g_removeCats=[](uint64_t,const void* list,void*,uint8_t){++strips;if(realStrip)stripTest(list);};
    g_buildKey=[](uint8_t* k,uint32_t id,uint32_t,uint32_t pack){
        if(id==rejectItem || (!pack && id==kMascot[3].item))return;
        if(!pack)pack=0x44E21C90;
        memcpy(k,&id,4);memcpy(k+4,&pack,4);k[8]=1;k[11]=255;
    };
    *(uintptr_t*)(ped+32)=uintptr_t(model);
    *(uint32_t*)(meta+0x160)=5;
    for(int i=0;i<5;i++){
        auto d=items[i];auto id=identity[0][i];auto p=kMascot[i];
        memcpy(d,&p.item,4);memcpy(d+4,&id.parent,4);
        memcpy(d+24,&id.category,4);memcpy(d+28,&id.stock,7);
        d[35]=0xAA;
        *(uintptr_t*)(meta+0x168+i/3*8)=uintptr_t(blocks[i/3]);
        auto entry=blocks[i/3]+i%3*40;
        *(uintptr_t*)entry=uintptr_t(worn[i]);
        *(uintptr_t*)(entry+8)=uintptr_t(keys[i]);
        memcpy(worn[i]+80,d,4);memcpy(worn[i]+84,d+24,4);
        memcpy(worn[i]+0x3c,&p.pack,4);
        *(uint64_t*)(worn[i]+0x10)=0x1200+i;
        memcpy(worn[i]+0x5c,&id.stock,7);
        if(id.stock.palette==kDisabledPalette)memset(worn[i]+0x5c,0,4);
        memcpy(slots[i],d,4);
        material(i)=slots[i]+8;
        *(uint64_t*)material(i)=0x1500+i;
        liveTint(i)=packedTint(id.stock);
        g_buildKey(keys[i],p.item,0,p.pack);
    }
    {
        KeroseneApiV1 api{};api.size=sizeof api;
        api.log=[](void*,int32_t level,const char* msg){assert(level==KEROSENE_LOG_WARNING);equipLog=msg;};
        g_api=&api;owner={1,2};
        Part body=basic(0).parts[0];bool skipped=false;
        rejectItem=kMascot[0].item;equipLog.clear();
        assert(!equip(0,body,skipped,true));
        assert(equipLog.find("stage=key unresolved after 3000ms")!=std::string::npos);
        assert(equipLog.find("item=6DF7E091 pack=44E21C90")!=std::string::npos);
        rejectItem=0;assetResident=false;equipLog.clear();
        assert(!equip(0,body,skipped,true));
        assert(equipLog.find("stage=asset not resident after 5000ms")!=std::string::npos);
        assetResident=true;refuseWear=true;equipLog.clear();
        assert(!equip(0,body,skipped,true));
        assert(equipLog.find("stage=wear call failed or faulted")!=std::string::npos);
        refuseWear=false;unconfirmedWear=true;memset(worn[0]+80,0,8);equipLog.clear();
        assert(!equip(0,body,skipped,true));
        assert(equipLog.find("stage=worn piece not confirmed after 20 polls")!=std::string::npos);
        assert(equipLog.find("wornCount=5")!=std::string::npos);
        memcpy(worn[0]+80,&kMascot[0].item,4);memcpy(worn[0]+84,&identity[0][0].category,4);
        unconfirmedWear=false;equipLog.clear();
        assert(equip(0,body,skipped,true)&&equipLog.empty());
        g_api=nullptr;owner={};wears=0;strips=0;
        puts("PASS - equip failure diagnostics distinguish key, streaming, wear and confirmation failures");
    }
    {
        static KeroToggleFn callback=nullptr;
        static int saved=0,notices=0;
        KeroseneApiV1 api{};api.size=sizeof api;
        api.add_toggle=[](void*,KeroMenu,const char* name,const char*,int32_t initial,KeroToggleFn fn,void*)->KeroItem{
            assert(!strcmp(name,"Automatic recovery")&&initial==1);callback=fn;return 7;
        };
        api.item_set_saved=[](void*,KeroItem item,int32_t on)->int32_t{assert(item==7&&on==1);saved++;return KEROSENE_OK;};
        api.notify=[](void*,const char*){notices++;};
        recoveryMenu(&api,nullptr,1);
        assert(saved==1&&!notices&&callback);
        callback(nullptr,0);assert(!autoRecovery);

        enabled=true;draft=basic(0);draft.parts[0].rows[0]=57;
        rejectItem=kMascot[0].item;pending=31;studioWorker(nullptr);
        assert(recoveryPaused&&!active&&!stopping&&g_outfitSaved&&!pending);
        auto count=wears;studioWorker(nullptr);
        assert(recoveryPaused&&!stopping&&g_outfitSaved&&wears==count);
        rejectItem=0;stopStudio();assert(stopping&&!recoveryPaused);studioWorker(nullptr);
        assert(!active&&!stopping&&!g_outfitSaved);

        draft=basic(0);pending=31;studioWorker(nullptr);assert(active);
        draft.parts[0].rows[0]=57;rejectItem=kMascot[0].item;pending=1;studioWorker(nullptr);
        assert(active&&recoveryPaused&&!stopping&&g_outfitSaved);
        count=wears;studioWorker(nullptr);assert(recoveryPaused&&wears==count);
        rejectItem=0;callback(nullptr,1);assert(autoRecovery&&stopping&&!recoveryPaused);
        studioWorker(nullptr);assert(!active&&!stopping&&!g_outfitSaved);

        draft=basic(0);draft.parts[0].rows[0]=57;rejectItem=kMascot[0].item;pending=31;studioWorker(nullptr);
        assert(stopping&&!recoveryPaused&&g_outfitSaved);
        rejectItem=0;studioWorker(nullptr);assert(!stopping&&!g_outfitSaved);

        callback(nullptr,0);draft=basic(0);draft.parts[0].rows[0]=57;
        rejectItem=kMascot[0].item;pending=31;studioWorker(nullptr);assert(recoveryPaused&&g_outfitSaved);
        version=0;studioWorker(nullptr);assert(stopping&&!recoveryPaused);
        version=kExpectedBuild;rejectItem=0;studioWorker(nullptr);assert(!stopping&&!g_outfitSaved);

        draft=basic(0);draft.parts[0].rows[0]=57;rejectItem=kMascot[0].item;pending=31;
        onWait=[]{if(!stopping)stopStudio();};studioWorker(nullptr);onWait=nullptr;
        assert(stopping&&!recoveryPaused&&g_outfitSaved);
        rejectItem=0;studioWorker(nullptr);assert(!stopping&&!g_outfitSaved);
        callback(nullptr,1);
        draft=applied=basic(0);enabled=false;pending=0;owner={};canReturn=headAway=false;wears=0;strips=0;
        puts("PASS - saved recovery option, paused failures, manual restore and re-enabling recovery");
    }
    {
        std::vector<WornComp> street;
        assert(addStreetLayers(street,"=00000001:7C50AD43,=00000002:B7174333,=00000003:917311A8",0)==3);
        assert(street.size()==2&&street[0].item==2&&street[1].item==3);
        WornComp costume{};costume.item=kChase[0].item;
        street.push_back(costume);completeStreetOutfit(street);assert(street.size()==2);
        auto& cat=*(uint32_t*)(worn[0]+84);
        auto original=cat;
        cat=0xB7174333;
        assert(saveOutfit()&&g_savedOutfit.size()==5&&g_savedOutfit[0].cat==cat);
        g_savedOutfit.clear();g_outfitSaved=false;cat=original;
    }
    auto s=basic(0);s.parts[1].locked=1;s.parts[0].rows[0]=57;
    s.parts[2].palette=1;s.parts[2].rows[2]=6;
    s.parts[4].source=2;
    snprintf(g_logDir,sizeof g_logDir,"sim-%lu-",GetCurrentProcessId());
    for(int i=0;i<4;i++){
        assert(slotIO(i,s,true));Suit got{};
        assert(slotIO(i,got,false)&&!memcmp(&s,&got,sizeof s));
        char path[600];snprintf(path,sizeof path,"%swardrobe-%d.fur",g_logDir,i+1);
        FILE* f=fopen(path,"ab");assert(f);fputc(0,f);fclose(f);
        assert(!slotIO(i,got,false));remove(path);
    }
    g_logDir[0]=0;s.parts[4].source=0;
    assert(validSuit(s));auto bad=s;bad.parts[3].palette=200;assert(!validSuit(bad));
    enabled=preview=false;draft=s;pending=31;studioWorker(nullptr);assert(!active&&!wears);
    enabled=true;pending=31;studioWorker(nullptr);
    assert(active && wears==2 && rendered[0]==0x1A5E6FBF00390000ULL);
    assert(rendered[2]==0x1A5E6FBF00FFFF06ULL && items[2][35]==0xaa);
    for(int i=0;i<5;i++)assert(!memcmp(items[i]+28,&identity[0][i].stock,7));
    keys[1][4]^=1;keys[2][4]^=1;studioWorker(nullptr);
    assert(wears==3 && word(keys[1]+4)==kMascot[1].pack && word(keys[2]+4)!=kMascot[2].pack);
    preview=true;change((void*)3,100);assert(pending==1);studioWorker(nullptr);
    assert(rendered[0]==0x1A5E6FBF00640000ULL && wears==4);
    stopStudio();studioWorker(nullptr);
    assert(!active && !g_outfitSaved && wears==9);
    for(int i=0;i<5;i++)assert(!memcmp(items[i]+28,&identity[0][i].stock,7));
    for(int i=0;i<5;i++)assert(rendered[i]==packedTint(identity[0][i].stock));
    auto w=*currentPiece(0,kMascot[0]);Colour edit{kSuitPalette,{158,139,77}};
    version=0;assert(!tint(0,0,w,edit));version=kExpectedBuild;
    slots[0][0]^=1;assert(!tint(0,0,w,edit));slots[0][0]^=1;
    liveTint(0)^=1;assert(!tint(0,0,w,edit));liveTint(0)^=1;
    assert(tint(0,0,w,edit) && liveTint(0)==0x1A5E6FBF009E8B4DULL);
    liveTint(0)=42;assert(!undoColour(0)&&liveTint(0)==42);
    liveTint(0)=packedTint(edit);
    assert(!liveTint(1) && tint(1,0,*currentPiece(1,kMascot[1]),{kDisabledPalette,{57,6,0}}));
    assert(liveTint(1)==0x1A5E6FBF00390600ULL);
    shutdownStudio();assert(liveTint(0)==packedTint(identity[0][0].stock)&&!liveTint(1));
    // Capture a live outfit with a mix of exact and missing keys. The failed
    // attempt must not publish a partial backup or remove any clothing.
    auto carrier=[](int i)->uintptr_t&{
        return *reinterpret_cast<uintptr_t*>(blocks[i/3]+i%3*40+8);
    };
    carrier(0)=carrier(3)=carrier(4)=0;
    g_buildKey(keys[1],kMascot[1].item,0,0xD9E5EE46);
    draft=basic(0);forgetLook();
    const unsigned before=wears,removals=strips;
    rejectItem=kMascot[4].item;
    startSuit(3);studioWorker(nullptr);
    assert(!active&&!g_outfitSaved&&g_savedOutfit.empty()&&wears==before&&strips==removals);
    rejectItem=0;
    startSuit(3);studioWorker(nullptr);
    assert(active && g_outfitSaved && g_savedOutfit.size()==5 && wears==before+1);
    assert(g_savedOutfit[1].pack()==0xD9E5EE46 && g_savedOutfit[3].pack()==0x1E2F0834);
    applied.parts[0].locked=1;studioWorker(nullptr);
    assert(wears==before+1); // No repeated re-wear for a missing pack.
    enabled=preview=true;change((void*)3,57);studioWorker(nullptr);
    assert(active && rendered[0]==0x1A5E6FBF00390000ULL && wears==before+2);
    stopStudio();studioWorker(nullptr);
    assert(!g_outfitSaved && !active && items[0][32]==0 && wears==before+7);
    assert(word(keys[1]+4)==0xD9E5EE46 && word(keys[3]+4)==0x1E2F0834);
    memcpy(replacement,slots[0],104);replaceSlot=true;
    enabled=true;draft=basic(0);draft.parts[0].rows[0]=57;draft.parts[0].rows[1]=6;
    pending=31;studioWorker(nullptr);
    assert(active && material(0)==replacement+8 && rendered[0]==0x1A5E6FBF00390600ULL);
    assert(wide(slots[0]+0x58)==packedTint(identity[0][0].stock));
    stopStudio();studioWorker(nullptr);assert(rendered[0]==packedTint(identity[0][0].stock));
    // A material that does not belong to this piece must be left alone.
    replacement[0]^=1;pending=31;studioWorker(nullptr);
    assert(active && !backups[0].active && !custom(0,applied.parts[0]));
    assert(custom(0,draft.parts[0]) && rendered[0]==packedTint(identity[0][0].stock));
    replacement[0]^=1;stopStudio();studioWorker(nullptr);
    assert(!active && !g_outfitSaved);
    draft=basic(0);enabled=true;
    tryFur(nullptr);studioWorker(nullptr);
    assert(active && rendered[0]==0x1a5e6fbf00390006ULL);
    tryFur((void*)1);studioWorker(nullptr);
    assert(word(items[1])==0x86D1EAAD && rendered[1]==0x1a5e6fbf00390600ULL);
    tryFur((void*)3);studioWorker(nullptr);
    assert(rendered[1]==0x1a5e6fbf00559ac6ULL && backups[1].active);
    tryFur((void*)2);studioWorker(nullptr);
    assert(word(items[1])==0xE97FE5F6 && rendered[1]==0x1a5e6fbf00e9e806ULL);
    assert(wide(extraHeads[0]+0x58)==0xa7c8d8e000000000ULL);
    preview=true;pickColour((void*)4,3);studioWorker(nullptr);
    assert(rendered[1]==0x1a5e6fbf00e90606ULL && swatchIndex(1,draft.parts[1],1)==3);
    tryFur((void*)4);studioWorker(nullptr);
    assert(rendered[1]==0x1a5e6fbf00390600ULL);
    auto paw=rendered[2],shoe=rendered[3];
    tryFur((void*)5);studioWorker(nullptr);
    assert(rendered[4]==rendered[1] && rendered[0]==0x1a5e6fbf00390006ULL);
    assert(rendered[2]==paw && rendered[3]==shoe);
    change((void*)7,1);switchHead(kMascot[1].item);studioWorker(nullptr);
    assert(word(items[1])==zoneHeads[1].item && rendered[1]==rendered[4]);
    auto mixed=draft;assert(validSuit(mixed));
    mixed.parts[0].source=3;assert(!validSuit(mixed));
    mixed=draft;mixed.parts[1].source=5;assert(!validSuit(mixed));
    snprintf(g_logDir,sizeof g_logDir,"sim-%lu-",GetCurrentProcessId());
    assert(slotIO(0,draft,true) && slotIO(0,mixed,false) && !memcmp(&mixed,&draft,sizeof mixed));
    furpack::Plan pack{},loaded{};
    pack.face[0][7]=6;pack.strand[1][2]=12;
    loaded=pack;
    assert(slotIO(0,mixed,false,&loaded)&&loaded.face[0][7]==0);
    assert(slotIO(0,draft,true,&pack)&&slotIO(0,mixed,false,&loaded));
    assert(!memcmp(&pack,&loaded,sizeof pack)&&!memcmp(&mixed,&draft,sizeof mixed));
    OutfitName label{"Chase 2"},gotName{};
    assert(slotIO(0,draft,true,&pack,&label)&&slotIO(0,mixed,false,&loaded,&gotName));
    assert(!strcmp(label.text,gotName.text)&&!memcmp(&loaded,&pack,sizeof pack)&&!memcmp(&mixed,&draft,sizeof draft));
    label.text[20]='x';assert(!slotIO(0,draft,true,&pack,&label));
    pack.strand[0][2]=255;assert(!slotIO(0,draft,true,&pack));
    char file[600];snprintf(file,sizeof file,"%swardrobe-1.fur",g_logDir);
    remove(file);g_logDir[0]=0;
    stopStudio();studioWorker(nullptr);
    assert(!active && word(items[1])==kMascot[1].item && rendered[1]==0);
    assert(wide(extraHeads[1]+0x58)==0xa7c8d8e000000000ULL);
    assert(rendered[4]==packedTint(identity[0][4].stock));
    assert(rendered[0]==packedTint(identity[0][0].stock));
    puts("PASS - Fox and Cat head swaps, three colours, swatches, match body, mixed slot and full restore");
    puts("PASS - packed material, head fallback, slot replacement, untouched database and restored colours");
    puts("PASS - Mascot mixed keys, missing shoe default, no partial capture, unkeyed lock and tint, exact variant restored");
    puts("PASS - four slots, invalid data, gating, colour preview, lock repair, restore, identity and conflict guards");
    testFaces();
    testScreen();
    for(int base:{0,1})for(int expression:{-1,5}){
        furpack::reset();enabled=preview=false;
        for(int i=0;i<5;i++){
            auto p=piece(i,base);
            memcpy(items[i],&p.item,4);memcpy(worn[i]+80,&p.item,4);
            *(uintptr_t*)(blocks[i/3]+i%3*40+8)=uintptr_t(keys[i]);
            g_buildKey(keys[i],p.item,0,p.pack);
        }
        draft=basic(0);forgetLook();startSuit(base?1:3);
        if(expression>=0){setHeadStyle(1,draft.parts[1],expression);draft.parts[1].locked|=1;}
        auto intended=draft;
        studioWorker(nullptr);assert(active);
        simulatedCabin=true;studioWorker(nullptr);
        assert(cabin && word(keys[1]+4)==kHeadStyles[8] && !currentPiece(4,piece(4,base)));
        assert(!memcmp(&draft,&intended,sizeof draft)&&!memcmp(&applied,&intended,sizeof draft));
        auto count=wears;studioWorker(nullptr);assert(wears==count);
        simulatedCabin=false;studioWorker(nullptr);
        assert(!cabin && word(keys[1]+4)==wornPiece(1,intended.parts[1]).pack && currentPiece(4,piece(4,base)));
        assert(wears==count+2);
        stopStudio();studioWorker(nullptr);assert(!active);
    }
    carTest=true;simulatedCabin=true;
    draft=basic(0);forgetLook();startSuit(1);studioWorker(nullptr);
    assert(active&&cabin&&word(keys[1]+4)==kHeadStyles[8]&&!currentPiece(4,kChase[4]));
    startSuit(3);studioWorker(nullptr);
    assert(active&&cabin&&word(keys[1])==kMascot[1].item&&word(keys[1]+4)==kHeadStyles[8]);
    simulatedCabin=false;studioWorker(nullptr);
    assert(!cabin&&currentPiece(4,kMascot[4])&&currentPiece(1,kMascot[1]));
    simulatedCabin=true;studioWorker(nullptr);
    stopStudio();studioWorker(nullptr);assert(!active&&!cabin);
    simulatedCabin=false;studioWorker(nullptr);assert(!active);
    // The loadout's own Take Off on the suit head takes the whole suit off, locked head or not, on foot or seated.
    for(int lock:{0,1})for(bool seated:{false,true}){
        simulatedCabin=seated;
        // What he wore just before the suit, a different one each round, is what must come back.
        for(int i=0;i<5;i++){auto p=piece(i,0);replaceTestPiece(p.item);g_buildKey(keys[i],p.item,0,p.pack);}
        g_buildKey(keys[1],kMascot[1].item,0,kHeadStyles[1+lock*2+seated]);
        uint8_t before[5][8],after[5][8];
        for(int i=0;i<5;i++)memcpy(before[i],keys[i],8);
        draft=basic(1);draft.parts[1].locked=uint8_t(lock);pending=31;studioWorker(nullptr);assert(active);
        studioWorker(nullptr);assert(active&&!stopping&&headSeen);
        gameRemoves(1);assert(!currentPiece(1,wornPiece(1,applied.parts[1])));
        studioWorker(nullptr);assert(active&&!stopping&&headGone==1);
        studioWorker(nullptr);assert(stopping);
        studioWorker(nullptr);assert(!active&&!g_outfitSaved&&!headSeen);
        for(int i=0;i<5;i++)memcpy(after[i],keys[i],8);
        assert(!memcmp(before,after,sizeof before));
    }
    simulatedCabin=false;
    draft=basic(1);pending=31;studioWorker(nullptr);studioWorker(nullptr);assert(headSeen);
    gameRemoves(1);gameRemoves(0);                                         // everything went: not a Take Off
    for(int k=0;k<4;k++){studioWorker(nullptr);assert(active&&!stopping);}
    stopStudio();studioWorker(nullptr);assert(!active);
    puts("PASS - loadout: Take Off on the suit head brings back the outfit worn before it, a full redress does not");
    // The head put back on in the loadout brings the whole suit back, as often as he likes.
    realStrip=true;
    for(bool seated:{false,true}){
        shutdownStudio();enabled=true;simulatedCabin=seated;
        for(int i=0;i<5;i++)gameWears(i,piece(i,0));
        gameRemoves(1);                                          // street clothes without a mask
        draft=basic(1);draft.parts[1].locked=1;setHeadStyle(1,draft.parts[1],3);
        const auto wanted=draft;
        pending=31;studioWorker(nullptr);assert(active&&g_savedOutfit.size()==4);
        for(int round=0;round<3;round++){
            studioWorker(nullptr);assert(headSeen&&!stopping);
            if(round<2){gameRemoves(1);studioWorker(nullptr);studioWorker(nullptr);}else stopStudio();
            assert(stopping&&canReturn);studioWorker(nullptr);
            assert(!active&&!g_outfitSaved&&canReturn&&!currentPiece(1,piece(1,1)));
            assert(word(worn[0]+80)==kMascot[0].item&&word(worn[1]+80)==0); // clothes back, no head
            for(int k=0;k<3;k++){studioWorker(nullptr);assert(!active&&headAway);}
            gameWears(1,piece(1,0));studioWorker(nullptr);assert(!active); // some other mask
            gameRemoves(1);studioWorker(nullptr);assert(!active);
            gameWears(1,piece(1,1));studioWorker(nullptr);
            assert(active&&!stopping&&!canReturn&&g_savedOutfit.size()==4);
            for(auto& w:g_savedOutfit)assert(w.cat!=identity[0][1].category);
            assert(!memcmp(&applied,&wanted,sizeof wanted)&&cabin==seated);
            assert(word(worn[0]+80)==kChase[0].item&&word(worn[1]+80)==kChase[1].item);
        }
        stopStudio();studioWorker(nullptr);studioWorker(nullptr);assert(headAway);
        lastSuit.parts[0].palette=1;lastSuit.parts[0].rows[0]=85;assert(custom(0,lastSuit.parts[0]));
        enabled=false;gameWears(1,piece(1,1));                    // its colours need Colour editing
        auto count=wears;for(int k=0;k<3;k++)studioWorker(nullptr);
        assert(!active&&wears==count);
        shutdownStudio();studioWorker(nullptr);assert(!active);   // forgotten after shutdown
    }
    // The game dresses him again on top of the suit, at once or later: his own clothes come off, others stay.
    simulatedCabin=false;shutdownStudio();enabled=true;
    constexpr uint32_t shirt=0xBC75E802,shirtCat=0xB7174333,other=0x12345678;
    assert(streetLayer(shirtCat)&&!suitCategory(shirtCat));
    for(int i=0;i<5;i++)gameWears(i,piece(i,0));
    gameRemoves(1);gameDresses(2,shirt,shirtCat);
    draft=basic(1);pending=31;studioWorker(nullptr);assert(active&&word(worn[0]+80)==kChase[0].item);
    clothesRemoved=0;
    for(int k=0;k<3;k++){studioWorker(nullptr);assert(!clothesRemoved);}   // nothing to do
    gameDresses(2,shirt,shirtCat);studioWorker(nullptr);
    assert(active&&clothesRemoved==1&&word(worn[2]+80)==0);
    gameDresses(2,other,shirtCat);studioWorker(nullptr);
    assert(clothesRemoved==1&&word(worn[2]+80)==other);                    // not from his saved outfit
    gameDresses(2,shirt,shirtCat);gameRemoves(0);studioWorker(nullptr);
    assert(clothesRemoved==1&&word(worn[2]+80)==shirt);                    // suit body gone: his clothes now
    gameWears(0,piece(0,1));
    for(int k=0;k<40;k++){gameDresses(2,shirt,shirtCat);studioWorker(nullptr);}
    assert(active&&undressed==20&&clothesRemoved==21-1);                   // does not fight for ever
    bool kept=false;for(auto& w:g_savedOutfit)kept|=w.item==shirt;assert(kept);
    stopStudio();studioWorker(nullptr);assert(!active&&!g_outfitSaved&&word(worn[2]+80)==shirt);
    // Pants and a shirt under the suit: there is never a moment without pants, boxers or the suit body.
    shutdownStudio();enabled=true;
    constexpr uint32_t pants=0xF1C72AB8;
    for(int i=0;i<5;i++)gameWears(i,piece(i,0));
    gameRemoves(1);gameDresses(0,pants,0x1D4C528A);gameDresses(2,shirt,shirtCat);gameDresses(3,0xF2180BBE,kCatShoes);
    nakedWaits=boxerWears=0;
    onWait=[]{if(!word(worn[0]+80))nakedWaits++;};
    draft=basic(1);pending=31;studioWorker(nullptr);
    assert(active&&!boxerWears&&!nakedWaits&&word(worn[0]+80)==kChase[0].item);
    draft.parts[0].source=0;resetPart(draft.parts[0],0);pending=1;studioWorker(nullptr);               // another body: boxers in between
    assert(active&&boxerWears==1&&!nakedWaits&&word(worn[0]+80)==kMascot[0].item&&!wornNow(kBoxers.item));
    stopStudio();studioWorker(nullptr);
    assert(!active&&!g_outfitSaved&&!nakedWaits);
    assert(word(worn[0]+80)==pants&&word(worn[2]+80)==shirt&&word(worn[1]+80)==0);
    assert(word(worn[3]+80)==0xF2180BBE);                                  // his own shoes, not the suit feet
    // With a wardrobe outfit active, no piece is ever taken off while it is the active one.
    constexpr uint32_t mine=0xE251A9C6;
    simOutfit=mine;outfitEdits=0;
    draft=basic(1);pending=31;studioWorker(nullptr);
    assert(active&&simOutfit==kUnsavedOutfit&&hisOutfit==mine&&!outfitEdits);
    stopStudio();studioWorker(nullptr);
    assert(!active&&simOutfit==mine&&!hisOutfit&&!outfitEdits&&word(worn[2]+80)==shirt);
    draft=basic(1);pending=31;studioWorker(nullptr);assert(active);
    simOutfit=0x765D2DBE;stopStudio();studioWorker(nullptr);
    assert(!active&&simOutfit==0x765D2DBE&&!hisOutfit);                    // his newer choice stays
    simOutfit=mine;simOutfitStuck=true;outfitEdits=0;
    draft=basic(1);pending=31;studioWorker(nullptr);
    assert(!active&&!g_outfitSaved&&!outfitEdits&&word(worn[0]+80)==pants); // cannot protect it: nothing changes
    simOutfitStuck=false;simOutfit=0;pending=0;
    puts("PASS - wardrobe: his saved outfit is set aside while the suit is on, and active again after");
    // One piece gets lost while the suit comes off: it is put on again.
    draft=basic(1);pending=31;studioWorker(nullptr);assert(active);
    static int losses;losses=0;
    onWait=[]{if(stopping&&word(worn[2]+80)==0xBC75E802&&!losses++)gameRemoves(2);};
    stopStudio();studioWorker(nullptr);onWait=nullptr;
    assert(!active&&losses&&word(worn[2]+80)==shirt&&word(worn[0]+80)==pants);
    puts("PASS - never undressed: clothes before the suit comes off, boxers between bodies, lost pieces put back");
    puts("PASS - suit: street clothes the game puts back on top come off, and stay in the saved outfit");
    realStrip=false;simulatedCabin=false;
    for(int i=0;i<5;i++)gameWears(i,piece(i,0));
    puts("PASS - loadout: putting the suit head back on wears the whole suit again, head never kept as street clothes");
    // In and out of a car with a custom look on every part: it comes back exactly, even if a head refuses its tint.
    shutdownStudio();forgetLook();enabled=preview=true;
    draft=basic(0);
    for(int i=0;i<5;i++){draft.parts[i].palette=1;for(int j=0;j<3;j++)draft.parts[i].rows[j]=uint8_t(20+i*7+j);}
    setHeadStyle(1,draft.parts[1],5);
    furpack::design={};furpack::design.face[0][0]=9;furpack::design.strand[0][4]=3;
    {
        const auto look=draft;const auto paintNow=furpack::design;
        auto same=[&]{for(int i=0;i<5;i++)if(rendered[i]!=packedTint(selected(i,look.parts[i])))return false;return true;};
        pending=31;studioWorker(nullptr);assert(active&&same());
        for(unsigned refuse:{0u,2u}){
            simRefuse=refuse;simulatedCabin=true;studioWorker(nullptr);
            assert(cabin&&!stopping&&word(keys[1]+4)==kHeadStyles[8]&&!memcmp(&draft,&look,sizeof look)&&!memcmp(&applied,&look,sizeof look));
            auto n=wears;for(int k=0;k<4;k++)studioWorker(nullptr);assert(wears==n);  // no retry loop in the seat
            simRefuse=0;simulatedCabin=false;studioWorker(nullptr);studioWorker(nullptr);
            assert(!cabin&&same()&&!memcmp(&draft,&look,sizeof look)&&!memcmp(&applied,&look,sizeof look));
            assert(word(keys[1]+4)==kHeadStyles[5]&&!memcmp(&furpack::design,&paintNow,sizeof paintNow));
        }
        // The head, then the tail, refuses once on the way out: one more try brings the look back.
        static int release;
        for(int part:{1,4}){
            simulatedCabin=true;studioWorker(nullptr);assert(cabin);
            simRefuse=1u<<part;release=part==1?5:9;waitCount=0;simulatedCabin=false;
            onWait=[]{if(waitCount>=release)simRefuse=0;};
            studioWorker(nullptr);onWait=nullptr;
            assert(!simRefuse&&!cabin&&same()&&!memcmp(&applied,&look,sizeof look));
        }
        stopStudio();studioWorker(nullptr);assert(!active&&!memcmp(&draft,&look,sizeof look));
    }
    furpack::design={};
    puts("PASS - car: a custom look comes back exactly after the ears and tail were hidden");
    testHair();carTest=false;
    puts("PASS - cars: enter, idle, exit, seated changes, Take Off, stock and locked Chase and Mascot");
    testLook();
    testCamera();
    testPolice();
    testSetup();
    testModLinks();
    testPack();
    testLive();
}
