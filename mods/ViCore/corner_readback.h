#pragma once
#include "banner.h"
#include <d3d12.h>
#include <wrl/client.h>

namespace coast::banner {
// The render target still holds just the game at this point in the frame.
// Keep at most one copy in flight and never wait on a fence from Present.
struct Readback {
    Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
    Microsoft::WRL::ComPtr<ID3D12Fence> owner;
    UINT64 capacity=0,pending=0,next=0,stamp=0;
    UINT w=0,h=0,pitch=0;
    bool tenBit=false;

    void step(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* target,
              ID3D12Fence* fence,UINT64 signal,UINT64 now,Watch& state){
        if(!dev||!list||!target||!fence)return;
        if(owner.Get()!=fence){
            if(!state.requested&&!owner)return;
            owner=fence;buffer.Reset();capacity=pending=next=0;
            state.last={};state.until=0;
        }
        if(!state.requested){state.last={};state.until=0;stamp=0;return;}
        if(pending){
            auto done=fence->GetCompletedValue();
            if(done<pending||done==UINT64_MAX)return;
            pending=0;
            D3D12_RANGE read{0,size_t(pitch)*h},empty{};
            void* mapped=nullptr;
            if(stamp&&now-stamp<300&&SUCCEEDED(buffer->Map(0,&read,&mapped))){
                auto line=findLine(static_cast<const uint8_t*>(mapped),w,h,pitch,tenBit);
                buffer->Unmap(0,&empty);
                state.observe(line,now);
            }
        }
        if(now<next)return;
        next=now+75;
        auto desc=target->GetDesc();
        if(desc.SampleDesc.Count!=1||desc.Width<640||desc.Height<540||desc.Height>4320)return;
        auto format=desc.Format;
        tenBit=format==DXGI_FORMAT_R10G10B10A2_UNORM;
        if(!tenBit&&format!=DXGI_FORMAT_R8G8B8A8_UNORM&&format!=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
           &&format!=DXGI_FORMAT_B8G8R8A8_UNORM&&format!=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB)return;
        UINT scale=std::min(desc.Height,UINT(desc.Width*1080/1600));
        w=448*scale/1080;h=272*scale/1080;pitch=(4*w+255)&~255u;
        UINT64 size=UINT64(pitch)*h;
        if(size>capacity){
            D3D12_HEAP_PROPERTIES heap{};
            heap.Type=D3D12_HEAP_TYPE_READBACK;heap.CreationNodeMask=heap.VisibleNodeMask=1;
            D3D12_RESOURCE_DESC d{};
            d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
            d.Width=size;d.Height=d.SampleDesc.Count=1;
            d.DepthOrArraySize=d.MipLevels=1;
            d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            Microsoft::WRL::ComPtr<ID3D12Resource> fresh;
            if(FAILED(dev->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,
                  D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&fresh)))){
                next=now+3000;return;
            }
            buffer=std::move(fresh);capacity=size;
        }
        D3D12_BOX box{UINT(desc.Width)-w,desc.Height-h,0,UINT(desc.Width),desc.Height,1};
        D3D12_TEXTURE_COPY_LOCATION from{},to{};
        from.pResource=target;from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        to.pResource=buffer.Get();to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        to.PlacedFootprint.Footprint={format,w,h,1,pitch};
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition={target,0,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE};
        list->ResourceBarrier(1,&barrier);
        list->CopyTextureRegion(&to,0,0,0,&from,&box);
        std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
        list->ResourceBarrier(1,&barrier);
        pending=signal;stamp=now;
    }
};

inline void sampleCorner(ID3D12Device* dev,ID3D12GraphicsCommandList* list,ID3D12Resource* target,
                         ID3D12Fence* fence,UINT64 signal) noexcept {
    static Readback copy;
    copy.step(dev,list,target,fence,signal,GetTickCount64(),watch);
}
}
