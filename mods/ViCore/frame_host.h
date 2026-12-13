#pragma once
#include "corner_readback.h"
namespace director_host {
extern bool exclusive;
using Screen=bool(*)(void*,const unsigned char*,float);
using Capture=void(*)(ID3D12Device*,ID3D12GraphicsCommandList*,ID3D12Resource*,ID3D12Fence*,UINT64,void*,Screen);
struct View {vise::core::Dx12ImGuiOverlay* overlay;float w,h;};
static bool preview(void* state,const unsigned char* rgba,float aspect){
    auto& v=*static_cast<View*>(state);
    static unsigned canvas=0;
    if(!canvas)canvas=v.overlay->create_canvas(960,540);
    if(!canvas||!(aspect>0))return false;
    if(rgba&&!v.overlay->update_canvas(canvas,rgba,960*540*4))return false;
    float w=std::min(v.w*.92f,v.h*.72f*aspect);
    return v.overlay->draw_canvas(canvas,(v.w-w)/2,v.h*.405f-w/aspect/2,w,w/aspect,1,1,1,1);
}
static void video(vise::core::Dx12ImGuiOverlay* overlay,ID3D12Device* dev,ID3D12GraphicsCommandList* list,
    ID3D12Resource* rt,ID3D12Fence* fence,UINT64 token,float w,float h) noexcept{
    static Capture callback=nullptr;
    static ULONGLONG search=0;
    if(!callback&&GetTickCount64()>=search){
        search=GetTickCount64()+1200;
        if(auto mod=GetModuleHandleW(L"Director.dll"))
            callback=reinterpret_cast<Capture>(GetProcAddress(mod,"DirectorVideoV1"));
    }
    View state{overlay,w,h};
    if(callback)try{callback(dev,list,rt,fence,token,&state,preview);}catch(...){}
}
}
// V1 frame callback. Do not share C++ objects or the ImGui context between DLLs.
namespace scooter_host {
using Canvas = bool (*)(void*,const unsigned char*,unsigned);
using Render = void (*)(ID3D12Device*,ID3D12GraphicsCommandList*,ID3D12Resource*,ID3D12Fence*,UINT64,void*,Canvas);
struct View {vise::core::Dx12ImGuiOverlay* overlay; float w,h;};
static bool canvas(void* user,const unsigned char* rgba,unsigned bytes){
    auto& view=*static_cast<View*>(user);
    static unsigned canvasId=0;
    if(!canvasId)canvasId=view.overlay->create_canvas(504,327);
    if(!canvasId)return false;
    if(rgba && (bytes!=504*327*4||!view.overlay->update_canvas(canvasId,rgba,bytes)))return false;
    float unit=std::min(view.w/1920.f,view.h/1080.f);
    return view.overlay->draw_canvas(canvasId,view.w-335*unit,79*unit,305*unit,198*unit,1,1,1,1);
}
static void frame(vise::core::Dx12ImGuiOverlay* overlay,ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,ID3D12Fence* fence,UINT64 signal,float w,float h) noexcept{
    static Render render=nullptr;
    static ULONGLONG retry=0;
    if(!render&&GetTickCount64()>=retry){
        retry=GetTickCount64()+2000;
        if(auto module=GetModuleHandleW(L"ScooterPreview.dll"))
            render=reinterpret_cast<Render>(GetProcAddress(module,"ScooterFrameV1"));
    }
    if(!render||w<=0||h<=0)return;
    View view{overlay,w,h};
    try{render(dev,list,rt,fence,signal,&view,canvas);}catch(...){}
}
}
