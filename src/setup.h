#pragma once
// First start. Two jobs, both only on the mod's own files:
//  1. An older version kept its files in a folder that ended in .furry. They are renamed to the folder used now.
//  2. The colour and face files are made from the player's own game, which is only read. Every file is checked by
//     SHA-256 before it counts, so this runs once and again only if a file is missing or damaged.
#include <atomic>
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")
extern "C" int32_t furverts_prepare(const wchar_t* game,const wchar_t* out,char* why,size_t cap); // prepare\src\lib.rs
namespace setup {
namespace fs=std::filesystem;
constexpr wchar_t kDataFolder[]=L"\\plugins\\Kerosene\\addons\\",kFaceFolder[]=L"\\mods\\textures\\";
static bool exists(const std::wstring& p){return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES;}

// ---- files of an older version ---------------------------------------------------------------------
static bool oldCopy=false; // the older mod file is still there: two copies must not run together
static bool rename(const std::wstring& from,const std::wstring& to){
    if(exists(to)&&!RemoveDirectoryW(to.c_str()))return false; // only an empty folder goes away
    return MoveFileW(from.c_str(),to.c_str())!=0;
}
static bool carryOver(const std::wstring& base){
    const std::wstring data=base+kDataFolder,faces=base+kFaceFolder;
    WIN32_FIND_DATAW f{};
    HANDLE h=FindFirstFileW((data+L"*.furry").c_str(),&f);
    if(h==INVALID_HANDLE_VALUE)return false;
    bool moved=false;
    do{
        if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))continue;
        const std::wstring old=data+f.cFileName;
        if(!exists(old+L"\\look-v1.dat")&&!exists(old+L"\\regions-v1.dat")&&!exists(old+L"\\palette-vibrant.bin"))continue;
        // Both or neither: the saved settings name the painted faces they belong to.
        const std::wstring paint=faces+f.cFileName;
        const bool has=exists(paint+L"\\Mascot.dgtex")||exists(paint+L"\\Chase.dgtex");
        if(has&&!rename(paint,faces+L"furverts"))break;
        moved=rename(old,data+L"furverts");
        if(!moved&&has)MoveFileW((faces+L"furverts").c_str(),paint.c_str());
        break;
    }while(FindNextFileW(h,&f));
    FindClose(h);
    return moved;
}
// Called while the plugin loads, before VISE lists the painted faces.
static void atLoad(const std::wstring& base,const std::wstring& self){
    const auto cut=self.find_last_of(L"\\/");
    // VISE runs a copy named like the file, with numbers before the ending.
    oldCopy=_wcsnicmp(self.c_str()+(cut==std::wstring::npos?0:cut+1),L"Furry.",6)!=0&&exists(base+L"\\plugins\\Furry.asi");
    if(!oldCopy)carryOver(base);
}

// ---- the game folder -------------------------------------------------------------------------------
static bool gameIn(std::wstring p,std::wstring& out){
    while(!p.empty()&&(p.back()==L'\\'||p.back()==L'/'||p.back()==L' '||p.back()==L'\r'||p.back()==L'\n'||p.back()==L'"'))p.pop_back();
    while(!p.empty()&&(p.front()==L'"'||p.front()==L' '||p.front()==0xFEFF))p.erase(0,1);
    if(p.size()<3||p.size()>1000)return false;
    if(p.size()>4&&!_wcsicmp(p.c_str()+p.size()-4,L".exe")){
        const auto cut=p.find_last_of(L"\\/");
        if(cut==std::wstring::npos)return false;
        p.resize(cut);
    }
    if(!exists(p+L"\\game_scarlett_master.exe"))return false;
    out=p;return true;
}
// VODKA is started with the game's path. game-folder.txt in the data folder is a way out if that ever changes.
static bool findGame(const wchar_t* command,const std::wstring& data,std::wstring& out){
    int n=0;bool found=false;
    if(auto args=CommandLineToArgvW(command,&n)){
        for(int i=1;i<n&&!found;i++)found=gameIn(args[i],out);
        LocalFree(args);
    }
    if(found)return true;
    wchar_t env[1024];const DWORD len=GetEnvironmentVariableW(L"LARP_GAME_DIR",env,_countof(env));
    if(len&&len<_countof(env)&&gameIn(env,out))return true;
    if(FILE* f=_wfopen((data+L"\\game-folder.txt").c_str(),L"rb")){
        char text[2048];const size_t got=fread(text,1,sizeof text-1,f);fclose(f);text[got]=0;
        wchar_t wide[2048];
        if(MultiByteToWideChar(CP_UTF8,0,text,-1,wide,_countof(wide))&&gameIn(wide,out))return true;
    }
    return false;
}

