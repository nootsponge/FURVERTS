#pragma once
#include "pack.h"
static bool saveFailed=false; // the last autosave did not finish
namespace furpack {
static Plan design{},queued{},saved{}; // saved = what the next launch will show
static Plan atLaunch{};                 // what this launch loaded (live strands compare with it)
static Digest faceAtLaunch[3]{};
static bool working=false,initial=true;
static bool loading=false; // replacing the plan: edits wait. An autosave does not block them.
static const char* faceRegion(int h,int j){
    static const char* const names[]={"Main coat","Cheeks","Muzzle","Nose","Inner ears","Brows and eye rims","Tongue",
        "Irises","Pupils","Eye whites","Outer ears","Muzzle spots","Teeth","Crown"};
    if(h==2&&j==11)return "Eye patches";
    if(h==2&&j==6)return "Mouth detail";
    return j>=0&&j<14?names[j]:"";
}
static int strandFamily(int part,int source){
    return source==2||(part==1&&source==4)?1:0; // Apex and Cat use the Apex meshes
}
static int unsaved(){
    int n=0;
    for(int h=0;h<2;h++)for(int j=0;j<14;j++)n+=design.face[h][j]!=saved.face[h][j];
    for(int h=0;h<1;h++)for(int j=0;j<5;j++)n+=design.strand[h][j]!=saved.strand[h][j];
    return n;
}
static void edit(void* arg,int32_t v){
    int n=int(intptr_t(arg));
    if(loading||n<0||n>=52||v<0||v>=(n<42?kFaceColours:kStrandColours)){refresh=true;return;}
    if(n<42)design.face[n/14][n%14]=uint8_t(v);
    else design.strand[(n-42)/5][(n-42)%5]=uint8_t(v);
}
static void run(void* arg){
    int mode=int(intptr_t(arg));
    try{
        wchar_t path[1024]{};
        DWORD n=GetModuleFileNameW(nullptr,path,_countof(path));
        if(!n||n>=_countof(path)||!g_logDir[0]||!ready())throw "Unsupported host";
        Path host(path),data=fs::u8path(g_logDir);
        auto base=host.parent_path();
        if(_wcsicmp(host.filename().c_str(),L"vodka.exe")||
            !fs::equivalent(data,base/"plugins/Kerosene/addons/furverts"))throw "Check VODKA plugin folder";
        if(mode>=2){
            auto state=loadState(data/"regions-v1.dat");
            design=saved=state.plan;refresh=true;
            if(mode==3){
                atLaunch=saved;
                for(int h=0;h<3;h++)faceAtLaunch[h]=state.owned[6+h];
            }
            if(mode==2)note("FURVERTS: loaded next-launch settings");
        }else{
            if(mode==1){
                if(!enabled)throw "Colour editing is off";
                for(int i=0;i<9;i++)if(wanted(queued,i)&&!fs::exists(base/"plugins"/(i<6?"vise-vfs.asi":"vise-textures.asi")))
                    throw "Required VISE plugin missing";
            }
            publish(data,base/"mods",queued,mode==0);
            saved=queued;if(!mode)design=queued;
            refresh=true;
            bool setup=false;
            for(int h=0;h<2;h++)setup|=faceAtLaunch[h]==Digest{};
            if(!mode)note("FURVERTS: pack removed. Restart VODKA.");
            else if(static bool told=false;setup&&!told){told=true;note("FURVERTS: ready. Restart the game once so face paint can change live.");}
        }
    }catch(const char* err){note(err);}
    catch(const std::exception& err){writeLog(err.what());note("FURVERTS: colour files could not be saved.");}
    catch(...){note("FURVERTS: region export failed");}
    if(mode==1)saveFailed=unsaved()>0&&!memcmp(&design,&queued,sizeof design);
    working=loading=false;
}
static void queue(void* arg){
    if(working){g_api->notify(g_api->context,"FURVERTS: export busy");return;}
    queued=arg?design:Plan{};
    if(intptr_t(arg)==1){
        memset(queued.face[2],0,sizeof queued.face[2]);
        memset(queued.strand[1],0,sizeof queued.strand[1]);
        saveFailed=false;
    }
    loading=intptr_t(arg)!=1;
    working=g_api->post_job(g_api->context,"FURVERTS save",run,arg)==KEROSENE_OK;
    if(!working){loading=false;g_api->notify(g_api->context,"FURVERTS: queue full");}
}
static void reset(){design=saved=atLaunch={};for(auto& d:faceAtLaunch)d={};working=loading=false;initial=true;}
}
