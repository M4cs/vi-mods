#include "gpu.h"
#include <cstdio>
#define TEST(c) do{if(!(c)){printf("Scooter check failed at line %d\n",__LINE__);exit(1);}}while(0)
using namespace scooter;
template<class T> void put(Addr p,T value){memcpy(reinterpret_cast<void*>(p),&value,sizeof value);}

static void testSelection(const Catalog& cars){
    constexpr uint64_t growler=0x45f41128d3e3cce2ULL,comet=0xf061c09618df81f2ULL;
    constexpr Word kind=0x11223344;
    alignas(8) array<uint8_t,0x4000> arena{};
    Addr base=Addr(arena.data()),table=base+0x10,slots=base+0x20,b=base+0x200;
    Word mix=binding;mix=(mix^(mix>>16))*0x85ebca6bU;mix=(mix^(mix>>13))*0xc2b2ae35U;mix^=mix>>16;
    put(table,1u);put(table+8,slots);put(slots,uint8_t(mix&127));put(slots+16,binding);
    put(slots+24,b);put(b+0x4c0,0x80000102u);put(b+0x4c8,kind);
    TEST(registeredType(table)==kind);
    put(b+0x4c0,0u);TEST(!registeredType(table));
    Addr cls=base+0x800,ui=base+0x900,owner=base+0xc00,all=base+0x1000;
    put(cls+0x18,kind);put(ui,cls);put(ui+16,screen);
    put(owner+8,uint8_t(1));put(owner+0x188,ui);put(owner+0xc0,all);
    auto list=[](Addr p,Word n){
        put(p+8,p+0x20);put(p+16,n);put(p+0x28,n);put(p+0x2c,n);
    };
    list(all,5);
    unsigned index=0;
    for(Word k=0;k<3;k++){
        Addr group=base+0x1200+k*0x100;
        put(ui+0x50+k*8,group);
        Word count=k==1?1:2;
        list(group,count);
        for(Word local=0;local<count;local++,index++){
            Addr card=base+0x1800+index*0x100,wrapper=card+0x80;
            put(card+8,index);put(all+0x48+8*index,card);
            put(group+0x48+8*local,wrapper);put(wrapper+8,card);
        }
    }
    auto select=[&](Word i,Word group,Word id,uint64_t model){
        put(owner+0x118,i);put(owner+0x114,group);put(owner+0xd0,id);put(owner+0xe8,model);
    };
    SplashGate splash;
    TEST(!splash.ready(true,10)&&!splash.ready(true,1009));
    TEST(splash.ready(true,1010)&&splash.ready(true,1020));
    TEST(!splash.ready(false,1030)&&!splash.ready(true,1050));
    TEST(!splash.ready(true,2049)&&splash.ready(true,2050));
    preview_gpu::AutoShutter timer{10};
    TEST(!timer.settled(100,growler,{growler,10,true})&&!timer.tracking);
    TEST(!timer.settled(200,growler,{comet,11,true})&&!timer.tracking);
    TEST(!timer.settled(300,growler,{growler,11,false})&&!timer.tracking);
    TEST(!timer.settled(400,growler,{growler,11,true})&&timer.tracking);
    TEST(!timer.settled(500,growler,{})&&!timer.tracking);
    TEST(!timer.settled(600,growler,{growler,11,true}));
    for(int i=1000;i<4000;i+=100)TEST(!timer.settled(i,growler,{growler,11,true}));
    TEST(timer.settled(4000,growler,{growler,11,true}));
    TEST(!timer.settled(4100,growler,{growler,12,true}));
    puts("Splash, reopen, same ride, new ride, motion, wrong model and interrupted countdown passed.");
    Reader r;
    Heap h{base,arena.size()};
    select(0,0,11,comet);
    TEST(r.poll(h,kind,100).model==comet);
    select(2,1,35,growler);TEST(r.poll(h,kind,140).vehicle==35);
    select(3,2,56,growler);auto one=r.poll(h,kind,180);
    select(4,2,59,growler);auto two=r.poll(h,kind,220);
    TEST(one.model==growler&&two.model==growler&&one!=two);
    auto car=modelByHash(cars,growler);TEST(car&&car->id==L"growler");
    TEST(storedName(*car,one.vehicle)==L"growler-00000038");
    TEST(storedName(*car,one.vehicle)!=storedName(*car,two.vehicle));
    TEST(!modelByHash(cars,0x123456));
    put(base+0x1c30,uint8_t(1));TEST(!r.poll(h,kind,260));
    put(base+0x1c30,uint8_t(0));select(4,1,59,growler);TEST(!r.poll(h,kind,300));
    select(5,2,59,growler);TEST(!r.poll(h,kind,340));
    select(4,2,invalid,growler);TEST(!r.poll(h,kind,380));
    select(4,2,59,growler);put(ui+16,0u);TEST(!r.poll(h,kind,420));
    put(ui+16,screen);TEST(!r.poll(h,0,480));TEST(r.poll(h,kind,500)==two);
    put(owner+8,uint8_t(0));TEST(!r.poll(h,kind,550));
    put(owner+8,uint8_t(1));put(owner+0xc0,Addr(0xbad));TEST(!r.poll(h,kind,600));
    puts("Native binding, three sections, duplicate models, empty slot, stale row and app exit passed.");
}

