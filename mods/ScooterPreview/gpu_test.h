#pragma once
#include "gpu.h"
#include <dxgi1_6.h>
#pragma comment(lib,"d3d12.lib")
#pragma comment(lib,"dxgi.lib")
namespace preview_gpu {
void ok(HRESULT hr){if(FAILED(hr))winrt::throw_hresult(hr);}
void require(bool result){if(!result)throw runtime_error("GPU preview test failed");}
void run_test(OcrEngine const& engine,Catalog const& cars,const wchar_t* filename){
    ComPtr<IDXGIFactory4> factory;ok(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIAdapter> warp;ok(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)));
    ComPtr<ID3D12Device> dev;ok(D3D12CreateDevice(warp.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)));
    ComPtr<ID3D12CommandQueue> queue;D3D12_COMMAND_QUEUE_DESC q{};
    ok(dev->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)));
    ComPtr<ID3D12CommandAllocator> alloc;
    ok(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&alloc)));
    ComPtr<ID3D12GraphicsCommandList> list;
    ok(dev->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,alloc.Get(),nullptr,IID_PPV_ARGS(&list)));
    ComPtr<ID3D12Fence> fence;ok(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
    D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;hp.CreationNodeMask=hp.VisibleNodeMask=1;
    D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.Width=1920;desc.Height=1080;
    desc.SampleDesc.Count=desc.DepthOrArraySize=desc.MipLevels=1;
    desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    ComPtr<ID3D12Resource> tex;
    ok(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&tex)));
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};UINT64 bytes{};
    dev->GetCopyableFootprints(&desc,0,1,0,&fp,nullptr,nullptr,&bytes);
    D3D12_RESOURCE_DESC buf{};buf.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
    buf.Width=bytes;buf.SampleDesc.Count=buf.DepthOrArraySize=buf.MipLevels=buf.Height=1;
    buf.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    hp.Type=D3D12_HEAP_TYPE_UPLOAD;
    ComPtr<ID3D12Resource> staging;
    ok(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&buf,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&staging)));
    gp::Bitmap source(filename);
    require(source.GetWidth()==1920&&source.GetHeight()==1080);
    gp::BitmapData data{};gp::Rect area(0,0,1920,1080);
    require(source.LockBits(&area,gp::ImageLockModeRead,PixelFormat32bppARGB,&data)==gp::Ok);
    void* mapped=nullptr;D3D12_RANGE empty{0,0};
    ok(staging->Map(0,&empty,&mapped));
    for(int j=0;j<1080;j++){
        auto src=(uint8_t*)data.Scan0+j*data.Stride;
        auto dst=(uint8_t*)mapped+j*fp.Footprint.RowPitch;
        for(int i=0;i<1920*4;i+=4){dst[i]=src[i+2];dst[i+1]=src[i+1];dst[i+2]=src[i];dst[i+3]=255;}
    }
    staging->Unmap(0,nullptr);source.UnlockBits(&data);
    D3D12_TEXTURE_COPY_LOCATION s{},d{};s.pResource=staging.Get();s.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;s.PlacedFootprint=fp;
    d.pResource=tex.Get();list->CopyTextureRegion(&d,0,0,0,&s,nullptr);
    D3D12_RESOURCE_BARRIER b{};b.Transition={tex.Get(),0,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_RENDER_TARGET};
    list->ResourceBarrier(1,&b);
    Stream stream;
    auto send=[&](Tile&& tile){stream.accept(std::move(tile));};
    stream.gpu.record(dev.Get(),list.Get(),tex.Get(),fence.Get(),1,100,150,stream.events,send);
    require(stream.input.pixels.empty());
    ok(list->Close());ID3D12CommandList* cmds[]={list.Get()};queue->ExecuteCommandLists(1,cmds);ok(queue->Signal(fence.Get(),1));
    auto event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    ok(fence->SetEventOnCompletion(1,event));require(WaitForSingleObject(event,5000)==WAIT_OBJECT_0);CloseHandle(event);
    ok(alloc->Reset());ok(list->Reset(alloc.Get(),nullptr));
    stream.gpu.record(dev.Get(),list.Get(),tex.Get(),fence.Get(),2,135,150,stream.events,send);
    ok(list->Close());require(!stream.input.pixels.empty());
    Recognizer reader;
    reader.process(stream,stream.input,engine,cars,L"ScooterPreview");
    require(stream.active&&stream.active->model->id==L"comet7");
    int calls=0;
    auto canvas=[](void* ctx,const unsigned char* p,unsigned n)->bool{
        auto &i=*static_cast<int*>(ctx);
        require(n==504*327*4);
        if(!i)require(p&&p[(163*504+252)*4+3]>200);else require(!p);
        ++i;return true;
    };
    stream.show(&calls,canvas);stream.show(&calls,canvas);
    require(calls==2&&(stream.events.load()&63)==63);
    std::fill(stream.input.pixels.begin(),stream.input.pixels.end(),0);
    reader.process(stream,stream.input,engine,cars,L"ScooterPreview");
    stream.show(&calls,canvas);require(calls==2&&!stream.active);
    CloseHandle(stream.wake);
    wprintf(L"\nDX12 WARP: 1920x1080 RGBA8 -> fence-complete readback -> Comet S2 -> 504x327 card, texture reuse and hide passed.\n");
}
}
