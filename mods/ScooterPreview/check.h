#include "gpu.h"
#include "delivery.h"
#include <cstdio>
#define TEST(c) do{if(!(c)){printf("Scooter check failed at line %d\n",__LINE__);exit(1);}}while(0)
using namespace scooter;
template<class T> void put(Addr p,T value){memcpy(reinterpret_cast<void*>(p),&value,sizeof value);}

static void testSelection(const Catalog& cars){
    constexpr uint64_t growler=0x45f41128d3e3cce2ULL,comet=0xf061c09618df81f2ULL;
    {
        Selection one{growler,11,0,0},two{growler,12,1,0};
        Delivery d;
        TEST(!d.poll(one,true,false,false,{},1000));
        TEST(!d.poll(one,true,true,false,{},1010));
        TEST(!d.poll({},false,false,false,{growler,2,false},1600));
        TEST(d.poll({},false,false,false,{growler,2,false},2800)&&d.order.vehicle==11);
        d.clear();
        TEST(!d.poll(one,true,true,false,{},3000));
        TEST(!d.poll(two,true,false,false,{},3010)&&!d.order);
        TEST(!d.poll(two,true,true,false,{growler,2,false},3100));
        TEST(!d.poll({},false,false,false,{growler,2,false},5000));
        TEST(!d.poll({},false,false,false,{comet,3,false},5400)&&!d.order);
        TEST(!d.poll(one,true,true,false,{},6000));
        TEST(!d.poll(one,true,false,true,{},6010)&&!d.order);
        TEST(!d.poll(one,true,true,false,{},6200));
        TEST(!d.poll({},false,false,false,{growler,4,true},210000)&&!d.order);
    }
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

static void garageFixture(const Catalog& cars){
    auto m=modelByHash(cars,0x45f41128d3e3cce2ULL);TEST(m);
    alignas(8) array<uint8_t,4096> memory{};
    auto db=Addr(memory.data()),record=db+128;
    Garage source{db+4,db,db+256,db+384,db+512};
    put(db+4,1u);put(db+8,db+24);put(db+24,record);
    put(record+16,56u);put(record+24,41u);put(record+32,2u);
    put(record+36,2u);put(record+40,db+64);put(db+64,57u);put(db+68,13u);
    auto catalog=[&](Addr p,Word offset,Word id){
        put(p+20,1u);put(p+24,p+64);put(p+32,uint8_t(1));put(p+64,offset);
        put(db+offset+32,id);put(db+offset+25,uint8_t(1));put(db+offset+16,db+offset+128);
    };
    catalog(source.kits,1024,41);put(db+1024+128+24,m->hash);
    catalog(source.items,1536,57);
    auto item=db+1536;
    put(item+128+12,0xfdb508cbu);put(item+0x58,8u);put(item+0x2c,1u);
    put(item+0x30,item+184);put(item+184,item+224);put(item+224+16,item+256);
    put(item+0x50,item+176);put(item+176,3u);put(item+256+20,42u);
    catalog(source.colors,2048,42);put(db+2048+128+20,0xff302010u);
    auto sel=Selection{m->hash,56,0,2};
    auto setup=source.read(sel);
    TEST(setup&&setup->paint[0]==0x102030&&setup->parts.size()==2&&setup->parts[0]==13);
    TEST(!source.read(Selection{m->hash,57,0,2})&&!source.read(Selection{123,56,0,2}));
    put(record+36,2000u);TEST(!source.read(sel));put(record+36,2u);
    put(source.items+33,uint8_t(1));TEST(!source.read(sel));
    auto dir=fs::temp_directory_path()/(L"FitCheck-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64()));
    Studio studio(dir,[](const fs::path&,const char*){});
    TEST(studio.publish(*m,56,*setup));
    auto key=storedName(*m,56);
    TEST(lookup(dir,key).color==0x102030&&lookup(dir,storedName(*m,57)).color==invalid);
    auto cache=dir/"StudioCache";
    auto name=key+L"-"+setup->fingerprint();
    auto png=cache/(name+L".png");
    fs::copy_file("ScooterPreview/growler.png",png);
    TEST(lookup(dir,key).path==png);
    setup->parts[0]=14;
    TEST(studio.publish(*m,56,*setup)&&lookup(dir,key).path.empty());
    fs::remove(png);fs::remove(cache/(key+L".ref"));fs::remove(cache/(name+L".fit"));
    fs::remove(cache/(key+L"-"+setup->fingerprint()+L".fit"));fs::remove(cache);fs::remove(dir);
    puts("Stored ID and model cross-check, trait paint, part inventory, invalidation and stale catalog passed.");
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

// Optional local integration check with a caller-provided .fit in a scratch studio.
static void checkStudio(const Catalog& cars,const fs::path& job){
    auto folder=fs::absolute(job).parent_path();
    auto stem=job.stem().wstring();
    auto id=stem.substr(0,stem.find(L'-'));
    auto m=find_if(cars.begin(),cars.end(),[&](auto& model){return model.id==id;});
    TEST(m!=cars.end());
    Equipment e;
    ifstream in(job);string version;
    TEST(in>>version>>hex>>e.kit&&version=="v1");
    for(auto& color:e.paint)TEST(in>>color);
    Word value;
    while(in>>value)e.parts.push_back(value);
    TEST(!e.parts.empty());
    Studio studio(folder,[](const fs::path&,const char* s){puts(s);});
    TEST(studio.publish(*m,1,e));
    auto key=storedName(*m,1);
    for(int i=0;i<1800&&lookup(folder,key).path.empty();i++){
        studio.pump();
        if(!studio.running&&studio.jobs.empty())break;
        Sleep(200);
    }
    TEST(!lookup(folder,key).path.empty());
    Surface shot(504,327);
    TEST(drawCard(shot,folder,*m,1));
    gp::Bitmap out(504,327,504*4,PixelFormat32bppPARGB,shot.data);
    constexpr CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    TEST(out.Save((folder/(id+L"-card.png")).c_str(),&png)==gp::Ok);
}

int wmain(int argc,wchar_t** argv){
    Gdiplus::GdiplusStartupInput options;
    ULONG_PTR token{};
    TEST(Gdiplus::GdiplusStartup(&token,&options,nullptr)==Gdiplus::Ok);
    auto cars=loadModels(L"ScooterPreview");
    TEST(cars.size()>=317);
    if(argc==3&&wstring(argv[1])==L"--studio")checkStudio(cars,argv[2]);
    testSelection(cars);
    garageFixture(cars);
    checkEntryOverrides(cars);
    for(const auto& car:cars){
        TEST(modelByHash(cars,car.hash)==&car);
        auto card=preview_gpu::makeCard(L"ScooterPreview",car,77);
        TEST(card&&card->rgba.size()==504*327*4);
    }
    printf("%zu distinct native model hashes and rendered cards passed.\n",cars.size());
    Gdiplus::GdiplusShutdown(token);
}
