#pragma once
// Addon-owned texture and garment copies for VISE. No live engine pointers here.
namespace furpack {
// While plugins load there is no game script to yield to, and ViceHook may not know the game yet.
static bool atStart=false;
static void breathe(){if(!atStart)WAIT(0);}
using Bytes=std::vector<uint8_t>;
struct Plan { uint8_t face[3][14], strand[2][5]; };
static_assert(sizeof(Plan)==52);
static constexpr const char* labels[]={"Stock","Black","Grey","White","Brown","Orange","Red",
    "Magenta","Lilac","Blue","Sky blue","Teal","Lime","Yellow"};
static constexpr uint32_t rgb[]={0,0x171719,0x808187,0xeaeaea,0x704127,0xe56a14,0xc5282c,
    0xca2684,0xba89e3,0x224ed7,0x78bbee,0x1ea6a4,0x99cd36,0xf3cb35};
// joaat names of existing presets from hair_color_presets_database.
static constexpr uint32_t hair[]={0x297df34a,0x2f94d443,0xf10b4e6a,0x2861d94e,0x54ac0d8c,
    0x3a29262a,0x080f4654,0x0ac7196e,0x82ef241d,0x21268fef,0xd9b2be47,0x519ff843,0x5c25a6f5,0x2ee36d5e};
static_assert(_countof(labels)==_countof(rgb)&&_countof(rgb)==_countof(hair));
// Face paint uses 256 colours: 0 stock, 1-13 the named set above (as saved by 0.8-0.11),
// 14-25 greys, 26-39 natural fur tones, 40-255 a 24-hue x 9-tone grid. Authored here, no game data.
static constexpr int kFaceColours=256,kStrandColours=int(_countof(hair));
static uint32_t hsv(int hue,int sat,int val){ // hue 0-359, sat and val 0-100
    float h=hue/60.f,s=sat/100.f,v=val/100.f*255.f;
    int i=int(h)%6;float f=h-int(h);
    float p=v*(1-s),q=v*(1-s*f),t=v*(1-s*(1-f)),r,g,b;
    switch(i){case 0:r=v;g=t;b=p;break;case 1:r=q;g=v;b=p;break;case 2:r=p;g=v;b=t;break;
        case 3:r=p;g=q;b=v;break;case 4:r=t;g=p;b=v;break;default:r=v;g=p;b=q;}
    return uint32_t(r+.5f)<<16|uint32_t(g+.5f)<<8|uint32_t(b+.5f);
}
static uint32_t faceRgb(int v){
    static constexpr uint32_t naturals[14]={0xfff6e5,0xf3e5c8,0xd8b98a,0xc39a6b,0xe0a040,0xb5763a,0xd2691e,
        0xb4471c,0x7b3f1d,0x4e2a16,0x33200f,0x6b5b4e,0x8b7d6b,0xe8b4b8};
    static constexpr int tones[9][2]={{100,35},{95,55},{90,75},{85,95},{60,100},{40,100},{22,100},{45,70},{30,50}};
    if(v<=0||v>=kFaceColours)return 0;
    if(v<14)return rgb[v];
    if(v<26){uint32_t g=uint32_t(16+(v-14)*218/11);return g<<16|g<<8|g;}
    if(v<40)return naturals[v-26];
    v-=40;
    return hsv(v%24*15,tones[v/24][0],tones[v/24][1]);
}
static bool valid(const Plan& p){
    for(auto& row:p.strand)for(auto v:row)if(v>=kStrandColours)return false;
    return true; // every face byte is a colour
}
struct Pixel{int r,g,b;};
static Pixel colour(unsigned c){return {int(c>>16),int(c>>8&255),int(c&255)};}
static Pixel unpack(unsigned c){return {int(c>>11)*255/31,int(c>>5&63)*255/63,int(c&31)*255/31};}
static uint16_t pack(Pixel p){
    return uint16_t(((p.r*31+127)/255<<11)|((p.g*63+127)/255<<5)|((p.b*31+127)/255));
}
static Pixel mix(Pixel a,Pixel b,int x,int y){
    return {(x*a.r+y*b.r)/(x+y),(x*a.g+y*b.g)/(x+y),(x*a.b+y*b.b)/(x+y)};
}
static void bcPalette(Pixel* c,uint16_t a,uint16_t b){
    c[0]=unpack(a);c[1]=unpack(b);
    c[2]=mix(c[0],c[1],a>b?2:1,1);
    c[3]=a>b?mix(c[0],c[1],1,2):Pixel{};
}
static int diff(Pixel a,Pixel b){
    int r=a.r-b.r,g=a.g-b.g,z=a.b-b.b;
    return r*r+g*g+z*z;
}
static int light(Pixel c){return (c.r*3+c.g*5+c.b*2)/10;}
static int clamp8(int v){return v<0?0:v>255?255:v;}
// Refit only touched BC1 blocks. Preserve cutouts and use stock luminance
// relative to the selected region, so black fur can also be dyed light.
static void paintBlock(uint8_t* block,const uint8_t* zones,const uint8_t* picks,const int* mean){
    uint16_t a,b;uint32_t bits;
    memcpy(&a,block,2);memcpy(&b,block+2,2);memcpy(&bits,block+4,4);
    Pixel c[4],px[16]{};bcPalette(c,a,b);
    unsigned visible=0;bool changed=false;
    for(int j=0;j<16;j++){
        int idx=(bits>>(2*j))&3;
        if(idx==3&&a<=b)continue;
        visible|=1u<<j;
        px[j]=c[idx];
        int zone=zones[j];
        if(!zone||!picks[zone-1])continue;
        Pixel target=colour(faceRgb(picks[zone-1]));
        int l=light(px[j]),d=l-mean[zone];
        if(zone==8 && l>216)continue; // iris glint
        auto shade=[d](int v){return clamp8(v+d*(d<0?v+55:255-v+32)/230);};
        px[j]={shade(target.r),shade(target.g),shade(target.b)};
        changed=true;
    }
    if(!changed)return;
    int maxDistance=-1;
    for(int i=0;i<16;i++)if(visible>>i&1)
        for(int j=i;j<16;j++)if(visible>>j&1){
            int dist=diff(px[i],px[j]);
            if(dist>maxDistance){a=pack(px[i]);b=pack(px[j]);maxDistance=dist;}
        }
    bool alpha=visible!=0xffff;
    if((alpha && a>b)||(!alpha&&a<b))std::swap(a,b);
    if(!alpha&&a==b){if(a<65535)++a;else --b;}
    bcPalette(c,a,b);
    bits=0;
    for(int i=0;i<16;i++){
        unsigned best=3;
        if(visible>>i&1){
            best=0;
            for(unsigned j=1;j<(alpha?3u:4u);j++)
                if(diff(px[i],c[j])<diff(px[i],c[best]))best=j;
        }
        bits|=best<<(2*i);
    }
    memcpy(block,&a,2);memcpy(block+2,&b,2);memcpy(block+4,&bits,4);
}
static constexpr size_t texBytes=700416;
static bool texture(Bytes& file,const uint8_t* choices){
    if(file.size()!=512+3*texBytes||memcmp(file.data(),"DGTX",4))return false;
    auto pos=file.data()+512,mask=pos+texBytes;
    int counts[15]{},mean[15]{};
    for(size_t k=0;k<texBytes;k+=8){
        uint16_t a,b;uint32_t bits;Pixel c[4];
        memcpy(&a,pos+k,2);memcpy(&b,pos+k+2,2);memcpy(&bits,pos+k+4,4);
        bcPalette(c,a,b);
        for(int j=0;j<16;j++){
            int z=mask[2*k+j];
            if(z>14)return false;
            mean[z]+=light(c[(bits>>(2*j))&3]);counts[z]++;
        }
    }
    for(int j=1;j<15;j++){if(!counts[j])return false;mean[j]/=counts[j];}
    for(size_t k=0;k<texBytes;k+=8){
        if(k && !(k%131072))breathe();
        paintBlock(pos+k,mask+2*k,choices,mean);
    }
    file.resize(512+texBytes);return true;
}
// PSO v122 ordinary CHKS serialization, signed-byte Jenkins format documented
// by vicerpf src/pso.rs. Validate the untouched source before making any copy.
static uint32_t psoSum(const Bytes& file){
    uint32_t h=0x3fac7125;
    for(size_t i=0;i<file.size();i++){
        if(i && !(i%2097152))breathe();
        size_t left=file.size()-i;
        if(left>12||left<=4)h+=uint32_t(int8_t(file[i]));
        h*=1025;h^=h>>6;
    }
    h*=9;h^=h>>11;return _byteswap_ulong(h*32769);
}
static bool stockPso(const Bytes& b){
    if(b.size()<64||memcmp(b.data(),"PSIN",4))return false;
    auto tail=b.data()+b.size()-20;
    return !memcmp(tail,"CHKS",4)&&_byteswap_ulong(word(tail+8))==b.size()&&word(tail+12)==psoSum(b);
}
static constexpr int strandPos[5][2]={{236548,213348},{21908,20844},{20868,18448},{236824,283228},{129088,131372}};
static bool patchPso(Bytes& b,int part,const Plan& p){
    if(!stockPso(b))return false;
    for(int family=0;family<2;family++){
        if(part<5){
            size_t offset=strandPos[part][family];
            if(offset+4>b.size()||word(b.data()+offset)!=hair[0])return false;
            memcpy(b.data()+offset,&hair[p.strand[family][part]],4);
            continue;
        }
        // Offline material reference for Chase/Apex only. Preserve alpha,
        // secondary layers, the alternate Fox muzzle shader and the eye shader.
        size_t slot=family?0xf90500:0xf98b20;
        if(b.size()!=17406784)return false;
        auto s=b.data()+slot;
        if(word(s)!=(family?0xb12fbfd1u:0x893dc5f7u)||word(s+0x2c)!=0x12776349)return false;
        auto ref=wide(s+0x88);unsigned n=word(s+0x80);
        size_t start=0x3349c0+(ref>>20);
        if(n!=(family?40u:44u)||(ref&0xfffff)!=7||start+n*12>b.size())return false;
        for(unsigned i=0;i<n;i++){
            auto f=b.data()+start+i*12;
            if(f[8] || f[9]>6 || f[7]!=255)continue;
            auto param=word(f);
            if(param!=0xf574261b && param!=0x587b7f6d)continue;
            auto v=p.face[family+1][f[9]];
            if(!v)continue;
            auto col=colour(faceRgb(v));int scale=param==0x587b7f6d?72:100;
            f[4]=uint8_t(col.r*scale/100);f[5]=uint8_t(col.g*scale/100);f[6]=uint8_t(col.b*scale/100);
        }
    }
    auto sum=psoSum(b);memcpy(b.data()+b.size()-8,&sum,4);return true;
}
}
