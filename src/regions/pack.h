#pragma once
#include <filesystem>
#include <array>
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
#include "paint.h"
namespace furpack {
namespace fs=std::filesystem;
using Path=fs::path;
struct Asset {const char *name,*target,*sha;};
static const Asset assets[]={
    {"strand-c.bin","platform/packs/base/models/metapeds_c.zmt","018A3246B78B77FF1D0443D37DC041F569F7CA0C98B32B52523DE827BF5870BD"},
    {"strand-m.bin","platform/packs/base/models/metapeds_m.zmt","B7D6AAB1AE48F32E926CE9CB94C51C1E6C1C44E37A6FB6288F59295E85205528"},
    {"strand-g.bin","platform/packs/base/models/metapeds_g.zmt","2C78C3DA74A76E1931F96E213DA50A7459E5D7E8D32AFBDBC9A46D47838E6C52"},
    {"strand-s.bin","platform/packs/base/models/metapeds_s.zmt","1284EE5C5CF7EC8C21CB060651AD519F82B5B1B3E3B4F731E93DAA507AF6263C"},
    {"strand-b.bin","platform/packs/base/models/metapeds_b.zmt","AC9F23A8C0DF31A32AA197FB1DD01F3668D4D4FF502667B72108E533A043A5EC"},
    {"materials.bin","platform/data/pedgarmentpresets_v2.zmt","8BF1C4DACF99E037A7D5E457FE19F2999CD67D1CC6CCC3BFAABF21D66EF60B46"},
    {"face-0.bin","textures/furverts/Mascot.dgtex","6CA2C193E9186D96C7BCD60662041B7BD00D9ECF13E2BDA518AFB4EB8CF9B619"},
    {"face-1.bin","textures/furverts/Chase.dgtex","B83C749DB639D6815D39F6957B21066F90031E4DF6F0C336EA185E9D5F457E10"},
    {"face-2.bin","textures/furverts/Apex.dgtex","09F9F5E9833BED360351F3B1401284A4FF54B81FDA4326F41025E6C94C5DAF4F"}
};
using Digest=std::array<uint8_t,32>;
static Digest digest(const Bytes& b){
    Digest d{};
    if(b.empty()||b.size()>18000000 || BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,
       const_cast<PUCHAR>(b.data()),ULONG(b.size()),d.data(),32)<0)throw "SHA256 unavailable";
    return d;
}
static Bytes read(const Path& p){
    auto size=fs::file_size(p);
    if(!size||size>18000000)throw "Unexpected file size";
    Bytes b(size);
    auto f=_wfopen(p.c_str(),L"rb");
    if(!f)throw "Cannot open asset";
    bool ok=fread(b.data(),1,b.size(),f)==b.size() && fgetc(f)==EOF;
    fclose(f);if(!ok)throw "Short read";return b;
}
static void writeNew(const Path& p,const Bytes& b){
    HANDLE file=CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw "Cannot stage file";
    DWORD written=0;
    bool ok=WriteFile(file,b.data(),DWORD(b.size()),&written,nullptr)&&written==b.size()&&FlushFileBuffers(file);
    CloseHandle(file);if(!ok){DeleteFileW(p.c_str());throw "Cannot finish file";}
}
static bool wanted(const Plan& p,int index){
    if(index<5)return p.strand[0][index]||p.strand[1][index];
    if(index==5){
        for(int h=1;h<=2;h++)for(int i=0;i<7;i++)if(p.face[h][i]&&(h!=1||i!=2))return true;
        return false;
    }
    // VISE builds its pool list once. Reserve even unpainted heads on explicit Save.
    return index==6||index==7;
}
static Bytes makeAsset(const Path& folder,int i,const Plan& p){
    auto& a=assets[i];
    Bytes b=read(folder/a.name);
    auto hash=digest(b);
    char hex[65];for(int k=0;k<32;k++)snprintf(hex+2*k,3,"%02X",hash[k]);
    if(strcmp(hex,a.sha))throw "Template mismatch";
    if(!(i<6?patchPso(b,i,p):texture(b,p.face[i-6])))throw "Invalid template data";
    return b;
}
struct State {
    char tag[8]={'F','U','R','P','A','C','K',1};
    Plan plan{};
    Digest owned[9]{};
};
static State loadState(const Path& path){
    State current{};
    if(!fs::exists(path))return current;
    auto b=read(path);if(b.size()!=sizeof current||memcmp(b.data(),current.tag,8))throw "Bad pack receipt";
    memcpy(&current,b.data(),b.size());
    if(!valid(current.plan))throw "Bad pack selection";
    return current;
}
static void noLinks(Path p,const Path& base){
    p.make_preferred();
    Path boundary=base;boundary.make_preferred();
    while(!p.empty()&&p!=p.root_path()){
        auto flag=GetFileAttributesW(p.c_str());
        if(flag!=INVALID_FILE_ATTRIBUTES && (flag&FILE_ATTRIBUTE_REPARSE_POINT)){
            static thread_local std::string message;
            message="Linked mod folder: "+p.u8string();
            throw message.c_str();
        }
        if(!_wcsicmp(p.c_str(),boundary.c_str()))return;
        p=p.parent_path();
    }
    throw "Invalid mod folder";
}
struct Change {
    Path target,temp,old;
    Digest previous{};
    bool staged=false,moved=false,installed=false;
};
// Build all outputs before committing. No foreign or modified override may
// be replaced. Keep old files until the final receipt is installed.
static void publish(const Path& data,const Path& mods,const Plan& p,bool clearing){
    if(!valid(p)||!(atStart||ready()))throw "Unsupported game or bad settings";
    const Path base=mods.parent_path();
    Path receipt=data/"regions-v1.dat";
    noLinks(receipt,base);
    State old=loadState(receipt),next{};next.plan=p;
    Change edits[10]{};
    try{
        for(int i=0;i<10;i++){
            auto& e=edits[i];bool last=i==9;
            bool add=last||(!clearing&&wanted(p,i));
            if(!last&&!add&&old.owned[i]==Digest{})continue;
            e.target=last?receipt:mods/assets[i].target;
            noLinks(e.target,base);
            if(fs::exists(e.target)){
                e.previous=digest(read(e.target));
                if(!last&&old.owned[i]!=e.previous){
                    writeLog(assets[i].target);throw "Another mod owns the target";
                }
            }
            if(!last && !add && e.previous==Digest{}){e.target.clear();continue;}
            fs::create_directories(e.target.parent_path());
            e.temp=e.target;e.temp+=L".furry-new";
            e.old=e.target;e.old+=L".furry-old";
            if(fs::exists(e.old)||fs::exists(e.temp))throw "Unfinished export found";
            if(add){
                Bytes file;
                if(last){
                    file.resize(sizeof next);memcpy(file.data(),&next,sizeof next);
                }else{
                    file=makeAsset(data/"regions-080",i,p);
                    next.owned[i]=digest(file);
                }
                writeNew(e.temp,file);e.staged=true;
                if(digest(read(e.temp))!=digest(file))throw "Export readback failed";
            }
            breathe();
        }
        if(!(atStart||ready())||(!clearing&&!enabled))throw "Export cancelled";
        for(auto& e:edits)if(!e.target.empty()){
            if(e.previous!=Digest{}){
                if(digest(read(e.target))!=e.previous||!MoveFileW(e.target.c_str(),e.old.c_str()))
                    throw "File changed during export";
                e.moved=true;
            }
            if(e.staged){
                if(!MoveFileW(e.temp.c_str(),e.target.c_str()))throw "Cannot install override";
                e.staged=false;e.installed=true;
            }
        }
    }catch(...){
        for(int i=9;i>=0;i--){
            auto& e=edits[i];
            if(e.installed)DeleteFileW(e.target.c_str());
            if(e.moved&&!MoveFileW(e.old.c_str(),e.target.c_str()))writeLog("FURVERTS: recover .furry-old backup");
            if(e.staged)DeleteFileW(e.temp.c_str());
        }
        throw;
    }
    for(int i=0;i<10;i++){
        if(edits[i].moved&&!DeleteFileW(edits[i].old.c_str()))writeLog("FURVERTS: check .furry-old backup");
        if(i<9&&!edits[i].target.empty()){
            char s[160];snprintf(s,sizeof s,"Region pack %s %s",edits[i].installed?"staged":"removed",assets[i].target);
            writeLog(s);
        }
    }
}
}
