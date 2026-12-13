#pragma once
#include "camera.h"
#include "media.h"
#include "navigation.h"
#include <cstdio>
#include <string>
namespace director {
struct Status {
    bool widescreen=false,live=false,review=false,clean=false,running=false,record=true,exporting=false,path=false;
    int mode=0;
    float time=0,length=30,in=0,out=30,seconds=0,lens=50,roll=0;
    std::vector<float> marks;
    std::string note;
};
inline void draw(const nav::Canvas& c,const Status& s,float sampleScale=0){
    using C=nav::C;
    constexpr C paper=0xfffdf8f9,muted=0xffcbbec3,mint=0xffd6f880,coral=0xff997cff,black=0xf0201720;
    float f=sampleScale>0?sampleScale:std::min(c.w/1600,c.h/900),cx=c.w*.5f,y=c.h-147*f;
    auto p=[&](float a,float b){return nav::P{cx+f*a,y+f*b};};
    auto rect=[&](float x,float y,float w,float h,C col,float r=0){
        c.box(p(x,y),p(x+w,y+h),col,r*f);
    };
    auto label=[&](float x,float y,const char* msg,float sz,C col,float align=0,bool bold=false){
        c.label(p(x,y),msg,sz*f,col,align,bold);
    };
    if(s.live&&s.widescreen){
        auto g=gate(UINT(c.h),true);
        c.box({0,0},{c.w,float(g.top)},0xff000000,0);
        c.box({0,float(g.top+g.height)},{c.w,c.h},0xff000000,0);
        if(s.clean)return;
    }
    if(!s.note.empty()||s.exporting){
        float top=(s.live||s.review)&&!s.clean?-54.f:56.f;
        rect(-224,top,448,38,black,18);
        label(0,top+19,s.exporting?"Exporting video...":s.note.c_str(),18,mint,.5,true);
    }
    if(!(s.live||s.review)||s.clean)return;
    rect(-506,1,1012,126,0x550a040b,19);
    rect(-506,0,1012,125,black,19);
    rect(-481,20,5,17,mint,2);
    rect(-472,16,5,21,mint,2);
    rect(-463,12,5,25,mint,2);
    label(-446,25,s.review?"Review":"Director",24,paper,0,true);
    label(-310,26,s.review?"Trim clip":s.path?"Camera sequence":modes[s.mode],18,mint,0,true);
    char tmp[120];
    if(!s.review){
        std::snprintf(tmp,sizeof tmp,"%02.0f deg FOV     %+.0f deg roll",s.lens,s.roll*180/pi);
        label(-74,26,tmp,17,muted,.5f);
    }
    std::snprintf(tmp,sizeof tmp,"%05.2f  /  %05.2f",s.time,s.length);
    label(200,26,tmp,18,paper,1,true);
    if(s.review)std::snprintf(tmp,sizeof tmp,"%.2f s selection",s.out-s.in);
    else if(s.record)std::snprintf(tmp,sizeof tmp,"%.1f s buffered",s.seconds);
    else std::snprintf(tmp,sizeof tmp,"Buffer off");
    label(478,26,tmp,17,s.record?muted:coral,1);
    auto x=[&](float t){return -478+956*std::clamp(t/std::max(.001f,s.length),0.f,1.f);};
    for(int i=0;i<=120;i++){
        float h=i%20==0?11.f:i%4==0?7.f:3.f;
        rect(-478+i*956.f/120,61-h,1,h,0x82d0bccb);
    }
    rect(-478,64,956,3,0x78ebdce5);
    rect(x(s.in),64,std::max(0.f,x(s.review?s.out:s.time)-x(s.in)),3,mint);
    if(s.review)for(float t:{s.in,s.out})rect(x(t)-2,55,4,21,mint,2);
    for(float time:s.marks){
        auto a=p(x(time)-6,65),b=p(x(time),59),d=p(x(time)+6,65),e=p(x(time),71);
        c.triangle(a,b,d,mint,mint,mint);c.triangle(d,e,a,mint,mint,mint);
    }
    rect(x(s.time)-1,46,2,32,coral,1);
    rect(x(s.time)-4,45,8,6,coral,2);
    label(-478,99,s.running?"PAUSE":"PLAY",15,mint,0,true);
    label(-403,99,s.review?"Space     Arrows  Seek     I / O  Trim     R  Reset     F12  Export     F11  Exit":
        "Space     Tab  Rig     [ ]  Seek     K  Key     Del  Remove     H  Hide    Shift H  Crop    F12  Save",17,paper);
}
}
