#pragma once
#include "setup.h"
#include "navigation.h"
#include <cmath>
#include <cstdio>
namespace fit {
inline void paint(const nav::Canvas& c,const View& v,int row,int axle,float scale,float x,float y){
    using C=nav::C;
    constexpr C ink=0xfffaf7fa, mint=0xffdffb80, quiet=0xffc3b9bf, coral=0xffa78cff;
    auto p=[&](float a,float b){return nav::P{x+a*scale,y+b*scale};};
    auto box=[&](float a,float b,float w,float h,C color,float r=0){
        c.box(p(a,b),p(a+w,b+h),color,r*scale);
    };
    auto text=[&](float a,float b,const char* str,float size,C col,float align=0,bool bold=false){
        c.label(p(a,b),str,size*scale,col,align,bold);
    };
    auto line=[&](float a,float b,float d,float e,float w,C col){
        c.line(p(a,b),p(d,e),w*scale,col);
    };
    box(0,3,400,570,0x46040209,20);
    box(0,0,400,570,0xf4221920,20);
    box(0,0,400,113,0x1028c9cd,20);
    text(22,31,"Fitment",32,ink,0,true);
    text(378,30,v.plate.empty()?"GARAGE":v.plate.c_str(),18,mint,1,true);
    // Axle diagrams share the same millimetre and mirrored camber controls as the car.
    for(int i=0;i<2;i++){
        float cx=110.f+i*180;
        C color=(axle==Both||axle==i+1)?mint:quiet;
        auto& s=v.profile;
        float h=std::clamp((s.height_for_wheel(i*2)-v.drop)*.09f,-12.f,12.f);
        float gap=54+s.track_for_wheel(i*2)*.05f;
        float rad=13*s.diameter_for_wheel(i*2)/100.f;
        float width=11*s.width_for_wheel(i*2)/100.f;
        float slope=std::sin(s.camber_for_wheel(i*2)*.001745329f)*rad;
        line(cx-78,100,cx+78,100,1,0x42ffffff);
        line(cx-gap,99-rad,cx+gap,99-rad,1.6f,0x95d4c8d5);
        for(float side:{-1.f,1.f}){
            auto at=cx+side*gap;
            line(at+side*slope,99-2*rad+width*.26f,at-side*slope,99-width*.36f,width,color);
            line(cx,71-h,cx+side*29,71-h,2,ink);
            line(cx+side*29,71-h,cx+side*42,61-h,2,ink);
            line(cx+side*42,61-h,cx+side*66,61-h,2,ink);
            line(cx+side*66,61-h,cx+side*71,67-h,2,ink);
        }
    }
    constexpr const char* labels[]={"Edit axle","Ride height","Camber","Wheel offset","Wheel width","Diameter","Parked drop","Save for this car","Revert to saved","Return to stock"};
    constexpr const char* pairs[]={"Both axles","Front only","Rear only"};
    for(int r=0;r<Count;r++){
        float cy=137.f+r*39+(r>0?24:0)+(r>=Save?9:0);
        bool highlight=r==row&&v.ready;
        C fg=highlight?0xff291722:ink;
        if(highlight)box(10,cy-18,380,36,mint,9);
        text(22,cy,labels[r],19,fg,0,highlight||r==Save);
        if(r==Axle){
            text(375,cy,pairs[axle],18,highlight?fg:mint,1,true);
            text(257,165,"FRONT",13,quiet,1,true);
            text(374,165,"REAR",13,quiet,1,true);
        }else if(r<=Diameter){
            auto& s=settings[r-Height];
            for(int i=0;i<2;i++){
                int value=v.profile.*(i?s.rear:s.front);
                char buf[32];
                if(r==Camber)std::snprintf(buf,sizeof buf,"%+.1f deg",value*.1);
                else if(r==Height||r==Offset)std::snprintf(buf,sizeof buf,"%+d mm",r==Offset?value/2:value);
                else std::snprintf(buf,sizeof buf,"%d%%",value);
                bool enabled=axle==Both||axle==i+1;
                text(i?374:257,cy,buf,18,enabled?fg:highlight?0x90291722:quiet,1,highlight&&enabled);
            }
        }else if(r==Air){
            char buf[24]="Off";
            if(v.profile.park_drop_mm)std::snprintf(buf,sizeof buf,"%d mm",v.profile.park_drop_mm);
            text(374,cy,buf,18,fg,1);
            line(22,cy+24,378,cy+24,1,0x30ffffff);
        }else if(r==Save&&v.dirty)text(374,cy,"UNSAVED",14,highlight?fg:coral,1,true);
    }
    line(22,544-1,378,544-1,1,0x30ffffff);
    text(200,556,v.note,16,v.ready?mint:coral,.5f);
    box(0,579,400,37,0xd41c151c,11);
    text(200,597,row>=Save?"A / Enter   Select       B / F1   Close":row==Axle?"Left / Right   Axle       B / F1   Close":"Left / Right   Adjust      A   Reset      B   Close",16,ink,.5f);
}
}
