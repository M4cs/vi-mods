#pragma once
#include "catalog.h"
namespace finish {
inline float clamp01(float v){return std::clamp(v,0.f,1.f);}
inline float fade(float x){x=clamp01(x);return x*x*(3-2*x);}
inline uint32_t paint(const Model& car,const fs::path& dir,uint32_t vehicle=scooter::invalid,uint32_t actual=scooter::invalid){
    auto file=fs::absolute(dir/L"Paint.ini");
    wchar_t hex[32]{};
    auto key=storedName(car,vehicle);
    for(int i=0;i<2;i++){
        if(!i&&key.empty())continue;
        if(!GetPrivateProfileStringW(i?L"Paint":L"Stored",i?car.id.c_str():key.c_str(),L"",hex,32,file.c_str()))continue;
        const wchar_t* value=hex+(hex[0]==L'#');
        if(wcslen(value)==6&&wcsspn(value,L"abcdefABCDEF0123456789")==6)
            return uint32_t(wcstoul(value,nullptr,16));
    }
    if(actual<=0xffffff)return actual;
    // Fixed model choices keep the same car recognizable while paging through the list.
    static constexpr struct {const wchar_t* id;uint32_t rgb;} selected[]={
        {L"comet7",0xE43528},{L"alvinov1",0xF09B20},{L"growler",0x236BD7},
        {L"stanier55",0x48ABA0},{L"dominatorbuggy",0xDB7928},{L"penumbraff",0x8151BD},
        {L"elegy",0x3552A9},{L"cometretro",0xD1BE98},{L"carbonrs",0x873633},
        {L"phoenix",0x82262B},{L"coquette4",0xF1AE17},{L"bison",0x385967},
        {L"futo",0xE4DECF},{L"sanchez",0x45A72E},{L"emerus",0xEF6822}};
    for(auto& x:selected)if(x.id==car.id)return x.rgb;
    static constexpr uint32_t catalog[]={0x8A1926,0x1F559E,0x135653,0xB7B9BB,0x333A44,
        0xBB451E,0xDDCDA8,0x607985,0x264B38,0xD9DBD5,0x3C4D71,0x497C95,
        0xA87644,0x326857,0x45435A,0x6B829B,0xAA2720,0x23466F,0x9EAFB4,0xE3E0D5};
    uint32_t v=2166136261u;for(auto c:car.id)v=(v^uint32_t(c))*16777619u;
    return catalog[v%std::size(catalog)];
}
// Recover the body lighting terms from the neutral studio shader. Diffuse paint is
// (93,140,157) and the studio reflection is (219,241,255). Reject surfaces off
// that plane, including neutral rubber, glass and unpainted metal.
inline void shade(uint8_t* p,uint32_t rgb){
    float r=p[2],g=p[1],b=p[0];
    if(p[3]<18||b<=r+4||g<=r+3||g<=16)return;
    float d=(219*b-255*r)/10668.f;
    float s=(157*r-93*b)/10668.f;
    float residual=fabsf(140*d+241*s-g);
    if(b>=253&&g<254){
        d=(219*g-241*r)/8247.f;
        s=(140*r-93*g)/8247.f;
        residual=std::max(0.f,252-157*d-255*s);
    }else if(g>=254&&b>=254){
        d=clamp01((255-r)/59.f);
        s=(r-93*d)/219.f;
        residual=0;
    }
    float coverage=fade((2.65f-residual)*.72f)*fade((d-.045f)/.12f)*fade((s+.018f)*43.f);
    if(coverage<=0)return;
    // Tinted basecoat, soft studio strip reflection and uncolored specular highlights.
    float spec=std::max(s,0.f);
    float level=clamp01(d);
    float specular=spec*(.48f+.52f*fade((spec-.32f)*2.5f));
    for(int c=0;c<3;c++){
        float base=float((rgb>>(8*c))&255);
        float light=base*level+(c==0?255.f:c==1?241.f:219.f)*specular;
        if(light>220)light=220+35*(1-std::exp(-(light-220)/35));
        p[c]=uint8_t(std::clamp(p[c]+(light-p[c])*coverage+.5f,0.f,255.f));
    }
}
struct Footprint {
    float start=0,end=0,baseline=0,front=0,rear=0,radius=0,tilt=0,farX=0,farY=0;
    bool supported=false;
    static constexpr float slope=.269f*.622f/.783f;
    bool prepare(gp::Bitmap& image,const Model& model,const fs::path& dir,uint32_t vehicle,uint32_t actual=scooter::invalid,bool preserve=false){
        int w=image.GetWidth(),h=image.GetHeight();
        if(w<10||h<10||w>4096||h>4096)return false;
        uint32_t rgb=paint(model,dir,vehicle,actual);
        gp::Rect area(0,0,w,h);
        gp::BitmapData data{};
        std::vector<float> envelope(w,-1.e6f),rubber(w,-1.e6f);
        if(image.LockBits(&area,gp::ImageLockModeRead|gp::ImageLockModeWrite,PixelFormat32bppARGB,&data)!=gp::Ok)return false;
        float norm=432.f/w;
        start=432;end=0;
        float floorY=0;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            auto p=(uint8_t*)data.Scan0+y*data.Stride+4*x;
            if(p[3]<140)continue;
            float u=(x+.5f)*norm,v=(y+.5f)*224.f/h;
            start=std::min(start,u);end=std::max(end,u);
            floorY=std::max(floorY,v);
            // Orthographic contact plane from the same camera basis used by studio.cpp.
            if(v>82&&p[2]<35&&p[0]<43&&int(p[0])-int(p[2])<9){
                envelope[x]=v+slope*u;
                if(p[2]<18&&p[0]<23&&p[0]-p[2]<6)rubber[x]=v+slope*u;
            }
            if(!preserve)shade(p,rgb);
        }
        image.UnlockBits(&data);
        if(end<=start)return false;
        // Axle heights can differ slightly on vehicles with staggered tires.
        auto contact=[&](float left,float right,const std::vector<float>& profile,float& base){
            base=-1.e6f;
            for(int x=0;x<w;x++){
                float u=(x+.5f)*norm;
                if(u>=left&&u<right)base=std::max(base,profile[x]);
            }
            if(base<0)return -1.f;
            float center=0,best=0,run=0;
            for(int x=0;x<w;x++){
                float u=(x+.5f)*norm;
                if(u>=left&&u<right&&profile[x]>=base-3.8f){
                    run+=norm;
                    if(run>best){best=run;center=u-run*.5f+norm*.5f;}
                }else run=0;
            }
            return best>=5?center:-1.f;
        };
        float mid=(start+end)*.5f,f1=0,f2=0;
        front=contact(start,mid,envelope,f1);rear=contact(mid,end,envelope,f2);
        supported=front>=0&&rear-front>65&&std::abs(f1-f2)<24;
        if(!supported){
            // Vehicles with no visible tire pair have no reliable ground reference.
            baseline=floorY;return true;
        }
        tilt=slope+(f1-f2)/(rear-front);
        baseline=f1+(tilt-slope)*front;
        radius=std::clamp((end-start-(rear-front))*.16f,14.f,35.f);
        float farEdge=0;
        float other=contact(start,front-.22f*(rear-front),rubber,farEdge);
        if(other>0&&f1-farEdge>12&&std::abs(f1-farEdge-(front-other)*.556f)<15){
            farY=(f1-farEdge+(tilt-slope)*(front-other))/(.783f*.269f+.622f*tilt);
            farX=other+.622f*farY;
        }
        return true;
    }
    void shadow(gp::Graphics& g){
        if(!supported)return;
        using namespace Gdiplus;
        auto save=g.Save();
        // In projected ground coordinates X follows the wheelbase and Y crosses
        // the track. The contact tangent starts at the near tires.
        Matrix ground(272.f/432,-tilt*141.f/224,-.622f*272.f/432,-.783f*.269f*141.f/224,
                      32,22+baseline*141.f/224);
        g.MultiplyTransform(&ground,MatrixOrderPrepend);
        float span=rear-front;
        float width=std::clamp((end-start-span)*.78f,20.f,156.f);
        float middle=.5f*(front+rear);
        // A broad diffuse underbody shadow and two tighter tire contact lobes.
        auto blob=[&](float x,float y,float rx,float ry,int opacity){
            for(int i=0;i<14;i++){
                float t=i/14.f,f=1-t*.79f;
                SolidBrush brush(Color(BYTE(1+opacity*fade(t*1.6f)),2,2,5));
                g.FillEllipse(&brush,x-rx*f,y-ry*f,2*rx*f,2*ry*f);
            }
        };
        blob(middle+width*.08f,width*.43f,span*.91f+radius,width*1.14f,16);
        blob(middle+width*.12f,width*.38f,span*.76f+radius,width*.88f,17);
        if(farY>0){
            blob(farX,farY,radius*1.41f,radius*1.25f,22);
            blob(farX,farY,radius*.7f,radius*.54f,36);
        }
        for(float center:{front,rear}){
            blob(center,0,radius*1.45f,radius*1.27f,25);
            blob(center,0,radius*.68f,radius*.48f,42);
        }
        g.Restore(save);
    }
};
}
