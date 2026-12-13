#pragma once
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>
#include <deque>
#include <string>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <stdexcept>

namespace director {
namespace fs=std::filesystem;
using Microsoft::WRL::ComPtr;
using U=uint64_t;
using Bytes=std::vector<BYTE>;
inline void checked(HRESULT hr){if(FAILED(hr))throw hr;}
struct Apartment {
    Apartment(){checked(CoInitializeEx(nullptr,COINIT_MULTITHREADED));}
    ~Apartment(){CoUninitialize();}
};
struct Media {
    Media(){checked(MFStartup(MF_VERSION));}
    ~Media(){MFShutdown();}
};
// Keep the full rolling source. Crop at playback/export so the choice is
// reversible in Review and the video never contains baked-in matte bars.
struct Gate {UINT top,height;};
inline Gate gate(UINT h,bool clean){
    if(!clean)return {0,h};
    return {h*96/1080&~1u,h*768/1080&~1u};
}
struct JPEG {
    ComPtr<IWICImagingFactory> factory;
    JPEG(){checked(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));}
    Bytes encode(UINT w,UINT h,const Bytes& bgr){
        if(!w||!h||bgr.size()!=size_t(w)*h*3)throw E_INVALIDARG;
        ComPtr<IStream> stream;
        checked(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
        ComPtr<IWICBitmapEncoder> enc;
        checked(factory->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,&enc));
        checked(enc->Initialize(stream.Get(),WICBitmapEncoderNoCache));
        ComPtr<IWICBitmapFrameEncode> frame;
        ComPtr<IPropertyBag2> bag;
        checked(enc->CreateNewFrame(&frame,&bag));
        PROPBAG2 prop{};wchar_t name[]=L"ImageQuality";prop.pstrName=name;
        VARIANT q{};q.vt=VT_R4;q.fltVal=.87f;
        checked(bag->Write(1,&prop,&q));
        checked(frame->Initialize(bag.Get()));
        checked(frame->SetSize(w,h));
        auto fmt=GUID_WICPixelFormat24bppBGR;
        checked(frame->SetPixelFormat(&fmt));
        if(fmt!=GUID_WICPixelFormat24bppBGR)throw E_FAIL;
        checked(frame->WritePixels(h,w*3,UINT(bgr.size()),const_cast<BYTE*>(bgr.data())));
        checked(frame->Commit());checked(enc->Commit());
        STATSTG st{};checked(stream->Stat(&st,STATFLAG_NONAME));
        Bytes result(st.cbSize.LowPart);
        checked(stream->Seek({},STREAM_SEEK_SET,nullptr));
        ULONG read=0;checked(stream->Read(result.data(),ULONG(result.size()),&read));
        if(read!=result.size())throw E_FAIL;
        return result;
    }
    Bytes decode(const Bytes& jpeg,UINT w,UINT h,bool preview,bool clean=false){
        ComPtr<IWICStream> stream;
        checked(factory->CreateStream(&stream));
        checked(stream->InitializeFromMemory(const_cast<BYTE*>(jpeg.data()),DWORD(jpeg.size())));
        ComPtr<IWICBitmapDecoder> dec;
        checked(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&dec));
        ComPtr<IWICBitmapFrameDecode> frame;checked(dec->GetFrame(0,&frame));
        ComPtr<IWICBitmapScaler> scale;
        IWICBitmapSource* src=frame.Get();
        ComPtr<IWICBitmapClipper> clipper;
        if(clean){
            UINT sw,sh;checked(src->GetSize(&sw,&sh));
            auto g=gate(sh,true);
            WICRect box{0,INT(g.top),INT(sw),INT(g.height)};
            checked(factory->CreateBitmapClipper(&clipper));
            checked(clipper->Initialize(src,&box));
            src=clipper.Get();
        }
        if(preview){
            checked(factory->CreateBitmapScaler(&scale));
            checked(scale->Initialize(src,w,h,WICBitmapInterpolationModeLinear));
            src=scale.Get();
        }
        ComPtr<IWICFormatConverter> conv;checked(factory->CreateFormatConverter(&conv));
        checked(conv->Initialize(src,preview?GUID_WICPixelFormat32bppRGBA:GUID_WICPixelFormat32bppBGR,
            WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        Bytes pixels(size_t(w)*h*4);
        checked(conv->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data()));
        return pixels;
    }
};
struct Motion {
    U model{};
    float x{},y{},z{},pitch{},roll{},yaw{},speed{};
    float cx{},cy{},cz{},cp{},cr{},cyaw{},fov{};
};
struct Frame {
    U time{};
    UINT w{},h{};
    Motion pose{};
    Bytes jpeg;
};
using Shot=std::shared_ptr<const Frame>;
using Clip=std::deque<Shot>;
struct Buffer {
    Clip frames;
    size_t used=0;
    static constexpr size_t limit=320ull<<20;
    void clear(){frames.clear();used=0;}
    void push(Shot s){
        if(!frames.empty()){
            auto& prev=*frames.back();
            if(s->time<=prev.time||s->time-prev.time>1500||prev.w!=s->w||prev.h!=s->h)clear();
        }
        used+=s->jpeg.size();
        frames.push_back(std::move(s));
        while(!frames.empty()&&(used>limit||frames.back()->time-frames.front()->time>=30000)){
            used-=frames.front()->jpeg.size();frames.pop_front();
        }
    }
};
inline size_t seek(const Clip& clip,U time){
    auto i=std::upper_bound(clip.begin(),clip.end(),time,[](U t,const Shot& f){return t<f->time;});
    return i==clip.begin()?0:size_t(i-clip.begin()-1);
}
inline void movie(const fs::path& file,const Clip& clip,bool clean=false){
    if(clip.size()<2)throw E_INVALIDARG;
    Media mf;
    JPEG codec;
    UINT w=clip.front()->w,h=gate(clip.front()->h,clean).height;
    ComPtr<IMFSinkWriter> writer;
    checked(MFCreateSinkWriterFromURL(file.c_str(),nullptr,nullptr,&writer));
    auto type=[&](GUID subtype){
        ComPtr<IMFMediaType> mt;
        checked(MFCreateMediaType(&mt));
        checked(mt->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
        checked(mt->SetGUID(MF_MT_SUBTYPE,subtype));
        checked(mt->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));
        checked(MFSetAttributeSize(mt.Get(),MF_MT_FRAME_SIZE,w,h));
        checked(MFSetAttributeRatio(mt.Get(),MF_MT_FRAME_RATE,30,1));
        checked(MFSetAttributeRatio(mt.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1));
        return mt;
    };
    auto output=type(MFVideoFormat_H264);
    checked(output->SetUINT32(MF_MT_AVG_BITRATE,w>1280?18000000:10000000));
    DWORD index=0;checked(writer->AddStream(output.Get(),&index));
    auto input=type(MFVideoFormat_RGB32);
    checked(input->SetUINT32(MF_MT_DEFAULT_STRIDE,w*4));
    checked(writer->SetInputMediaType(index,input.Get(),nullptr));
    checked(writer->BeginWriting());
    std::ofstream csv(fs::path(file).replace_extension(L".csv"));
    csv<<"ms,model,x,y,z,pitch,roll,yaw,speed,camX,camY,camZ,camPitch,camRoll,camYaw,fov\n"<<std::setprecision(9);
    const U origin=clip.front()->time;
    for(auto& f:clip){
        auto& p=f->pose;
        csv<<f->time-origin<<","<<std::hex<<p.model<<std::dec;
        for(float v:{p.x,p.y,p.z,p.pitch,p.roll,p.yaw,p.speed,p.cx,p.cy,p.cz,p.cp,p.cr,p.cyaw,p.fov})csv<<","<<v;
        csv<<"\n";
    }
    const U count=std::min<U>(900,1+((clip.back()->time-origin)*30+500)/1000);
    Bytes rgb;
    size_t last=SIZE_MAX;
    for(U i=0;i<count;i++){
        size_t slot=seek(clip,origin+(i*1000+15)/30);
        if(last!=slot){rgb=codec.decode(clip[slot]->jpeg,w,h,false,clean);last=slot;}
        ComPtr<IMFMediaBuffer> buffer;
        checked(MFCreateMemoryBuffer(DWORD(rgb.size()),&buffer));
        BYTE* data=nullptr;checked(buffer->Lock(&data,nullptr,nullptr));
        memcpy(data,rgb.data(),rgb.size());
        checked(buffer->Unlock());checked(buffer->SetCurrentLength(DWORD(rgb.size())));
        ComPtr<IMFSample> sample;checked(MFCreateSample(&sample));checked(sample->AddBuffer(buffer.Get()));
        auto start=i*10000000/30;
        checked(sample->SetSampleTime(start));
        checked(sample->SetSampleDuration((i+1)*10000000/30-start));
        checked(writer->WriteSample(index,sample.Get()));
    }
    checked(writer->Finalize());
    if(!csv.flush())throw E_FAIL;
}
}
