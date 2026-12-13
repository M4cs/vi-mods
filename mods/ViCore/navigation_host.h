#pragma once
#include "navigation.h"
#include "controller.h"
#include <imgui.h>
namespace coast {
using NavTick=void (*)(const vise_host_api_v1*);
static NavTick navigationTick=nullptr;
static std::atomic<nav::Frame> navigationFrame{nullptr};
static const vise_host_api_v1* navApi=nullptr;
static void connectNavigation(const vise_host_api_v1* host){
    if(auto mod=GetModuleHandleW(L"Meridian.dll")){
        auto tick=reinterpret_cast<NavTick>(GetProcAddress(mod,"MeridianTickV1"));
        auto draw=reinterpret_cast<nav::Frame>(GetProcAddress(mod,"MeridianFrameV1"));
        if(tick&&draw){
            navApi=host;navigationTick=tick;navigationFrame.store(draw);
            vise::Host(host).log(VISE_LOG_INFO,"Meridian GPS and HUD callbacks ready");
        }
    }
}
static nav::Canvas navCanvas(bool busy,unsigned pad){
    auto& io=ImGui::GetIO();
    return {io.DisplaySize.x,io.DisplaySize.y,io.DeltaTime,busy,pad,
        [](nav::P a,nav::P b,nav::P c,nav::C ca,nav::C cb,nav::C cc){
            auto d=ImGui::GetForegroundDrawList();auto uv=ImGui::GetFontTexUvWhitePixel();
            d->PrimReserve(3,3);
            d->PrimVtx({a.x,a.y},uv,ca);d->PrimVtx({b.x,b.y},uv,cb);d->PrimVtx({c.x,c.y},uv,cc);
        },
        [](nav::P a,nav::P b,float width,nav::C col){
            ImGui::GetForegroundDrawList()->AddLine({a.x,a.y},{b.x,b.y},col,width);
        },
        [](nav::P a,nav::P b,nav::C col,float r){
            ImGui::GetForegroundDrawList()->AddRectFilled({a.x,a.y},{b.x,b.y},col,r);
        },
        [](nav::P a,const char* text,float size,nav::C col,float align,bool heavy){
            auto& fonts=ImGui::GetIO().Fonts->Fonts;
            auto font=fonts.Size>2?fonts[heavy?2:1]:ImGui::GetFont();
            float width=font->CalcTextSizeA(size,FLT_MAX,0,text).x;
            ImGui::GetForegroundDrawList()->AddText(font,size,{roundf(a.x-align*width),roundf(a.y-size*.5f)},col,text);
        }};
}
static bool renderNavigation(bool busy){
    auto frame=navigationFrame.load();
    if(!frame)return false;
    static bool menu=false;
    auto now=GetTickCount64();
    auto bridge=navCanvas(busy,menu&&!busy?readController(now):0);
    menu=frame(&bridge);
    if(menu)padUntil.store(now+145);
    return menu;
}
}
