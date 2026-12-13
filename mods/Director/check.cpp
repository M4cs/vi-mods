#include "media.h"
#include "camera.h"
#include <iostream>
using namespace director;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"Director failure at "<<__LINE__<<"\n";return 1;}}while(0)
int wmain(int argc,wchar_t** argv){
    try{
        Target t{{200,300,10},2.8f};
        Rig rig;
        Pose p=preset(Roller);
        rig.begin(t.world(p));
        REQUIRE((t.local(rig.pose).p-p.p).norm()<.0001f);
        rig.select(Chase,t);
        for(int i=0;i<180;i++){t.p.y+=1;rig.update(t,{},1/60.f,4);}
        REQUIRE((t.local(rig.pose).p-preset(Chase).p).norm()<.001f);
        p.r.z=3.12f;REQUIRE(rig.seq.add(p));
        rig.seq.go(2);p.r.z=-3.12f;REQUIRE(rig.seq.add(p));
        rig.seq.go(1);REQUIRE(std::abs(rig.seq.sample().r.z)>3.14f);
        REQUIRE(rig.seq.toggle());rig.seq.advance(2);
        REQUIRE(!rig.seq.playing&&rig.seq.cursor==2);
        rig.seq.erase();REQUIRE(!rig.seq.toggle());
        Sequence arc;
        REQUIRE(arc.add(preset(Orbit,0)));arc.go(4);REQUIRE(arc.add(preset(Orbit,pi)));
        arc.go(2);auto mid=arc.sample();
        REQUIRE(std::abs(std::hypot(mid.p.x,mid.p.y)-6.3f)<.01f);
        REQUIRE(std::abs(wrap(aim(mid.p*-1).z-mid.r.z))<.01f);
        Sequence orbit;
        for(int i=0;i<=4;++i){
            orbit.go(i*4.5f);
            REQUIRE(orbit.add(preset(Orbit,(135-90*i)*pi/180)));
        }
        for(int frame=0;frame<=540;++frame){
            orbit.go(float(frame)/30);
            auto shot=orbit.sample();
            float expected=(135-20*float(frame)/30)*pi/180;
            REQUIRE(std::abs(wrap(shot.r.z-expected))<.00001f);
            REQUIRE((shot.p-preset(Orbit,expected).p).norm()<.0001f);
        }
        Sequence dolly;
        REQUIRE(dolly.add(Pose{{0,0,0},{},30}));
        dolly.go(4);REQUIRE(dolly.add(Pose{{2,0,0},{},70}));
        dolly.go(1);REQUIRE(dolly.sample().p.x==.5f&&dolly.sample().fov==40);
        Apartment init;
        Buffer ring;
        for(U t=0;t<=33000;t+=20)ring.push(std::make_shared<Frame>(Frame{t,640,360}));
        REQUIRE(ring.frames.front()->time==3020&&seek(ring.frames,3041)==1);
        ring.push(std::make_shared<Frame>(Frame{33020,1280,720}));
        REQUIRE(ring.frames.size()==1);
        ring.clear();
        JPEG codec;
        Bytes pixels(640*360*3);
        for(UINT y=0;y<360;y++)for(UINT x=0;x<640;x++){
            auto p=&pixels[(y*640+x)*3];
            p[0]=y<180?15:220;p[1]=40;p[2]=y<180?220:15;
        }
        auto img=codec.encode(640,360,pixels);
        REQUIRE(codec.decode(img,960,540,true)[0]>190);
        REQUIRE(gate(1080,true).top==96&&gate(1080,true).height==768);
        REQUIRE(gate(1080,false).height==1080);
        for(UINT h=360;h<=2160;h+=2){
            auto g=gate(h,true);
            REQUIRE(!(g.height%2)&&g.top+g.height<=h*4/5);
        }
        auto cropped=codec.decode(img,640,gate(360,true).height,false,true);
        REQUIRE(cropped.size()==640*256*4&&cropped[2]>190&&cropped[cropped.size()-4]>190);
        U frames=argc>2?900:60;
        for(U i=0;i<frames;i++)ring.push(std::make_shared<Frame>(Frame{i*1000/30,640,360,{},img}));
        if(argc>1)movie(argv[1],ring.frames,true);
        std::cout<<"Director rolling clip, seek, discontinuity and JPEG checks passed\n";
    }catch(HRESULT hr){std::cerr<<"Media error "<<std::hex<<hr<<"\n";return 1;}
}
