#pragma once
#include "gpu.h"
#include "native.h"
namespace {
using namespace preview_gpu;
HMODULE self;
atomic<Stream*> channel{nullptr};
void logLine(const fs::path& dir,const char* msg){
    ofstream log(dir.parent_path()/L"ScooterPreview.log",ios::app);
    log<<"[1.6] "<<msg<<"\n";
}
void watch(fs::path dir){
    auto db=loadModels(dir);
    if(db.empty()){logLine(dir,"No catalog found.");return;}
    auto stream=new Stream;
    auto host=GetModuleHandleW(L"ViCore.dll");
    for(int i=0;!host&&i<100;i++){Sleep(100);host=GetModuleHandleW(L"ViCore.dll");}
    if(!host||!GetProcAddress(host,"ViFrameHostV1")){
        logLine(dir,"Install ViCore.dll from the ScooterPreview ZIP.");return;
    }
    logLine(dir,"Connected to ViCore.");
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
