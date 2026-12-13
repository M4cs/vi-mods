#pragma once
#include "camera.h"
#include "capture.h"
namespace director {
inline std::atomic<U> raisedModel{};
extern "C" __declspec(dllexport) bool DirectorRideHeightV1(U model)noexcept{
    return model&&raisedModel.load()==model;
}
// Local one-shot camera cues. Never accept paths, native commands or game writes.
struct Take {
    Sequence seq;
    Target anchor{};
    U model{},stamp{},search{};
    float lift{},hold{};
    bool running=false;
    bool parse(std::istream& file,U wanted){
        unsigned count=0;
        U id=0;
        float raise=0;
        if(!(file>>std::hex>>id>>std::dec>>raise>>count)||!id||id!=wanted||
           !(raise>=0&&raise<=20)||count<2||count>64)return false;
        Sequence temp;
        for(unsigned i=0;i<count;i++){
            Pose p;float t;
            if(!(file>>t>>p.p.x>>p.p.y>>p.p.z>>p.r.x>>p.r.y>>p.r.z>>p.fov)
               ||!(t>=0&&t<=25)||(!i&&t!=0)||(i&&t<temp.cursor+.06f)
               ||p.p.norm()>30||p.r.norm()>8||!(p.fov>=10&&p.fov<=105))return false;
            temp.go(t);
            if(!temp.add(p))return false;
        }
        if(temp.cursor<1||temp.cursor<raise)return false;
        temp.go(0);temp.toggle();
        seq=std::move(temp);model=id;lift=raise;
        return true;
    }
    bool poll(U now,U id,Target target){
        if(now<search)return false;
        search=now+450;
        auto cue=folder()/L"Take.txt";
        if(GetFileAttributesW(cue.c_str())==INVALID_FILE_ATTRIBUTES)return false;
        std::ifstream input(cue);
        if(!parse(input,id))return false;
        input.close();
        if(!MoveFileExW(cue.c_str(),(folder()/L"Take.played").c_str(),MOVEFILE_REPLACE_EXISTING))return false;
        stamp=now;anchor=target;hold=0;running=true;
        log("Starting parked take");
        return true;
    }
    Pose sample(float dt){
        seq.advance(dt);
        if(!seq.playing)hold+=dt;
        raisedModel=seq.cursor<lift?model:0;
        return anchor.world(seq.sample());
    }
    void stop(){running=false;raisedModel=0;}
    void finish(Capture& c){
        auto clip=c.snapshot();
        while(!clip.empty()&&clip.front()->time<stamp)clip.pop_front();
        stop();
        log("Parked take finished");
        c.save(std::move(clip));
    }
};
}
