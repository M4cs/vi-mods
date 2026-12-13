#pragma once
#include "capture.h"
#include <shlobj.h>
#include <array>

namespace director::photo {
using Shutter=HRESULT (WINAPI*)(const void*,const void*,void*);
struct Provider {void** table; const char* area; size_t length;};
inline Shutter original{};
inline std::atomic<U> deadline{};
inline HRESULT WINAPI shutter(const void* self,const void* user,void* result){
    // Preserve Vodka's contract. No fabricated platform result or media ID.
    deadline=clockMs()+1800;
    return original(self,user,result);
}

// display.rs CAPTURE_PROVIDER + CAPTURE_IID_2026 and the static xgameruntime
// Object. Only replace the unsupported capture callback in this process.
// New providers, unknown layouts and other mods retain their own handlers.
inline Provider* provider(HMODULE module,bool offline=false){
    auto base=reinterpret_cast<uintptr_t>(module);
    if(!base)return nullptr;
    auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE||dos->e_lfanew<=0||dos->e_lfanew>4096)return nullptr;
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64)return nullptr;
    auto section=IMAGE_FIRST_SECTION(nt);
    uintptr_t r=0,end=0,code=0,limit=0;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;i++){
        auto& s=section[i];
        auto start=base+s.VirtualAddress;
        if(!memcmp(s.Name,".rdata\0",7)){r=start;end=r+s.Misc.VirtualSize;}
        if(!memcmp(s.Name,".text\0",6)){code=start;limit=code+s.Misc.VirtualSize;}
    }
    if(!r||!code||end<=r+40||limit<=code+512)return nullptr;
    auto ptr=[&](uintptr_t at){
        uintptr_t v=0;memcpy(&v,reinterpret_cast<void*>(at),sizeof(v));
        if(offline&&v>=nt->OptionalHeader.ImageBase&&v-nt->OptionalHeader.ImageBase<nt->OptionalHeader.SizeOfImage)
            v=base+(v-nt->OptionalHeader.ImageBase);
        return v;
    };
    constexpr unsigned char ids[]={
        0xe2,0xae,0xf1,0xa4,0xf1,0x4b,0x85,0x44,0xb0,0x08,0xa7,0xc2,0x6d,0x52,0xac,0x27,
        0xd7,0x72,0xe6,0x22,0xe3,0xb4,0x6c,0x40,0xbd,0x50,0x8f,0x0d,0x25,0x23,0x6f,0x9e};
    for(auto at=r;at<=end-40;at+=8){
        if(memcmp(reinterpret_cast<void*>(at),ids,32))continue;
        auto obj=ptr(at+32);
        if(obj<r||obj>end-sizeof(Provider)||obj%8)continue;
        auto name=ptr(obj+8),table=ptr(obj);
        if(name<r||name>end-7||memcmp(reinterpret_cast<void*>(name),"capture",7)||
           ptr(obj+16)!=7||table<r||table>end-48||table%8)continue;
        auto fn=ptr(table+40);
        if(fn<code||fn>limit-512||ptr(table+8)!=ptr(table+16))continue;
        // Exact unsupported implementation from the checked Windows build.
        constexpr unsigned char prologue[]={0x55,0x56,0x57,0x48,0x81,0xec,0x90,0,0,0,0x48,0x8d,0xac,0x24,0x80};
        constexpr unsigned char unsupported[]={0x32,0,7,0x80};
        if(!memcmp(reinterpret_cast<void*>(fn),prologue,sizeof(prologue))&&
           !memcmp(reinterpret_cast<void*>(fn+301),unsupported,4))return reinterpret_cast<Provider*>(obj);
    }
    return nullptr;
}
inline bool connect(){
    auto module=GetModuleHandleW(L"vodka.exe");
    if(!module||module!=GetModuleHandleW(nullptr))return false;
    auto object=provider(module);
    if(!object)return false;
    auto prior=object->table;
    static void* local[6];
    std::copy_n(prior,6,local);
    original=reinterpret_cast<Shutter>(local[5]);local[5]=reinterpret_cast<void*>(&shutter);
    HMODULE keep{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&__ImageBase),&keep))return false;
    DWORD old{},unused{};
    if(!VirtualProtect(object,sizeof(void*),PAGE_READWRITE,&old))return false;
    auto previous=InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(&object->table),local,prior);
    VirtualProtect(object,sizeof(void*),old,&unused);
    return previous==prior;
}
inline fs::path gallery(){
    PWSTR name=nullptr;
    checked(SHGetKnownFolderPath(FOLDERID_Pictures,KF_FLAG_DEFAULT,nullptr,&name));
    fs::path out(name);CoTaskMemFree(name);
    return out/L"Screenshots"/L"GTA VI";
}
inline void png(const fs::path& target,UINT w,UINT h,Bytes& bgr){
    if(!w||!h||bgr.size()!=size_t(w)*h*3)throw E_INVALIDARG;
    JPEG codec;
    ComPtr<IWICStream> file;
    checked(codec.factory->CreateStream(&file));
    checked(file->InitializeFromFilename(target.c_str(),GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> enc;
    checked(codec.factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc));
    checked(enc->Initialize(file.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;checked(enc->CreateNewFrame(&frame,nullptr));
    checked(frame->Initialize(nullptr));checked(frame->SetSize(w,h));
    auto fmt=GUID_WICPixelFormat24bppBGR;
    checked(frame->SetPixelFormat(&fmt));
    if(fmt!=GUID_WICPixelFormat24bppBGR)throw E_FAIL;
    checked(frame->WritePixels(h,w*3,UINT(bgr.size()),bgr.data()));
    checked(frame->Commit());checked(enc->Commit());checked(file->Commit(STGC_DEFAULT));
}
struct Still {
    Slot shot;
    bool held=false;
    std::atomic<bool> working{};
    void process(Capture& c){
        try{
            Apartment com;
            auto dir=gallery();fs::create_directories(dir);
            SYSTEMTIME t;GetLocalTime(&t);
            char name[128];
            std::snprintf(name,sizeof name,"VI-%04d%02d%02d-%02d%02d%02d-%03d-%ux%u.png",
                t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,shot.w,shot.h);
            auto path=dir/name;
            auto tmp=path;tmp+=L".part";
            if(fs::exists(path)||fs::exists(tmp))throw E_FAIL;
            auto rgb=shot.readPixels(shot.w,shot.h);
            png(tmp,shot.w,shot.h,rgb);
            if(!MoveFileW(tmp.c_str(),path.c_str()))throw E_FAIL;
            c.tell("Photo saved     "+std::to_string(shot.w)+" x "+std::to_string(shot.h),4200);
            log(std::string("Saved Pictures/Screenshots/GTA VI/")+name);
        }catch(...){log("PNG export failed");c.tell("Could not write screenshot");}
        shot.queued=false;working=false;
    }
    void tick(Capture& c,ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,ID3D12Fence* fence,U value){
        static bool initialized=false;
        if(!initialized){
            initialized=true;
            log(connect()?"Photo Studio shutter connected":"Photo Studio provider unavailable. Use Alt+F12.");
        }
        DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        bool down=(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState(VK_F12)&0x8000);
        U now=clockMs();
        if(down&&!held&&pid==GetCurrentProcessId())deadline=now+1800;
        held=down;
        if(working)return;
        if(shot.queued){
            U done=shot.fence->GetCompletedValue();
            if(done==UINT64_MAX){shot.queued=false;return;}
            if(done>=shot.signal){
                working=true;
                try{std::thread([this,&c]{process(c);}).detach();}
                catch(...){working=false;shot.queued=false;c.tell("Photo worker unavailable");}
            }
            return;
        }
        auto due=deadline.load();
        if(!due||!deadline.compare_exchange_strong(due,0)||due<now||!dev||!list||!rt||!fence||!value)return;
        if(!shot.record(dev,list,rt,fence,value,now,{}))c.tell("Photo format unavailable");
    }
};
}
