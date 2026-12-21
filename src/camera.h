#pragma once
#include <cmath>
// Studio camera: while the Studio is open a script camera frames the part being edited, Jason stands still,
// and for the footpaws he lies on his back. Everything ends when the Studio closes.
// Camera type, scenario call and ray test follow Kerosene's freecam, animations and spooner (MIT).
namespace cam {
enum Shot:uint8_t{Off,Wide,Head,Body,Paws,Tail,Feet};
struct Frame{Vector3 at,look;float fov;};
static Vector3 v3(float x,float y,float z){Vector3 v;v.x=x;v.y=y;v.z=z;return v;}
static Vector3 plus(Vector3 a,Vector3 b,float k=1){return v3(a.x+b.x*k,a.y+b.y*k,a.z+b.z*k);}
static float length(Vector3 a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
static float apart(Vector3 a,Vector3 b){return length(plus(a,b,-1));}
static bool finite(Vector3 a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
struct Body3{Vector3 origin,forward,head,foot;bool bones;}; // origin: the ped's own position, about a metre up
static bool lyingDown(const Body3& b){return b.bones&&b.head.z-b.foot.z<0.6f;}
// The panel covers the left quarter, so aim a little to the left of him: he stands in the free part of the picture.
static void clearPanel(Frame& f){
    auto d=plus(f.look,f.at,-1);
    float flat=std::sqrt(d.x*d.x+d.y*d.y);
    if(flat<0.05f)return;
    float side=length(d)*std::tan(f.fov*0.5f*0.01745329f)*0.36f;
    f.look=plus(f.look,v3(-d.y/flat,d.x/flat,0),side);
}
static Frame frameFor(Shot s,const Body3& b){
    struct Place{float forward,right,up,lookForward,lookUp,fov;};
    static constexpr Place places[]={{},{3.6f,0,0.15f,0,-0.02f,40},{1.35f,0.15f,0.74f,0,0.74f,38},
        {2.2f,0.25f,0.25f,0,0.2f,40},{1.9f,0.25f,0,0,-0.1f,36},{-1.9f,0.8f,0.1f,-0.2f,-0.2f,40},{1.5f,0.2f,-0.55f,0,-0.85f,38}};
    Frame f{};
    if(s==Feet&&lyingDown(b)){
        auto d=v3(b.foot.x-b.head.x,b.foot.y-b.head.y,0);
        float n=length(d);
        if(n>0.3f){
            d=v3(d.x/n,d.y/n,0);
            f.at=plus(plus(b.foot,d,1.35f),v3(0,0,1),0.45f);f.look=plus(b.foot,v3(0,0,1),0.05f);f.fov=38;
            clearPanel(f);return f;
        }
    }
    const auto& p=places[s];
    auto right=v3(b.forward.y,-b.forward.x,0);
    f.at=plus(plus(plus(b.origin,b.forward,p.forward),right,p.right),v3(0,0,1),p.up);
    f.look=plus(plus(b.origin,b.forward,p.lookForward),v3(0,0,1),p.lookUp);f.fov=p.fov;
    if(s==Head&&b.bones&&b.head.z-b.origin.z>0.3f){
        float lift=b.head.z+0.08f-f.look.z;f.at.z+=lift;f.look.z+=lift;
    }
    clearPanel(f);return f;
}
static Frame ease(const Frame& a,const Frame& b,float k){
    return {plus(a.at,plus(b.at,a.at,-1),k),plus(a.look,plus(b.look,a.look,-1),k),a.fov+(b.fov-a.fov)*k};
}
static void angles(const Frame& f,float& pitch,float& yaw){ // degrees; yaw 0 looks along +y
    auto d=plus(f.look,f.at,-1);
    pitch=std::atan2(d.z,std::sqrt(d.x*d.x+d.y*d.y))*57.29578f;
    yaw=std::atan2(-d.x,d.y)*57.29578f;
}
// Decides where the camera wants to be. It never follows him while he lies down or gets up: it waits until he has
// settled and then moves once.
struct Director{
    Frame goal{};Shot shot=Off;
    Vector3 rest{};unsigned long long since=0;
    Body3 stood{};bool known=false;
    void set(Shot s,const Frame& f){shot=s;goal=f;}
    void aim(Shot want,const Body3& b,unsigned long long t,bool goingDown){
        if(!known||apart(b.head,rest)>0.05f){rest=b.head;since=t;}
        const bool settled=t-since>300,down=lyingDown(b);
        if(!known||(settled&&!down&&want!=Feet)){stood=b;known=true;}
        if(want==Feet){
            if(down&&settled){
                auto next=frameFor(Feet,b);
                if(shot!=Feet||apart(next.look,goal.look)>0.5f)set(Feet,next);
            }else if(shot==Off)set(Wide,frameFor(Wide,stood));
            else if(!down&&!goingDown&&shot!=Feet)set(Feet,frameFor(Feet,b)); // he could not lie down: look at his feet
            return;
        }
        auto next=frameFor(want,settled&&!down?b:stood);
        if(want!=shot||(settled&&!down&&apart(next.at,goal.at)>0.35f))set(want,next);
    }
};
#ifndef FURRY_SIM
static constexpr uint32_t kCamera=0x019286A9,                       // joaat("DEFAULT_SCRIPTED_CAMERA")
    kLying=0xC244946D;                                              // ground on back (B8843E57, sunbathe, does not take on Jason)
static constexpr uint32_t kHeadBone=0x34C53E77,kLeftFoot=0x3EC3BB37,kRightFoot=0xAFCE3373;
static int handle=-1;
static bool degrees=false,haveFrame=false,refused=false,standing=false; // build 1794606036 uses radians (seen in game)
static int misses=0;
static int lying=0,boneWay=-1;                                      // lying: 0 up, 1 straight down asked, 2 full move asked, 3 down
static Frame now{};
static Director director;
static Entity who{};
static ULONGLONG checkAt=0,poseAt=0,retryAt=0;
static bool boneAt(int way,const char* name,uint32_t hash,Vector3& out){
    __try{
        if(way<2){
            int index=way?vh::invoke<int>(0x3893EDB145357016ull,who,int(hash)):vh::invoke<int>(0x3893EDB145357016ull,who,name);
            if(index<0||index==0xFFFF)return false;
            out=vh::invoke<Vector3>(0xCB97E35A7D305AF1ull,who,index);
        }else out=vh::invoke<Vector3>(0xBF1794B1E83F8039ull,who,int(hash),Vector3{});
    }__except(1){return false;}
    return finite(out);
}
// Three documented ways to ask for a bone; the one that gives a sensible standing body is kept.
static bool bones(int way,Vector3 origin,Vector3& head,Vector3& foot){
    Vector3 l,r; // joaat of skel_head, skel_l_foot, skel_r_foot
    if(!boneAt(way,"skel_head",kHeadBone,head)||!boneAt(way,"skel_l_foot",kLeftFoot,l)||!boneAt(way,"skel_r_foot",kRightFoot,r))return false;
    foot=v3((l.x+r.x)/2,(l.y+r.y)/2,(l.z+r.z)/2);
    return apart(head,origin)<2.5f&&apart(foot,origin)<2.5f&&apart(head,foot)>0.8f;
}
static bool body(Body3& b){
    __try{
        b.origin=vh::invoke<Vector3>(0x6C660BB25792A0F9ull,who,FALSE);
        auto front=vh::invoke<Vector3>(0x4F1ED7B7E7660CD7ull,who,v3(0,1,0));
        b.forward=plus(front,b.origin,-1);
    }__except(1){return false;}
    b.forward.z=0;float n=length(b.forward);
    if(!finite(b.origin)||!(n>0.2f&&n<2))return false;
    b.forward=v3(b.forward.x/n,b.forward.y/n,0);
    if(boneWay==-1){
        boneWay=-2;
        for(int w=0;w<3&&boneWay<0;w++)if(bones(w,b.origin,b.head,b.foot)&&b.head.z-b.foot.z>1.1f)boneWay=w;
        char s[80];snprintf(s,sizeof s,"Camera: body points %s (%d)",boneWay<0?"unavailable":"found",boneWay);writeLog(s);
    }
    b.bones=boneWay>=0&&bones(boneWay,b.origin,b.head,b.foot);
    if(!b.bones)b.head=b.foot=b.origin;
    return true;
}
// On his feet, on foot, on dry ground, alive.
static bool fit(){
    __try{
        return !vh::invoke<BOOL>(0xE2DA35F466854298ull,who,FALSE,FALSE,FALSE)&&!vh::invoke<BOOL>(0xED6A4B3D621CD89Cull,who)&&
            !vh::invoke<BOOL>(0xA7E3A4AAB81B1688ull,who)&&!vh::invoke<BOOL>(0x7736AFC7CCE82124ull,who,TRUE)&&
            !vh::invoke<BOOL>(0x0E3B205C046D5EFDull,who)&&!vh::invoke<BOOL>(0x20D007B80AB8D37Full);
    }__except(1){return false;}
}
static bool dry(){
    __try{return !vh::invoke<BOOL>(0x53BB98DC221A3EDAull,who)&&!vh::invoke<BOOL>(0xB68DFF497791C813ull,who);}__except(1){return false;}
}
static void relax(){__try{vh::invoke<void>(0xE9500D321E10C3EDull,who,TRUE,FALSE);}__except(1){}}
// Straight up from the ground, without the slow get-up move (CLEAR_PED_TASKS_IMMEDIATELY, as Kerosene does for its climbs).
static void getUp(){__try{vh::invoke<void>(0x834CDF67555CB075ull,who,TRUE,FALSE);}__except(1){}}
static void stand(){__try{vh::invoke<void>(0x126CE6A66E641EC1ull,who,20000);}__except(1){}}
static void lieDown(BOOL move){
    __try{
        vh::invoke<void>(0xE9500D321E10C3EDull,who,TRUE,FALSE);
        vh::invoke<void>(0xEDD6EAB0ADB4ABC9ull,who,kLying,-1,move,0u,-1.0f,FALSE);
    }__except(1){}
}
// Never put the camera behind a wall: stop short of the first thing between it and him.
static void clearView(Frame& f){
    __try{
        int h=vh::invoke<int>(0x5CE1AA79C886F927ull,f.look,f.at,7,who,7);
        alignas(16) uint64_t hit[2]={},end[2]={},normal[2]={},ent[2]={};
        uint32_t st=vh::invoke<uint32_t>(0xAEF704E212175383ull,h,(uint64_t*)hit,(uint64_t*)end,(uint64_t*)normal,(uint64_t*)ent,FALSE);
        if(st!=2||!(hit[0]&0xFF))return;
        Vector3 p{};memcpy(&p,end,12);
        if(finite(p)&&apart(p,f.look)<apart(f.at,f.look))f.at=plus(f.look,plus(p,f.look,-1),0.85f);
    }__except(1){}
}
static void place(){
    float pitch,yaw;angles(now,pitch,yaw);
    float k=degrees?1.f:0.01745329f;
    __try{
        vh::invoke<void>(0x611B6219061182BEull,handle,now.at,FALSE);
        vh::invoke<void>(0xF52878E69C20597Eull,handle,v3(pitch*k,0,yaw*k),2,FALSE);
        vh::invoke<void>(0x77262BD6D89991A6ull,handle,now.fov);
    }__except(1){}
}
static void stop(){
    if(handle>=0){
        __try{
            vh::invoke<void>(0x1B6BD1B0CCD7EE98ull,FALSE,FALSE,0,TRUE,FALSE,0);
            vh::invoke<void>(0x9EC7FF3778D6A435ull,handle,FALSE);
            vh::invoke<void>(0x2802AEBAB1981F49ull,handle,FALSE);
        }__except(1){}
    }
    if(lying)getUp();else if(standing)relax(); // up from the ground, his controls back
    handle=-1;haveFrame=standing=false;lying=0;director=Director{};
}
static void show(){
    vh::invoke<void>(0x9EC7FF3778D6A435ull,handle,TRUE);
    vh::invoke<void>(0x1B6BD1B0CCD7EE98ull,TRUE,FALSE,0,TRUE,FALSE,0);
}
// 1 shown, 0 the game's own camera took the picture back, -1 something else has it (a cutscene).
static int shown(){
    __try{return vh::invoke<BOOL>(0x3AC92C60BBEA0759ull,handle)?1:vh::invoke<BOOL>(0xB7CB1BED799F158Eull)?0:-1;}__except(1){return -1;}
}
static void showAgain(){__try{show();}__except(1){}}
static bool start(){
    __try{
        if(!vh::invoke<BOOL>(0xB7CB1BED799F158Eull))return false; // a cutscene or another camera has the picture
        auto at=vh::invoke<Vector3>(0xF467A691A6ACDFDFull),rot=vh::invoke<Vector3>(0xA7D6A859FDAD2D4Aull,2);
        float fov=vh::invoke<float>(0x311391AF095691A5ull);
        degrees=std::fabs(rot.x)>1.7f||std::fabs(rot.z)>6.4f; // too large for radians
        float k=degrees?0.01745329f:1.f;
        now.at=at;now.fov=fov>5&&fov<120?fov:50;
        now.look=plus(at,v3(-std::sin(rot.z*k)*std::cos(rot.x*k),std::cos(rot.z*k)*std::cos(rot.x*k),std::sin(rot.x*k)),3);
        handle=vh::invoke<int>(0x15B993B9A8320786ull,kCamera,FALSE);
        if(handle<0){refused=true;return false;}
        haveFrame=true;place();show();
    }__except(1){refused=true;return false;}
    checkAt=GetTickCount64()+400;misses=0;poseAt=0;return true;
}
static void tick(double dt,Shot want){
    if(want==Off)refused=false; // a new try each time the menu opens
    if(handle<0&&(want==Off||refused))return;
    auto t=GetTickCount64();
    auto me=playerNow();
    if(want==Off||!ready()||!me.valid()||(handle>=0&&!(me==who))){stop();return;}
    if(handle<0){
        if(t<retryAt)return;
        retryAt=t+500;who=me;
        if(jasonGender(who)<0||!fit()||!start())return;
        char s[80];snprintf(s,sizeof s,"Camera: on (%s)",degrees?"degrees":"radians");writeLog(s);
    }else if(!fit()){stop();retryAt=t+1000;return;}
    if(t>=checkAt){ // the game can take the picture back, most often just after loading: ask again, never give up for good
        checkAt=t+400;
        int on=shown();
        if(on>0)misses=0;
        else if(on<0){stop();retryAt=t+1000;return;}
        else if(++misses<=5){if(misses==1)writeLog("Camera: the game kept its own view, asking again");showAgain();}
        else{writeLog("Camera: still not shown, starting over");stop();retryAt=t+1500;return;}
    }
    Body3 b{};
    if(!body(b)){stop();retryAt=t+1000;return;}
    // Pose. Asked again now and then, so it also ends by itself if FURVERTS stops without cleaning up.
    if(want==Feet&&dry()){
        // Straight into the pose: the game's own lie-down move takes 4.5 s. That one only if the short way does not take.
        if(!lying){lying=1;standing=false;poseAt=t;lieDown(FALSE);}
        else if(lying<3&&lyingDown(b)){
            char s[80];snprintf(s,sizeof s,"Camera: lying down after %llu ms%s",t-poseAt,lying==2?" (full move)":"");writeLog(s);lying=3;
        }else if(lying==1&&boneWay>=0&&t-poseAt>2000){lying=2;poseAt=t;lieDown(TRUE);}
    }else{
        if(lying){lying=0;getUp();standing=true;poseAt=t+500;writeLog("Camera: up at once");} // a moment to land, then he holds still
        else if(!poseAt||t>=poseAt){standing=true;poseAt=t+15000;stand();}
    }
    director.aim(want,b,t,lying&&(boneWay<0||t-poseAt<9000));
    Frame clear=director.goal;clearView(clear);
    now=ease(now,clear,1.f-std::exp(-float(dt>0.1?0.1:dt)*5.f));
    place();
}
static void shutdown(){stop();refused=false;retryAt=0;boneWay=-1;}
#endif
}
