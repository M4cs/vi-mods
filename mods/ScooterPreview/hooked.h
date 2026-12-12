#pragma once
#include "gpu.h"
#include <vise/dx12_imgui_overlay.hpp>
namespace coast { void fonts(){} }
namespace {
using namespace preview_gpu;
HMODULE self;
atomic<Stream*> channel{nullptr};
void logLine(const fs::path& dir,const char* msg){
    ofstream log(dir.parent_path()/L"ScooterPreview.log",ios::app);
    log<<"[1.2] "<<msg<<"\n";
}
void watch(fs::path dir){
    auto db=loadModels(dir);
    if(db.empty()){logLine(dir,"No catalog found.");return;}
    auto engine=newEngine();
    if(!engine){logLine(dir,"Windows English OCR unavailable.");return;}
    auto stream=new Stream;
    if(!stream->wake){logLine(dir,"Worker event unavailable.");return;}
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
    Recognizer reader;
    unsigned seen=0;
    auto ready=GetTickCount64();
    for(;;){
        WaitForSingleObject(stream->wake,1000);
        Tile t;
        {lock_guard lock(stream->guard);t=std::move(stream->input);}
        if(!t.pixels.empty()){
            try{reader.process(*stream,t,engine,db,dir);}
            catch(winrt::hresult_error const&){stream->events.fetch_or(OcrFailed);stream->publish(nullptr);}
            catch(...){stream->events.fetch_or(Failed);stream->publish(nullptr);}
        }
        auto flags=stream->events.load();
        if(!(flags&Hook)&&ready&&GetTickCount64()-ready>35000){
            logLine(dir,"Still waiting for the first DX12 frame.");ready=0;
        }
        auto report=[&](unsigned bit,const char* msg){if((flags&bit)&&!(seen&bit))logLine(dir,msg);};
        report(Hook,"Frame callback active.");
        report(Submitted,"Center crop queued.");
        report(Received,"GPU readback completed.");
        report(RowSeen,"First highlighted row detected.");
        report(ModelSeen,"First catalog match.");
        report(Displayed,"First card submitted to the game frame.");
        report(BadFormat,"Unsupported swap-chain format.");
        report(AllocFailed,"GPU readback allocation failed.");
        report(MapFailed,"GPU readback mapping failed.");
        report(CardFailed,"Thumbnail unavailable.");
        report(DrawFailed,"Overlay canvas unavailable.");
        report(Failed,"Unexpected frame processing failure.");
        report(OcrFailed,"Windows OCR failed on a row.");
        report(NoName,"At least one candidate row had no matching name.");
        seen=flags;
    }
}
DWORD WINAPI start(void*){
    try{
        wchar_t process[MAX_PATH]{},path[32768]{};
        if(!GetModuleFileNameW(nullptr,process,MAX_PATH)||_wcsicmp(fs::path(process).filename().c_str(),L"vodka.exe"))return 0;
        if(!GetModuleFileNameW(self,path,32768))return 0;
        auto dir=fs::path(path).parent_path()/L"ScooterPreview";
        logLine(dir,"Starting.");
        winrt::init_apartment();
        gp::GdiplusStartupInput in;ULONG_PTR token{};
        if(gp::GdiplusStartup(&token,&in,nullptr)!=gp::Ok){logLine(dir,"GDI+ failed.");return 0;}
        try{watch(dir);}catch(...){logLine(dir,"Worker error. Check OCR and catalog.");}
        gp::GdiplusShutdown(token);
        winrt::uninit_apartment();
    }catch(...){}
    return 0;
}
}
extern "C" __declspec(dllexport) void ScooterFrameV1(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,
    ID3D12Fence* fence,UINT64 signal,void* context,preview_gpu::Canvas canvas) noexcept{
    auto stream=channel.load();
    if(!stream)return;
    try{
        stream->gpu.record(dev,list,rt,fence,signal,GetTickCount64(),stream->period.load(),stream->events,
            [stream](preview_gpu::Tile&& data){stream->accept(std::move(data));});
        stream->show(context,canvas);
    }catch(...){stream->events.fetch_or(preview_gpu::Failed);}
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        self=h;
        if(auto t=CreateThread(nullptr,0,start,nullptr,0,nullptr))CloseHandle(t);
    }
    return TRUE;
}
