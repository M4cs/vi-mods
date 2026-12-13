#pragma once
#include "media.h"
#include <d3d12.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <cstdio>

extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace director {
inline U clockMs(){
    LARGE_INTEGER ticks;QueryPerformanceCounter(&ticks);
    static double freq=[](){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return double(f.QuadPart)/1000;}();
    return U(ticks.QuadPart/freq);
}
inline fs::path folder(){
    wchar_t path[32768]{};
    DWORD n=GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase),path,32768);
    if(!n||n>=32768)throw E_FAIL;
    return fs::path(path).parent_path()/L"Director";
}
inline void log(const std::string& s)noexcept{
    try{
        fs::create_directories(folder());
        std::ofstream(folder()/L"Director.log",std::ios::app)<<clockMs()<<" "<<s<<"\n";
    }catch(...){}
}
struct Slot {
    std::atomic<bool> queued{};
    ComPtr<ID3D12Resource> pixels;
    ComPtr<ID3D12Fence> fence;
    U signal=0,stamp=0;
    UINT w=0,h=0,pitch=0;
    DXGI_FORMAT format{};
    Motion motion{};
    bool record(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,
                ID3D12Fence* sync,U token,U now,Motion pose){
        auto d=rt->GetDesc();
        if(d.SampleDesc.Count!=1||d.Width<640||d.Width>5120||d.Height<360||d.Height>2880)return false;
        switch(d.Format){
            case DXGI_FORMAT_R8G8B8A8_UNORM:case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
            case DXGI_FORMAT_B8G8R8A8_UNORM:case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
            case DXGI_FORMAT_R10G10B10A2_UNORM:break;
            default:return false;
        }
        if(!pixels||w!=d.Width||h!=d.Height||fence.Get()!=sync){
            w=UINT(d.Width);h=d.Height;pitch=(w*4+255)&~255u;
            D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_READBACK;
            hp.CreationNodeMask=hp.VisibleNodeMask=1;
            D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
            desc.Width=U(pitch)*h;desc.Height=desc.SampleDesc.Count=1;
            desc.DepthOrArraySize=desc.MipLevels=1;desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            pixels.Reset();
            if(FAILED(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&desc,
                D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&pixels))))return false;
        }
        format=d.Format;stamp=now;fence=sync;signal=token;motion=pose;
        D3D12_TEXTURE_COPY_LOCATION src{},dst{};
        src.pResource=rt;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.pResource=pixels.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst.PlacedFootprint.Footprint={format,w,h,1,pitch};
        D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition={rt,0,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE};
        list->ResourceBarrier(1,&b);
        list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
        std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
        list->ResourceBarrier(1,&b);
        queued.store(true);
        return true;
    }
    Bytes readPixels(UINT width,UINT height){
        Bytes bgr(size_t(width)*height*3);
        D3D12_RANGE read{0,size_t(pitch)*h},none{};
        void* mapped=nullptr;
        checked(pixels->Map(0,&read,&mapped));
        bool rgb=format==DXGI_FORMAT_R8G8B8A8_UNORM||format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        for(UINT y=0;y<height;y++){
            auto data=reinterpret_cast<const UINT*>(static_cast<BYTE*>(mapped)+size_t(y*h/height)*pitch);
            auto out=bgr.data()+size_t(y)*width*3;
            for(UINT x=0;x<width;x++){
                UINT v=data[width==w?x:x*w/width];
                if(format==DXGI_FORMAT_R10G10B10A2_UNORM){
                    *out++=BYTE(v>>22);*out++=BYTE(v>>12);*out++=BYTE(v>>2);
                }else{
                    *out++=BYTE(rgb?v>>16:v);*out++=BYTE(v>>8);*out++=BYTE(rgb?v:v>>16);
                }
            }
        }
        pixels->Unmap(0,&none);
        return bgr;
    }
    Shot compress(JPEG& codec){
        double scale=std::min({1.,1920./w,1080./h});
        UINT width=UINT(w*scale)&~1u,height=UINT(h*scale)&~1u;
        auto bgr=readPixels(width,height);
        return std::make_shared<Frame>(Frame{stamp,width,height,motion,codec.encode(width,height,bgr)});
    }
};
struct Capture {
    Slot slots[4];
    unsigned write=0;
    double next=0;
    std::atomic<U> activeUntil{},epoch{};
    std::atomic<bool> enabled{true},started{},failed{},saving{},review{};
    std::mutex guard;
    std::atomic<bool> widescreen{true};
    Buffer buffer;
    Motion pose{};
    std::string notice;
    U until=0;
    Shot request,display;
    std::shared_ptr<Bytes> preview;
    void tell(std::string message,U duration=2600){
        std::lock_guard lock(guard);notice=std::move(message);until=clockMs()+duration;
    }
    void work(){
        Apartment com;JPEG codec;
        unsigned read=0;
        log("Rolling capture ready");
        for(;;){
            auto& s=slots[read%4];
            if(s.queued){
                U done=s.fence->GetCompletedValue();
                if(done>=s.signal){
                    if(done!=UINT64_MAX&&s.stamp>=epoch.load()&&enabled){
                        auto frame=s.compress(codec);
                        std::lock_guard lock(guard);
                        if(frame->time>=epoch.load()&&enabled)buffer.push(frame);
                    }
                    s.queued=false;++read;
                    continue;
                }
            }
            if(review){
                Shot image;
                {std::lock_guard lock(guard);if(request!=display)image=request;}
                if(image){
                    bool crop=widescreen.load();
                    auto pixels=std::make_shared<Bytes>(codec.decode(image->jpeg,960,540,true,crop));
                    std::lock_guard lock(guard);
                    if(request&&crop==widescreen.load()){preview=pixels;display=image;}
                    continue;
                }
            }
            Sleep(enabled?4:60);
        }
    }
    void submit(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,ID3D12Fence* f,U value){
        U now=clockMs();
        if(!enabled||failed||review||now>=activeUntil.load()||!dev||!list||!rt||!f||!value||now<next)return;
        if(!started.exchange(true)){
            // Retain our own code and state for the lifetime of the readback worker.
            HMODULE self=nullptr;
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                 reinterpret_cast<LPCWSTR>(&__ImageBase),&self)){failed=true;return;}
            std::thread([this]{
                try{work();}catch(...){failed=true;tell("Capture unavailable");log("Capture worker stopped.");}
            }).detach();
        }
        auto& slot=slots[write%4];
        if(slot.queued)return;
        Motion m;
        {std::lock_guard lock(guard);m=pose;}
        if(!slot.record(dev,list,rt,f,value,now,m)){
            failed=true;tell("Capture unavailable for this display format");log("Unsupported render target or readback allocation failure.");return;
        }
        ++write;
        next=std::max(next+1000./30,now+1000./30-8.);
    }
    void toggle(){
        std::lock_guard lock(guard);
        epoch=clockMs();enabled=!enabled.load();buffer.clear();
    }
    Clip snapshot(){
        std::lock_guard lock(guard);return buffer.frames;
    }
    void save(Clip clip){
        if(clip.size()<2){tell("Waiting for more frames");return;}
        if(saving.exchange(true)){tell("Export already running");return;}
        try{
            std::thread([this,frames=std::move(clip),crop=widescreen.load()]{
                SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
                try{
                    Apartment com;
                    auto dir=folder()/L"Clips";fs::create_directories(dir);
                    SYSTEMTIME t;GetLocalTime(&t);
                    char name[96];
                    std::snprintf(name,sizeof name,"Take-%04d%02d%02d-%02d%02d%02d-%03d",
                        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
                    auto file=dir/(std::string(name)+".mp4");
                    if(fs::exists(file)||fs::exists(dir/(std::string(name)+".csv")))throw E_FAIL;
                    movie(file,frames,crop);
                    tell(std::string("Saved  ")+name+".mp4",4200);
                    log(std::string("Saved ")+name);
                }catch(HRESULT hr){
                    log("Media Foundation export failed "+std::to_string(hr));tell("MP4 export failed. See Director.log");
                }catch(...){log("Could not write clip");tell("Could not write clip");}
                saving=false;
            }).detach();
        }catch(...){saving=false;throw;}
    }
};
}
