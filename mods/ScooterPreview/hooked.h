#pragma once
#include "gpu.h"
#include "native.h"
#include <vise/dx12_imgui_overlay.hpp>
namespace coast { void fonts(){} }
namespace {
using namespace preview_gpu;
HMODULE self;
atomic<Stream*> channel{nullptr};
void logLine(const fs::path& dir,const char* msg){
    ofstream log(dir.parent_path()/L"ScooterPreview.log",ios::app);
    log<<"[1.4] "<<msg<<"\n";
}
void watch(fs::path dir){
    auto db=loadModels(dir);
    if(db.empty()){logLine(dir,"No catalog found.");return;}
    auto stream=new Stream;
    // Vodka loads the DLLs at startup and keeps them for the process lifetime.
    // Reuse the existing frame pass when available, never patch the same vtable twice.
    Sleep(1500);
    if(auto host=GetModuleHandleW(L"Coastline.dll")){
        if(!GetProcAddress(host,"CoastlineFrameHostV1")){
            logLine(dir,"Update Coastline to 1.2.1 or newer, or disable it for standalone mode.");return;
        }
        logLine(dir,"Using shared Coastline DirectX 12 hook.");
    }else{
        if(GetModuleHandleW(L"vise_core.dll")||GetModuleHandleW(L"ViceHook.dll")){
            logLine(dir,"Other overlay host present. Skipping standalone hook.");return;
        }
        auto overlay=new vise::core::Dx12ImGuiOverlay;
        vise::core::Dx12ImGuiOverlay::Config cfg{};
        cfg.enable_f2_toggle=false;cfg.use_default_window=false;
        overlay->set_hud_fn([](){});
        if(FAILED(overlay->install_auto_hook(cfg))){logLine(dir,"Standalone DX12 hook unavailable.");return;}
        overlay->set_toggle_keys(0,0);overlay->set_status_toggle_key(0);
        overlay->set_visible(false);overlay->set_status_visible(false);
        logLine(dir,"Using standalone DirectX 12 hook.");
    }
    channel.store(stream);
    runSelection(*stream,db,dir,logLine);
}
DWORD WINAPI start(void*){
    try{
        wchar_t process[MAX_PATH]{},path[32768]{};
        if(!GetModuleFileNameW(nullptr,process,MAX_PATH)||_wcsicmp(fs::path(process).filename().c_str(),L"vodka.exe"))return 0;
        if(!GetModuleFileNameW(self,path,32768))return 0;
        auto dir=fs::path(path).parent_path()/L"ScooterPreview";
        logLine(dir,"Starting.");
        gp::GdiplusStartupInput in;ULONG_PTR token{};
        if(gp::GdiplusStartup(&token,&in,nullptr)!=gp::Ok){logLine(dir,"GDI+ failed.");return 0;}
        try{watch(dir);}catch(...){logLine(dir,"Native selection worker stopped.");}
        gp::GdiplusShutdown(token);
    }catch(...){}
    return 0;
}
}
extern "C" __declspec(dllexport) void ScooterFrameV1(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,
    ID3D12Fence* fence,UINT64 signal,void* context,preview_gpu::Canvas canvas) noexcept{
    auto stream=channel.load();
    if(!stream)return;
    try{stream->source.record(dev,list,rt,fence,signal);stream->show(context,canvas);}catch(...){}
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        self=h;
        if(auto t=CreateThread(nullptr,0,start,nullptr,0,nullptr))CloseHandle(t);
    }
    return TRUE;
}
