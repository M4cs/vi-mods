#include "dash.h"
#include <imgui.h>
#include <windows.h>
#include <cstdio>
#include <string>
#include <filesystem>
namespace coast {
static ImFont *small,*bold,*race,*serif,*lcd,*cond;
void fonts(){
    auto atlas=ImGui::GetIO().Fonts;
    wchar_t win[MAX_PATH]{};
    GetWindowsDirectoryW(win,MAX_PATH);
    ImFont* fallback=atlas->AddFontDefault();
    auto load=[&](const char* name,float size){
        auto p=std::filesystem::path(win)/"Fonts"/name;
        std::error_code ec;
        if(std::filesystem::is_regular_file(p,ec)){
            ImFontConfig cfg;cfg.OversampleH=2;cfg.OversampleV=2;
            if(auto f=atlas->AddFontFromFileTTF(p.string().c_str(),size,&cfg))return f;
        }
        return fallback;
    };
    small=load("segoeui.ttf",27);
    bold=load("seguisb.ttf",94);
    race=load("segoeuiz.ttf",106);
    serif=load("georgiab.ttf",62);
    lcd=load("consolab.ttf",84);
    cond=load("impact.ttf",96);
}
using Color=ImU32;
static constexpr Color white=0xfffafbf9, ice=0xffe4f982, red=0xff5954ff, amber=0xff46bfff,
    dim=0xffc6c8c2, ink=0xff19140d, sand=0xffbde6ff, green=0xffb3ffa2;
static constexpr float rad=.01745329252f;
static std::string number(int n){return std::to_string(n);}
struct Pen {
    float x,y,k,a;
    ImDrawList* d=ImGui::GetForegroundDrawList();
    ImVec2 p(float l,float t){return {x+l*k,y+t*k};}
    Color c(Color color,float alpha=1){
        return (color&0xffffff)|((unsigned)std::lround((color>>24)*std::clamp(a*alpha,0.f,1.f))<<24);
    }
    void rect(float l,float t,float w,float h,Color col,float r=0,float opacity=1){
        d->AddRectFilled(p(l,t),p(l+w,t+h),c(col,opacity),k*r);
    }
    void line(float l,float t,float r,float b,Color col,float thickness=1.6f,float opacity=1){
        d->AddLine(p(l,t),p(r,b),c(col,opacity),thickness*k);
    }
    void dot(float l,float t,float r,Color col,float opacity=1){
        d->AddCircleFilled(p(l,t),r*k,c(col,opacity),48);
    }
    void arc(float l,float t,float r,float from,float to,Color color,float width,float alpha=1){
        if(to-from<.1f)return;
        d->PathArcTo(p(l,t),r*k,from*rad,to*rad, std::max(4,int((to-from)/4)));
        d->PathStroke(c(color,alpha),0,width*k);
    }
    void ray(float l,float t,float angle,float start,float end,Color color,float width,float alpha=1){
        float u=cosf(angle*rad),v=sinf(angle*rad);
        line(l+u*start,t+v*start,l+u*end,t+v*end,color,width,alpha);
    }
    void text(ImFont* f,float size,float l,float t,const std::string& s,Color col=white,float align=.5f,float shadow=.6f){
        float z=size*k;
        auto sz=f->CalcTextSizeA(z,FLT_MAX,0,s.c_str());
        ImVec2 pos=p(l,t);pos.x=roundf(pos.x-sz.x*align);pos.y=roundf(pos.y-z*.5f);
        if(shadow>0){
            for(int dx:{-1,1})for(int dy:{-1,1})
                d->AddText(f,z,{pos.x+dx*k*.85f,pos.y+dy*k*.8f},c(0xff0b0606,shadow*.46f),s.c_str());
        }
        if(shadow>0)d->AddText(f,z,{pos.x+k,pos.y+1.6f*k},c(0xff060404,shadow),s.c_str());
        d->AddText(f,z,pos,c(col),s.c_str());
    }
    void backdrop(float strength){
        // A linear fade under the instruments. Taper the edges outside the
        // readout so the full contrast is reserved for the two lower labels.
        constexpr float xs[]{-31,-24,-13,-3,219,229,240,247};
        constexpr float side[]{0,.13f,.68f,1,1,.68f,.13f,0};
        constexpr float ys[]{30,105,110,115,121,127,132};
        constexpr float vert[]{0,1,1,.91f,.56f,.13f,0};
        auto tone=[&](int i,int j){return c(0xff08060a,strength*side[i]*vert[j]);};
        for(int j=0;j<6;++j)for(int i=0;i<7;++i){
            d->AddRectFilledMultiColor(p(xs[i],ys[j]),p(xs[i+1],ys[j+1]),
                tone(i,j),tone(i+1,j),tone(i+1,j+1),tone(i,j+1));
        }
    }
    void lamp(float l,float t,int which,float intensity){
        Pen b{p(l,t).x,p(l,t).y,k,a*intensity};
        b.dot(12,10,14,0xff100e0b,.74f);
        auto L=[&](float x1,float y1,float x2,float y2){ b.line(x1,y1,x2,y2,amber,2.05f); };
        auto path=[&](std::initializer_list<ImVec2> points){
            auto i=points.begin();auto prev=*i++;
            for(;i!=points.end();++i){L(prev.x,prev.y,i->x,i->y);prev=*i;}
        };
        if(which==Engine){
            path({{4,7},{7,7},{9,5},{16,5},{18,8},{20,8},{20,6},{23,6},{23,15},{20,15},{20,13},{18,13},{17,16},{9,16},{6,13},{4,13},{4,7}});
            L(1,7,1,14);L(1,10,4,10);L(9,2,16,2);L(12,2,12,5);
        } else if(which==Gas){
            b.rect(4,1,11,17,amber,2); b.rect(6,3,7,5,ink,1);
            L(2,18,17,18);path({{14,10},{17,10},{17,15},{19,17},{21,15},{21,6},{17,2}});
            L(19,5,19,8);L(19,8,21,8);
        } else if(which==Pressure){
            path({{6,1},{3,6},{2,12},{4,17},{20,17},{22,12},{21,6},{18,1}});
            for(int i=5;i<=20;i+=3)L(float(i),17,float(i),19);
            b.rect(10.6f,4,2.8f,7,amber,.9f);b.dot(12,13.7f,1.45f,amber);
        } else {
            path({{5,7},{8,2},{16,2},{19,7}});b.rect(3,6,18,5,amber,1.6f);
            for(int j:{5,15}){
                float u=float(j);b.rect(u,10,3,2,amber,.5f);
                path({{u+1,13},{u+3,15},{u-1,17},{u+1,19}});
            }
        }
    }
};
static void warnings(Pen& p,int mask,float right,float y,double time){
    for(int n:{Traction,Pressure,Gas,Engine})if(mask&n){
        p.lamp(right-24,y,n,n==Traction && std::fmod(time,.36)>.21?.38f:1);
        right-=33;
    }
}
void paint(const Sample& s,const Settings& opt,float x,float y,float k,float alpha,int lights,double seconds){
    Pen p{x,y,k,alpha};
    const auto v=number(velocity(s.speed,opt.km));
    const std::string g=s.gear==unknown?(s.forward<-.45f?"R":"D"):s.gear==-1?"R":s.gear==0?"N":number(s.gear);
    const std::string unit=opt.km?"KM/H":"MPH";
    const auto rpm=s.rpm<0?"--":number(int(std::round(s.rpm/10))*10);
    float limit=s.limit>0?s.limit:s.face==Moto?12500.f:s.face==Classic?6000.f:s.face==Utility?5000.f:7500.f;
    float f=std::clamp(s.rpm/limit,0.f,1.f);
const Color rose=0xffac7eff;
    Color theme=s.face==Classic?sand:s.face==Retro?green:s.face==Utility?amber:s.face==Sport?rose:ice;
    Color accent=f>=.91f?red:theme;
    if(opt.backdrop)p.backdrop(opt.backdrop*.01f);
    // Shared baseline, with one small instrument on the left and speed on the right.
    bool round=s.face==Moto||s.face==Classic;
    float cx=42,cy=72;
    if(round){
        bool bike=s.face==Moto;
        float a=bike?133.f:144.f,b=bike?407.f:396.f;
        p.arc(cx,cy,38,a,b,ink,6,.42f);
        p.arc(cx,cy,38,a,b,white,3,.45f);
        p.arc(cx,cy,38,a+.89f*(b-a),b,red,3,.91f);
        if(bike){
            p.arc(cx,cy,38,a,a+f*(b-a),accent,4);
            float angle=(a+f*(b-a))*rad;
            p.dot(cx+38*cosf(angle),cy+38*sinf(angle),2.7f,white);
        }else{
            for(int i=0;i<=24;i++){
                float t=a+(b-a)*i/24;
                p.ray(cx,cy,t,i%3?33.f:29.f,36,sand,i%3?1.f:1.9f,.88f);
            }
            p.ray(cx,cy,a+f*(b-a),21,41,red,2.8f);
        }
        p.text(bike?bold:serif,36,cx,cy-1,g,bike?white:sand);
    }else{
        if(s.face==Sport){
            for(int j=0;j<28;j++){
                float l=6+j*7.38f;
                auto color=j>=25?red:theme;
                bool on=(j+.5f)/28<=f;
                p.line(l,45,l+3,37,ink,5,.35f);
                p.line(l,44,l+3,36,on?color:(j>=25?red:white),3.5f,on?1:.4f);
            }
        }else if(s.face==Retro||s.face==Utility){
            int bars=s.face==Utility?15:32;
            float step=206.f/bars;
            for(int i=0;i<bars;i++){
                bool on=(i+.5f)/bars<=f;
                float ht=s.face==Utility?6.f:4.f+std::min(i,20)*.26f;
                p.rect(5+i*step,46-ht,step-2,ht,ink,1,.38f);
                p.rect(5+i*step,45-ht,step-2,ht,i>=bars*.87?red:on?theme:white,1,on?1:.38f);
            }
        }else{
            p.line(5,43,211,43,ink,6,.35f);
            p.line(5,42,211,42,white,3,.43f);
            p.line(191,42,211,42,red,3,.9f);
            if(f>0)p.line(5,42,5+206*f,42,accent,3.5f);
        }
        if(s.face==Modern||s.face==Sport){
            p.arc(26,74,19,0,360,ink,3,.36f);
            p.arc(26,73,19,0,360,theme,1.8f);
        }else if(s.face==Utility){
            p.d->AddRect(p.p(6,55),p.p(46,91),p.c(theme),k*4,0,1.8f*k);
        }else{
            for(float side:{-1.f,1.f}){
                float xx=26+side*20;
                p.line(xx,57,xx,90,theme,1.8f);
                for(float yy:{57.f,90.f})p.line(xx,yy,xx-side*6,yy,theme,1.8f);
            }
        }
        p.text(s.face==Retro?lcd:bold,s.face==Retro?(g.size()==1?38.f:29.f):30.f,26,s.face==Retro?75.f:73.f,g,white);
    }
    auto digits=s.face==Retro?lcd:s.face==Sport?race:s.face==Classic?serif:bold;
    float size=s.face==Retro?54.f:s.face==Classic?56.f:66.f;
    if(v.size()==3&&round)size=s.face==Classic?52.f:62.f;
    p.text(digits,size,212,round?60.f:s.face==Retro?74.f:69.f,v,s.face==Retro?green:white,1);
    p.text(small,16,round?42.f:5.f,105,rpm+" RPM",theme,round?.5f:0.f);
    p.text(small,16,210,105,unit,white,1);
    warnings(p,lights,210,4,seconds);
}
void menu(const Settings& opt,int row,float x,float y,float scale,bool demo,bool saved,const char* status){
    Pen p{x,y,scale,1};
    const char* corners[]={"Bottom right","Top right","Bottom left","Top left"};
    const char* labels[]={"Dashboard","Instrument style","Speed units","Corner","Horizontal offset","Vertical offset","Size","Opacity","Background fade","Hide for phone & alerts","Fuel warning","Lamp test"};
    auto yes=[](bool on){return on?"On":"Off";};
    auto offset=[](int v,const char* low,const char* high){return !v?std::string("Default"):number(abs(v))+" "+(v<0?low:high);};
    std::string values[]={yes(opt.enabled),names[opt.style],opt.km?"km/h":"mph",corners[opt.corner],
        offset(opt.offsetX,"left","right"),offset(opt.offsetY,"up","down"),number(opt.size)+"%",number(opt.opacity)+"%",
        opt.backdrop?number(opt.backdrop)+"%":"Off",yes(opt.hide),number(opt.reserve)+"%",yes(demo)};
    auto grad=[&](float left,float top,float right,float bottom,Color col,float a,float b){
        p.d->AddRectFilledMultiColor(p.p(left,top),p.p(right,bottom),p.c(col,a),p.c(col,b),p.c(col,b),p.c(col,a));
    };
    grad(-25,-40,398,601,0xff282322,.94f,.75f);
    grad(398,-40,478,601,0xff282322,.75f,0);
    p.text(bold,34,14,27,"Coastline",white,0,0);
    p.text(small,17,383,30,status,0xffb383ff,1,0);
    p.line(16,59,384,59,white,1,.23f);
    for(int i=0;i<12;i++){
        float t=i*37.f+88;
        bool sel=i==row;
        if(sel)grad(0,t-16,400,t+16,white,1,.74f);
        p.text(small,20,15,t,labels[i],sel?ink:white,0,0);
        p.text(small,19,383,t,sel?"<  "+values[i]+"  >":values[i],sel?ink:0xffeae4e4,1,0);
    }
    p.line(16,527,384,527,white,1,.24f);
    p.text(small,16,14,548,"D-pad / stick",white,0);
    p.text(small,16,384,548,(row==4||row==5)?"A   Reset       B   Back":"A   Select       B   Back",white,1);
    p.text(small,15,14,574,saved?"PgUp / PgDn     Home / End":"Settings not saved",saved?dim:red,0);
    p.text(small,15,384,574,"F"+number(opt.key)+"   Close",white,1);
}
}
