#include "photo.h"
#include <dxgi1_4.h>
#include <iostream>
using namespace director;
int wmain(int argc,wchar_t** argv){
    try{
        Apartment init;
        if(argc>2){
            HANDLE file=CreateFileW(argv[2],GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
            if(file==INVALID_HANDLE_VALUE)return 8;
            HANDLE mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);
            if(!mapping)return 9;
            auto image=MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);
            if(!image||!photo::provider(reinterpret_cast<HMODULE>(image),true))return 10;
            UnmapViewOfFile(image);CloseHandle(mapping);CloseHandle(file);
            std::cout<<"Verified exact Vodka Photo Studio provider and screenshot stub.\n";
        }
        ComPtr<IDXGIFactory4> factory;
        checked(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter> warp;
        checked(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)));
        ComPtr<ID3D12Device> dev;
        checked(D3D12CreateDevice(warp.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)));
        ComPtr<ID3D12CommandQueue> queue;
        D3D12_COMMAND_QUEUE_DESC q{};
        checked(dev->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)));
        ComPtr<ID3D12CommandAllocator> alloc;
        checked(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&alloc)));
        ComPtr<ID3D12GraphicsCommandList> list;
        checked(dev->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,alloc.Get(),nullptr,IID_PPV_ARGS(&list)));
        ComPtr<ID3D12Fence> fence;
        checked(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
        ComPtr<ID3D12DescriptorHeap> heap;
        D3D12_DESCRIPTOR_HEAP_DESC hd{};hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;hd.NumDescriptors=1;
        checked(dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));
        auto handle=heap->GetCPUDescriptorHandleForHeapStart();
        U signal=0;
        JPEG codec;
        Slot slot;
        for(auto fmt:{DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_FORMAT_R10G10B10A2_UNORM}){
            D3D12_RESOURCE_DESC desc{};
            desc.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            desc.Width=signal?1920:3840;desc.Height=signal?1080:2160;desc.MipLevels=desc.DepthOrArraySize=desc.SampleDesc.Count=1;
            desc.Format=fmt;desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;
            ComPtr<ID3D12Resource> rt;
            checked(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&desc,
                D3D12_RESOURCE_STATE_RENDER_TARGET,nullptr,IID_PPV_ARGS(&rt)));
            dev->CreateRenderTargetView(rt.Get(),nullptr,handle);
            float red[]={.94f,.1f,.04f,1},blue[]={.04f,.1f,.94f,1};
            list->ClearRenderTargetView(handle,red,0,nullptr);
            D3D12_RECT half{0,LONG(desc.Height/2),LONG(desc.Width),LONG(desc.Height)};list->ClearRenderTargetView(handle,blue,1,&half);
            if(!slot.record(dev.Get(),list.Get(),rt.Get(),fence.Get(),++signal,1000,{}))return 2;
            checked(list->Close());
            ID3D12CommandList* all[]={list.Get()};queue->ExecuteCommandLists(1,all);
            checked(queue->Signal(fence.Get(),signal));checked(fence->SetEventOnCompletion(signal,nullptr));
            if(fence->GetCompletedValue()!=signal)return 3;
            if(argc>1&&signal==1){
                auto full=slot.readPixels(slot.w,slot.h);
                if(slot.w!=3840||slot.h!=2160||full[2]<200||full[full.size()-3]<200)return 5;
                photo::png(fs::path(argv[1]).replace_extension(L".png"),slot.w,slot.h,full);
            }
            U now=clockMs();
            auto img=slot.compress(codec);slot.queued=false;
            std::cout<<"1080p "<<fmt<<" readback + JPEG "<<clockMs()-now<<" ms\n";
            auto pixels=codec.decode(img->jpeg,960,540,true);
            if(pixels[0]<200||pixels[2]>50||pixels[pixels.size()-2]<200)return 4;
            if(argc>1&&signal==1){
                Clip clip;
                for(U i=0;i<60;i++){
                    auto shot=std::make_shared<Frame>(*img);shot->time=i*1000/30;
                    clip.push_back(shot);
                }
                movie(argv[1],clip);
            }
            checked(alloc->Reset());checked(list->Reset(alloc.Get(),nullptr));
        }
    }catch(HRESULT hr){std::cerr<<"GPU check failed "<<std::hex<<hr<<"\n";return 1;}
}