static void checkEntryOverrides(const Catalog& cars){
    auto model=modelByHash(cars,0x45f41128d3e3cce2ULL);
    TEST(model);
    auto fixture=fs::temp_directory_path()/(L"ScooterCheck-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64()));
    TEST(fs::create_directory(fixture));
    TEST(fs::create_directory(fixture/"Stored"));
    auto stock=fixture/"growler.png",custom=fixture/"Stored"/"growler-00000038.png";
    fs::copy_file("ScooterPreview/growler.png",stock);
    fs::copy_file("ScooterPreview/comet7.png",custom);
    ofstream(fixture/"Paint.ini")<<"[Paint]\ngrowler=001122\n[Stored]\ngrowler-00000038=ff7711\n";
    TEST(finish::paint(*model,fixture,56)==0xff7711);
    TEST(finish::paint(*model,fixture,59)==0x001122);
    auto customCard=preview_gpu::makeCard(fixture,*model,56);
    auto normal=preview_gpu::makeCard(fixture,*model,59);
    preview_gpu::Crop crop;
    D3D12_RESOURCE_DESC desc{};
    desc.Width=1920;desc.Height=1080;desc.SampleDesc.Count=1;
    TEST(!crop.setup(desc,false));
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    TEST(crop.setup(desc,false)&&crop.pitch%256==0&&crop.y==(1080-crop.h)/2);
    auto center=crop.y;
    TEST(crop.setup(desc,true)&&crop.y>center&&crop.y+crop.h<=1080);
    vector<uint32_t> raw(size_t(crop.pitch/4)*crop.h,0x00224466);
    auto colors=crop.decode(reinterpret_cast<uint8_t*>(raw.data()));
    TEST(colors.front()==0xff664422 && colors.back()==0xff664422);
    auto key=storedName(*model,56);
    TEST(crop.save(fixture,key,colors));
    auto photo=fixture/"Photos"/(key+L".png");
    auto taken=preview_gpu::makeCard(fixture,*model,56);
    TEST(taken&&customCard&&taken->rgba!=customCard->rgba);
    TEST(normal->rgba==preview_gpu::makeCard(fixture,*model,59)->rgba);
    fill(colors.begin(),colors.end(),0xff0088ff);
    TEST(crop.save(fixture,key,colors));
    TEST(preview_gpu::makeCard(fixture,*model,56)->rgba!=taken->rgba);
    {
        gp::Bitmap bak((photo.wstring()+L".bak").c_str());
        gp::Color c;
        TEST(bak.GetWidth()==816&&bak.GetHeight()==423&&bak.GetPixel(400,200,&c)==gp::Ok);
        TEST(c.GetR()==102&&c.GetG()==68&&c.GetB()==34);
    }
    TEST(crop.save(fixture,key,colors));
    TEST(fs::remove(photo)&&fs::remove(photo.wstring()+L".bak")&&fs::remove(fixture/"Photos"));
    TEST(preview_gpu::makeCard(fixture,*model,56)->rgba==customCard->rgba);
    puts("Photo crop, channel order, retakes, backup, stored override and sibling isolation passed.");
    TEST(fs::remove(custom));
    auto painted=preview_gpu::makeCard(fixture,*model,56);
    TEST(customCard&&normal&&painted);
    TEST(customCard->rgba!=painted->rgba && normal->rgba!=painted->rgba);
    preview_gpu::Stream stream;
    int uploads=0;
    auto send=[](void* ctx,const unsigned char* bytes,unsigned n){
        TEST(n==504*327*4);
        if(bytes)++*static_cast<int*>(ctx);
        return true;
    };
    stream.publish(normal);stream.show(&uploads,send);stream.show(&uploads,send);
    TEST(uploads==1);
    stream.publish(customCard);stream.show(&uploads,send);TEST(uploads==2);
    stream.publish(nullptr);stream.show(&uploads,send);TEST(uploads==2);
    fs::remove(stock);fs::remove(fixture/"Paint.ini");fs::remove(fixture/"Stored");fs::remove(fixture);
    puts("Per-entry PNG, paint, canvas change and reuse passed.");
}

int main(){
    Gdiplus::GdiplusStartupInput options;
    ULONG_PTR token{};
    TEST(Gdiplus::GdiplusStartup(&token,&options,nullptr)==Gdiplus::Ok);
    auto cars=loadModels(L"ScooterPreview");
    TEST(cars.size()>=317);
    testSelection(cars);
    checkEntryOverrides(cars);
    for(const auto& car:cars){
        TEST(modelByHash(cars,car.hash)==&car);
        auto card=preview_gpu::makeCard(L"ScooterPreview",car,77);
        TEST(card&&card->rgba.size()==504*327*4);
    }
    printf("%zu distinct native model hashes and rendered cards passed.\n",cars.size());
    Gdiplus::GdiplusShutdown(token);
}
