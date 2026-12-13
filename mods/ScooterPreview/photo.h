#pragma once
#include <d3d12.h>
#include <wrl/client.h>
#include <atomic>

namespace preview_gpu {
using Microsoft::WRL::ComPtr;

inline bool foreground(){
    DWORD process=0;
    auto window=GetForegroundWindow();
    return window && GetWindowThreadProcessId(window,&process) && process==GetCurrentProcessId();
}

struct Drive {
    uint64_t model=0,ride=0;
    bool parked=false;
};
inline bool sampleDrive(Drive& d){
    using Read=bool(*)(uint64_t*,uint64_t*,bool*);
    auto host=GetModuleHandleW(L"Coastline.dll");
    auto read=host?reinterpret_cast<Read>(GetProcAddress(host,"CoastlineDriveV1")):nullptr;
    return read && read(&d.model,&d.ride,&d.parked);
}

struct AutoShutter {
    uint64_t original=0,tracking=0,since=0,last=0;
    bool settled(uint64_t now,uint64_t model,const Drive& d){
        if(!d.ride || original==d.ride || d.model!=model || !d.parked){
            tracking=0;return false;
        }
        if(tracking!=d.ride || now-last>350){tracking=d.ride;since=now;}
        last=now;
        return now-since>=3000;
    }
};

struct Crop {
    UINT w=0,h=0,pitch=0,x=0,y=0;
    DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
    bool setup(const D3D12_RESOURCE_DESC& desc,bool chase){
        if(desc.Width<640||desc.Width>16384||desc.Height<360||desc.Height>4320||desc.SampleDesc.Count!=1)return false;
        format=desc.Format;
        if(format!=DXGI_FORMAT_R8G8B8A8_UNORM&&format!=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB&&
           format!=DXGI_FORMAT_B8G8R8A8_UNORM&&format!=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB&&
           format!=DXGI_FORMAT_R10G10B10A2_UNORM)return false;
        // Manual shots use a centered landscape crop. Chase cameras place the car lower.
        w=min(UINT(desc.Width)*7/10,desc.Height*(chase?100:124)/100);
        h=w*141/272;
        pitch=(w*4+255)&~255u;
        x=(UINT(desc.Width)-w)/2;
        y=chase?desc.Height*94/100-h:(desc.Height-h)/2;
        return true;
    }
    vector<uint32_t> decode(const uint8_t* pixels)const{
        vector<uint32_t> out(size_t(w)*h);
        bool rgb=format==DXGI_FORMAT_R8G8B8A8_UNORM||format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        for(UINT j=0;j<h;j++){
            auto src=reinterpret_cast<const uint32_t*>(pixels+size_t(pitch)*j);
            for(UINT i=0;i<w;i++){
                uint32_t v=src[i];
                if(format==DXGI_FORMAT_R10G10B10A2_UNORM)
                    v=((v&1020)<<14)|((v>>4)&0xff00)|((v>>22)&255);
                else if(rgb)v=((v&255)<<16)|(v&0xff00)|((v>>16)&255);
                out[j*w+i]=v|0xff000000;
            }
        }
        return out;
    }
    bool save(const fs::path& dir,const wstring& key,vector<uint32_t>& colors)const{
        if(key.empty()||!w||!h||colors.size()!=size_t(w)*h)return false;
        auto folder=dir/L"Photos";
        fs::create_directories(folder);
        auto target=folder/(key+L".png");
        auto temp=folder/(key+L"."+to_wstring(GetCurrentProcessId())+L".tmp");
        gp::Bitmap src(w,h,w*4,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(colors.data()));
        gp::Bitmap dest(816,423,PixelFormat24bppRGB);
        {
            gp::Graphics g(&dest);
            g.SetInterpolationMode(gp::InterpolationModeHighQualityBicubic);
            if(g.DrawImage(&src,0,0,816,423)!=gp::Ok)return false;
        }
        constexpr CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        if(dest.Save(temp.c_str(),&png)==gp::Ok){
            if(!fs::exists(target)){
                if(MoveFileW(temp.c_str(),target.c_str()))return true;
            }else if(ReplaceFileW(target.c_str(),temp.c_str(),(target.wstring()+L".bak").c_str(),0,nullptr,nullptr))
                return true;
        }
        DeleteFileW(temp.c_str());
        return false;
    }
};

// One request at a time. The frame callback only submits a GPU copy.
// The worker owns the buffer once submitted and maps it after the host fence.
struct PhotoSource {
    enum State { Idle,Requested,Recording,Submitted,Failed };
    atomic<State> state{Idle};
    ComPtr<ID3D12Resource> storage;
    ComPtr<ID3D12Fence> owner;
    UINT64 signal=0,deadline=0;
    bool chase=false;
    Crop crop;
    void request(bool automatic,uint64_t now){
        chase=automatic;deadline=now+300;state=Requested;
    }
    bool copy(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,ID3D12Fence* fence,UINT64 value){
        if(!dev||!list||!rt||!fence||!value||!crop.setup(rt->GetDesc(),chase))return false;
        D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_READBACK;
        hp.CreationNodeMask=hp.VisibleNodeMask=1;
        D3D12_RESOURCE_DESC buffer{};
        buffer.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
        buffer.Width=UINT64(crop.pitch)*crop.h;
        buffer.Height=buffer.SampleDesc.Count=1;
        buffer.DepthOrArraySize=buffer.MipLevels=1;
        buffer.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if(FAILED(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&buffer,D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr,IID_PPV_ARGS(&storage))))return false;
        D3D12_BOX box{crop.x,crop.y,0,crop.x+crop.w,crop.y+crop.h,1};
        D3D12_TEXTURE_COPY_LOCATION src{},dst{};
        src.pResource=rt;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.pResource=storage.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst.PlacedFootprint.Footprint={crop.format,crop.w,crop.h,1,crop.pitch};
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition={rt,0,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE};
        owner=fence;signal=value;
        list->ResourceBarrier(1,&barrier);
        list->CopyTextureRegion(&dst,0,0,0,&src,&box);
        swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
        list->ResourceBarrier(1,&barrier);
        return true;
    }
    void record(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,ID3D12Fence* fence,UINT64 value){
        if(state!=Requested)return;
        State expected=Requested;
        if(!state.compare_exchange_strong(expected,Recording))return;
        state=GetTickCount64()<=deadline && foreground() && copy(dev,list,rt,fence,value)?Submitted:Failed;
    }
    bool ready(uint64_t now){
        State expected=Requested;
        if(now>deadline)state.compare_exchange_strong(expected,Failed);
        auto current=state.load();
        return current==Failed || (current==Submitted && owner->GetCompletedValue()>=signal);
    }
    bool finish(const fs::path& dir,const wstring& key){
        bool ok=false;
        if(!key.empty() && state==Submitted && owner->GetCompletedValue()!=UINT64_MAX){
            D3D12_RANGE range{0,size_t(crop.pitch)*crop.h},empty{0,0};
            void* mem=nullptr;
            if(SUCCEEDED(storage->Map(0,&range,&mem))){
                vector<uint32_t> colors;
                try{colors=crop.decode(static_cast<uint8_t*>(mem));}catch(...){}
                storage->Unmap(0,&empty);
                try{ok=crop.save(dir,key,colors);}catch(...){}
            }
        }
        storage.Reset();owner.Reset();state=Idle;
        return ok;
    }
};
}
