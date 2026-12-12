#pragma once
#include <d3d12.h>
#include <wrl/client.h>
#include <atomic>
#include <mutex>
#include <memory>
#include <utility>
namespace preview_gpu {
using Microsoft::WRL::ComPtr;
using Canvas=bool (*)(void*,const unsigned char*,unsigned);
enum Event:unsigned {Hook=1,Submitted=2,Received=4,RowSeen=8,ModelSeen=16,Displayed=32,
    BadFormat=64,AllocFailed=128,MapFailed=256,CardFailed=512,DrawFailed=1024,Failed=2048,
    OcrFailed=4096,NoName=8192,Black=16384};
struct Tile {
    int w=0,h=0,pitch=0;
    DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
    vector<uint8_t> pixels;
    Buffer decode()const{
        Buffer b(w,h);
        bool rgb=format==DXGI_FORMAT_R8G8B8A8_UNORM||format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        for(int j=0;j<h;j++){
            auto src=reinterpret_cast<const uint32_t*>(pixels.data()+size_t(pitch)*j);
            for(int i=0;i<w;i++){
                uint32_t v=src[i];
                if(format==DXGI_FORMAT_R10G10B10A2_UNORM)
                    v=((v&1020)<<14)|((v>>4)&0xff00)|((v>>22)&255);
                else if(rgb)v=((v&255)<<16)|(v&0xff00)|((v>>16)&255);
                b.at(i,j)=v|0xff000000;
            }
        }
        return b;
    }
};
struct Transfer {
    ComPtr<ID3D12Resource> storage;
    ComPtr<ID3D12Fence> owner;
    UINT64 bytes=0,pending=0,next=0;
    int w=0,h=0,pitch=0;
    DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
    // Called only from the overlay's DX12 recording thread. Never wait on a fence.
    template<class Consumer>
    void record(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* rt,ID3D12Fence* fence,
                UINT64 signal,UINT64 now,unsigned period,atomic<unsigned>& events,Consumer deliver){
        events.fetch_or(Hook);
        if(owner.Get()!=fence){
            storage.Reset();owner=fence;pending=bytes=next=0;
        }
        if(pending){
            auto finished=fence->GetCompletedValue();
            if(finished<pending||finished==UINT64_MAX)return;
            pending=0;
            Tile t{w,h,pitch,format,{}};
            size_t n=size_t(pitch)*h;
            t.pixels.resize(n);
            D3D12_RANGE range{0,n},empty{0,0};
            void* mem=nullptr;
            if(SUCCEEDED(storage->Map(0,&range,&mem))){
                memcpy(t.pixels.data(),mem,n);
                storage->Unmap(0,&empty);
                events.fetch_or(Received);
                deliver(std::move(t));
            }else events.fetch_or(MapFailed);
        }
        if(now<next)return;
        next=now+period;
        auto desc=rt->GetDesc();
        if(desc.Width<640||desc.Height<360||desc.Height>4320||desc.SampleDesc.Count!=1)return;
        format=desc.Format;
        if(format!=DXGI_FORMAT_R8G8B8A8_UNORM&&format!=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB&&
           format!=DXGI_FORMAT_B8G8R8A8_UNORM&&format!=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB&&
           format!=DXGI_FORMAT_R10G10B10A2_UNORM){events.fetch_or(BadFormat);return;}
        int height=std::min(int(desc.Height),int(desc.Width)*1080/1050);
        w=height*840/1080;h=height*940/1080;
        pitch=(w*4+255)&~255;
        UINT64 n=UINT64(pitch)*h;
        if(!storage||bytes<n){
            storage.Reset();
            D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_READBACK;
            hp.CreationNodeMask=hp.VisibleNodeMask=1;
            D3D12_RESOURCE_DESC buffer{};
            buffer.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
            buffer.Width=n;buffer.Height=buffer.DepthOrArraySize=buffer.MipLevels=1;
            buffer.SampleDesc.Count=1;buffer.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            if(FAILED(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&buffer,D3D12_RESOURCE_STATE_COPY_DEST,
                nullptr,IID_PPV_ARGS(&storage)))){events.fetch_or(AllocFailed);next=now+2500;return;}
            bytes=n;
        }
        UINT x=(UINT(desc.Width)-w)/2,y=(desc.Height-h)/2;
        D3D12_BOX box{x,y,0,x+UINT(w),y+UINT(h),1};
        D3D12_TEXTURE_COPY_LOCATION src{},dst{};
        src.pResource=rt;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.pResource=storage.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst.PlacedFootprint.Footprint={format,UINT(w),UINT(h),1,UINT(pitch)};
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition={rt,0,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE};
        list->ResourceBarrier(1,&barrier);
        list->CopyTextureRegion(&dst,0,0,0,&src,&box);
        std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
        list->ResourceBarrier(1,&barrier);
        pending=signal;
        events.fetch_or(Submitted);
    }
};
struct Card {
    vector<uint8_t> rgba;
    const Model* model=nullptr;
};
shared_ptr<Card> makeCard(fs::path dir,const Model& m){
    Surface s(504,327);
    if(!drawCard(s,dir,m))return {};
    auto c=make_shared<Card>();c->model=&m;
    c->rgba.resize(504*327*4);
    // GDI+ outputs premultiplied BGRA. ImGui's shader expects straight RGBA.
    for(size_t i=0;i<c->rgba.size();i+=4){
        unsigned a=s.data[i+3];
        if(!a)continue;
        for(int k=0;k<3;k++)c->rgba[i+k]=uint8_t(min(255u,(255*s.data[i+2-k]+a/2)/a));
        c->rgba[i+3]=uint8_t(a);
    }
    return c;
}
struct Stream {
    Transfer gpu;
    atomic<unsigned> events{0},period{155};
    HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    mutex guard;
    Tile input;
    shared_ptr<Card> active,uploaded;
    ULONGLONG stamp=0;
    void accept(Tile&& tile){
        unique_lock lock(guard,std::try_to_lock);
        if(!lock)return;
        input=std::move(tile);
        SetEvent(wake);
    }
    void publish(shared_ptr<Card> c){
        lock_guard lock(guard);
        active=std::move(c);stamp=GetTickCount64();
    }
    void show(void* ctx,Canvas out){
        shared_ptr<Card> card;
        {unique_lock lock(guard,std::try_to_lock);
         if(!lock||GetTickCount64()-stamp>420)return;
         card=active;}
        if(!card)return;
        auto p=uploaded==card?nullptr:card->rgba.data();
        if(out(ctx,p,unsigned(card->rgba.size()))){
            uploaded=card;events.fetch_or(Displayed);
        }else events.fetch_or(DrawFailed);
    }
};
struct Recognizer {
    shared_ptr<Card> card;
    Buffer previous{1,1};
    int y=-1000;
    ULONGLONG last=0;
    void process(Stream& stream,Tile const& t,OcrEngine const& engine,Catalog const& cars,fs::path dir){
        Buffer frame=t.decode();
        Row row{};
        if(!detect(frame,row)){
            bool black=true;
            for(size_t i=0;i<frame.px.size();i+=431)if(light(frame.px[i])>8){black=false;break;}
            if(black)stream.events.fetch_or(Black);
            stream.period=155;
            stream.publish(nullptr);y=-1000;
            return;
        }
        stream.events.fetch_or(RowSeen);
        stream.period=70;
        Buffer tile=straighten(frame,row);
        int changes=0;
        if(previous.w==tile.w)for(int j=15;j<tile.h-15;j+=4)for(int i=4;i<tile.w-4;i+=4)
            changes+=abs(light(tile.at(i,j))-light(previous.at(i,j)))>105;
        auto now=GetTickCount64();
        bool moved=abs(row.top.y-y)>frame.h*.035f||changes>145;
        if(moved||!card||now-last>500){
            if(moved)stream.publish(nullptr);
            auto m=readRow(engine,cars,frame,row);
            if(m){
                stream.events.fetch_or(ModelSeen);
                if(!card||m!=card->model)card=makeCard(dir,*m);
                if(!card)stream.events.fetch_or(CardFailed);
            }else{
                stream.events.fetch_or(NoName);
                if(moved||now-last>800)card.reset();
                stream.period=120;
            }
            if(m||!card){last=now;y=int(row.top.y);previous=std::move(tile);}
        }
        stream.publish(card);
    }
};
}