// ---- making the files ------------------------------------------------------------------------------
enum State{Idle,Running,Done,Failed};
#ifdef FURRY_SIM
static std::atomic<int> state{Done};
#else
static std::atomic<int> state{Idle};
#endif
static std::atomic<bool> making{false};
static bool made=false;      // written before state changes to Done
static char reason[200]="";  // written before state changes to Failed
static std::wstring dataFolder;
static bool complete(const fs::path& data){
    try{
        const auto p=furpack::read(data/"palette-vibrant.bin");
        if(p.size()!=20+256*64*3+2||memcmp(p.data(),"FPAL",4))return false;
        for(auto& a:furpack::assets){
            const auto d=furpack::digest(furpack::read(data/"regions-080"/a.name));
            char hex[65];for(int k=0;k<32;k++)snprintf(hex+2*k,3,"%02X",d[k]);
            if(strcmp(hex,a.sha))return false;
        }
        return true;
    }catch(...){return false;}
}
static int make(const wchar_t* command,const std::wstring& data){
    if(complete(data))return Done;
    making=true;
    std::wstring game;
    if(!findGame(command,data,game)){snprintf(reason,sizeof reason,"the game folder was not found");return Failed;}
    char why[160]="";
    if(furverts_prepare(game.c_str(),data.c_str(),why,sizeof why)){snprintf(reason,sizeof reason,"%s",why);return Failed;}
    if(!complete(data)){snprintf(reason,sizeof reason,"the files are not the expected ones, is the game modified?");return Failed;}
    made=true;return Done;
}
static DWORD WINAPI worker(void* self){
    int result=Failed;
    try{result=make(GetCommandLineW(),dataFolder);}catch(...){snprintf(reason,sizeof reason,"not enough memory");}
    state=result;
    FreeLibraryAndExitThread((HMODULE)self,0);
}
static void start(const char* data){
    int idle=Idle;
    if(!data||!data[0]||!state.compare_exchange_strong(idle,Running))return;
    dataFolder=fs::u8path(data).wstring();
    while(!dataFolder.empty()&&dataFolder.back()==L'\\')dataFolder.pop_back();
    HMODULE self=nullptr; // stays loaded until the thread is through
    HANDLE t=GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCWSTR)&worker,&self)?CreateThread(nullptr,8<<20,worker,self,0,nullptr):nullptr;
    if(t)CloseHandle(t);
    else{if(self)FreeLibrary(self);snprintf(reason,sizeof reason,"Windows refused a thread");state=Failed;}
}
// The very first start, before VISE's texture plugin (later in the alphabet) lists the painted faces: make the files
// and both faces right now, so nobody has to restart. If anything is in the way, the normal way is still to come.
static bool firstStart(const std::wstring& base,const wchar_t* command){
    const std::wstring data=base+kDataFolder+L"furverts";
    if(oldCopy||state!=Idle||!exists(base+L"\\plugins\\Kerosene.asi"))return false;
    if(exists(data+L"\\regions-v1.dat"))return false; // not the first
    bool ok=false;
    furpack::atStart=true;
    try{
        fs::create_directories(data);
        if(make(command,data)==Done){furpack::publish(data,fs::path(base)/"mods",{},false);ok=true;}
    }catch(...){}
    furpack::atStart=false;
    making=made=false;reason[0]=0;
    if(ok)state=Done;
    return ok;
}
static DWORD WINAPI firstStartThread(void*){
    wchar_t path[1024]{};const DWORD n=GetModuleFileNameW(nullptr,path,1024);
    auto* cut=n&&n<1024?wcsrchr(path,L'\\'):nullptr;
    if(cut&&!_wcsicmp(cut+1,L"vodka.exe")){*cut=0;firstStart(path,GetCommandLineW());}
    return 0;
}
static void beforeFaces(){ // from vise_plugin_init, which runs on VISE's own thread; ours only has a larger stack
    if(HANDLE t=CreateThread(nullptr,8<<20,firstStartThread,nullptr,0,nullptr)){WaitForSingleObject(t,INFINITE);CloseHandle(t);}
}
static bool settled(){return state==Done||state==Failed;}
// On the game's thread: tell the player, then let the new files be used.
static bool tick(){
    static bool toldStart=false,toldEnd=false;
    if(making&&!toldStart){toldStart=true;note("First start: reading the suit colours from your game. This takes a few seconds.");}
    if(!settled())return false;
    if(!toldEnd){
        toldEnd=true;
        if(state==Failed){
            char line[300];snprintf(line,sizeof line,"Setup did not finish: %s. See the guide on the download page.",reason);note(line);
        }
        else if(made)furlive::shapesFailed=false;
    }
    return true;
}
}
