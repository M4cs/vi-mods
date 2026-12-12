#include <cstdio>
#include "gpu_test.h"
Buffer loadFrame(const wchar_t* file,int height){
    gp::Bitmap source(file);
    if(!source.GetWidth())throw runtime_error("No frame");
    int w=height*840/1080,h=height*940/1080;
    Buffer view(w,h);
    {
        gp::Bitmap dest(w,h,w*4,PixelFormat32bppARGB,(BYTE*)view.px.data());
        gp::Graphics g(&dest);
        g.SetInterpolationMode(gp::InterpolationModeHighQualityBicubic);
        int v=source.GetHeight(),u=source.GetWidth();
        int cw=v*840/1080,ch=v*940/1080;
        g.DrawImage(&source,gp::Rect(0,0,w,h),(u-cw)/2,(v-ch)/2,cw,ch,gp::UnitPixel);
    }
    return view;
}
int test(OcrEngine const& engine){
    auto cars=loadModels(L"ScooterPreview");
    if(fs::exists(L"../phone3.jpg"))preview_gpu::run_test(engine,cars,L"../phone3.jpg");
    int errors=0;
    for(auto& car:cars){
        Surface frame(504,327);
        if(!drawCard(frame,L"ScooterPreview",car)){
            wprintf(L"Missing %ls\n",car.id.c_str());++errors;
        }
        if(car.id==L"growler"||car.id==L"alvinov1"||car.id==L"comet7"||car.id==L"stanier55"||car.id==L"dominatorbuggy"||car.id==L"penumbraff"||car.id==L"elegy"||car.id==L"bison"){
            gp::Bitmap bmp(frame.w,frame.h,frame.w*4,PixelFormat32bppPARGB,frame.data);
            CLSID clsid={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
            bmp.Save((L"../card-"+car.id+L".png").c_str(),&clsid,nullptr);
        }
    }
    wprintf(L"%zu model cards, %d errors\n",cars.size(),errors);
    if(match(cars,L"Empty")||match(cars,L"Garage")||!match(cars,L"'55 Stanier")||match(cars,L"'55 Stanier")->id!=L"stanier55")++errors;
    Buffer blank(840,940);Row dummy{};
    if(detect(blank,dummy))++errors;
    if(fs::exists(L"../phone2.jpg")){
        auto frame=loadFrame(L"../phone2.jpg",1080);
        for(auto [id,x,y,m]:std::vector<std::tuple<wstring,int,int,float>>{
          {L"comet7",266,148,.052f},{L"dominatorbuggy",235,356,.075f},
          {L"stanier55",221,439,.087f},{L"penumbraff",194,608,.11f},{L"elegy",184,707,.12f}}){
            Row row{{float(y),m,float(x),float(x+326)},{float(y+76),m+.009f,float(x-12),float(x+314)}};
            auto car=readRow(engine,cars,frame,row);
            wprintf(L" expected %ls, got %ls\n",id.c_str(),car?car->id.c_str():L"none");
            errors+=!car||car->id!=id;
        }
    }
    for(auto file:{L"../phone1.jpg",L"../phone2.jpg",L"../phone3.jpg"}){
        if(!fs::exists(file))continue;
        for(int h:{1080,720,1440}){
            auto b=loadFrame(file,h);
            Row r{};
            wprintf(L"%ls %d ",file,h);
            if(!detect(b,r)){wprintf(L"no outline\n");++errors;continue;}
            wprintf(L"edge %.0f..%.0f y %.0f..%.0f",r.top.left,r.top.right,r.top.y,r.bot.y);
            auto m=readRow(engine,cars,b,r);
            wprintf(L" -> %ls\n",m?m->id.c_str():L"unrecognized");
            if(!m|| (wstring(file).find(L"phone1")!=wstring::npos&&m->id!=L"alvinov1")||(wstring(file).find(L"phone2")!=wstring::npos&&m->id!=L"growler"))++errors;
        }
    }
    return errors ? 1 : 0;
}
int main(){
    winrt::init_apartment();
    gp::GdiplusStartupInput opts; ULONG_PTR token;
    gp::GdiplusStartup(&token,&opts,nullptr);
    int errors=0;
    try{
        bool frames=fs::exists(L"../phone1.jpg") || fs::exists(L"../phone2.jpg") || fs::exists(L"../phone3.jpg");
        auto engine=frames ? newEngine() : OcrEngine{nullptr};
        if(frames && !engine)throw runtime_error("OCR missing");
        errors=test(engine);
    }catch(winrt::hresult_error const& e){wprintf(L"%ls\n",e.message().c_str());errors++;}
    gp::GdiplusShutdown(token);
    return errors ? 1 : 0;
}
