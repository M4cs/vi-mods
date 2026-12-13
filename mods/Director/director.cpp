#include "photo.h"
#include "lens.h"
#include "take.h"
#include "timeline.h"
#include "controller.h"
#include <vise_game.hpp>

namespace director {
using namespace vise::natives;
using Handle=vise::NativeHandle;
using Inv=vise::game::NativeInvoker;
inline Point point(vise::Vec3 v){return {v.x,v.y,v.z};}
inline vise::Vec3 vec(Point p){return {p.x,p.y,p.z};}
static Capture& recorder(){static auto ptr=new Capture;return *ptr;}
static std::mutex screenLock;
static Status screen;
static std::atomic<U> lastTick{};
struct Input {
    bool held[256]{},edge[256]{};
    XINPUT_GAMEPAD pad{};
    unsigned tapped=0;
    void poll(bool focus,bool camera,U now){
        for(int key:std::initializer_list<int>{VK_F11,VK_F12,VK_TAB,VK_BACK,VK_SPACE,VK_DELETE,VK_OEM_4,VK_OEM_6,
                     'I','O','R','K','H','P','M',VK_LEFT,VK_RIGHT}){
            bool down=GetAsyncKeyState(key)&0x8000;
            edge[key]=down&&!held[key]&&focus;
            held[key]=down;
        }
        auto old=pad.wButtons;
        pad={};
        if(focus&&camera){
            static U retry[4]{};
            for(unsigned i=0;i<4;i++)if(now>=retry[i]){
                XINPUT_STATE state{};
                if(XInputGetState(i,&state)==ERROR_SUCCESS){pad=state.Gamepad;break;}
                retry[i]=now+1500;
            }
        }
        tapped=pad.wButtons&~old;
    }
    bool pressed(int vk,unsigned btn=0)const{return edge[vk]||(tapped&btn);}
    bool down(int vk,unsigned btn=0)const{return (GetAsyncKeyState(vk)&0x8000)||(pad.wButtons&btn);}
    float axis(SHORT n)const{
        return std::copysign(std::pow(std::max(0.f,(std::abs(int(n))-6500)/26268.f),1.55f),float(n));
    }
    Move movement()const{
        return {float(down('L')-down('J')),float(down('I')-down('M')),
            float(down('O',XINPUT_GAMEPAD_RIGHT_SHOULDER)-down('U',XINPUT_GAMEPAD_LEFT_SHOULDER)),
            down(VK_RIGHT)-down(VK_LEFT)+axis(pad.sThumbRX),
            down(VK_UP)-down(VK_DOWN)+axis(pad.sThumbRY),
            float(down(VK_OEM_PERIOD)-down(VK_OEM_COMMA)),
            float(down(VK_OEM_MINUS,XINPUT_GAMEPAD_DPAD_DOWN)-down(VK_OEM_PLUS,XINPUT_GAMEPAD_DPAD_UP))};
    }
};
struct Review {
    Clip frames;
    bool playing=false;
    U from=0,to=0,pos=0;
    U length()const{return frames.back()->time-frames.front()->time;}
    void reset(){playing=false;from=pos=0;to=length();}
    void end(Capture& c){
        c.review=false;frames.clear();
        std::lock_guard lock(c.guard);
        c.request.reset();c.preview.reset();c.display.reset();
    }
    void begin(Capture& c){
        frames=c.snapshot();
        if(frames.size()<2){frames.clear();c.tell("Waiting for more frames");return;}
        reset();c.review=true;
    }
    Status update(Capture& c,const Input& in,U dt){
        if(in.pressed('R'))reset();
        if(in.pressed(VK_SPACE,XINPUT_GAMEPAD_Y)){
            playing=!playing;
            if(pos>=to||pos<from)pos=from;
        }
        if(playing){pos=std::min(to,pos+dt);if(pos>=to)playing=false;}
        int dir=in.down(VK_RIGHT,XINPUT_GAMEPAD_DPAD_RIGHT)-in.down(VK_LEFT,XINPUT_GAMEPAD_DPAD_LEFT);
        if(dir){
            playing=false;
            auto delta=std::max<U>(34,dt*(in.down(VK_SHIFT)?8:2));
            pos=dir>0?std::min(length(),pos+delta):pos-std::min(pos,delta);
        }
        if(in.pressed('I',XINPUT_GAMEPAD_LEFT_SHOULDER)&&pos+66<=to)from=pos;
        if(in.pressed('O',XINPUT_GAMEPAD_RIGHT_SHOULDER)&&pos>=from+66)to=pos;
        U start=frames.front()->time;
        if(in.pressed(VK_F12,XINPUT_GAMEPAD_X)&&!in.down(VK_MENU)){
            auto first=frames.begin()+seek(frames,start+from);
            auto last=frames.begin()+seek(frames,start+to)+1;
            c.save(Clip(first,last));
        }
        {std::lock_guard lock(c.guard);c.request=frames[seek(frames,start+pos)];}
        Status s;
        s.review=true;s.time=pos*.001f;s.length=length()*.001f;s.in=from*.001f;s.out=to*.001f;s.running=playing;
        return s;
    }
};
static void mask(Inv& inv,bool review){
    using coast::action;
    static constexpr unsigned actions[]={
        action("INPUT_LOOK_LR"),action("INPUT_LOOK_UD"),action("INPUT_VEH_LOOK_LR"),
        action("INPUT_VEH_LOOK_UD"),action("INPUT_PHONE"),action("INPUT_VEH_EXIT"),
        action("INPUT_ENTER"),action("INPUT_VEH_HANDBRAKE"),action("INPUT_VEH_CIN_CAM"),
        action("INPUT_VEH_RADIO_WHEEL"),action("INPUT_VEH_HEADLIGHT"),action("INPUT_VEH_DUCK"),
        action("INPUT_JUMP"),action("INPUT_SWITCH_SHOULDER"),action("INPUT_DUCK"),
        action("INPUT_SELECT_WEAPON"),action("INPUT_VEH_SELECT_NEXT_WEAPON"),
        action("INPUT_MELEE_ATTACK_LIGHT"),action("INPUT_MELEE_ATTACK_HEAVY")
    };
    for(auto a:actions)inv.invoke_void(PAD::DISABLE_CONTROL_ACTION,0,a,true);
    if(review)for(auto a:{action("INPUT_VEH_ACCELERATE"),action("INPUT_MOVE_LR"),action("INPUT_MOVE_UD")})
        inv.invoke_void(PAD::DISABLE_CONTROL_ACTION,0,a,true);
}
struct Editor {
    Rig rig;
    Input input;
    Review review;
    Handle subject{};
    Lens camera;
    Take take;
    U missed=0,retryAt=0,reportAt=0;
    Pose previousShot{};
    bool previousValid=false;
    U exportFrom=0,finishAt=0;
    bool verify(Inv& inv,Pose& shot,U now){
        auto p=inv.try_call<vise::Vec3>(CAMERA::GET_FINAL_RENDERED_CAM_COORD);
        auto f=inv.try_call<float>(CAMERA::GET_FINAL_RENDERED_CAM_FOV);
        bool visible=inv.call<bool>(CAMERA::IS_CAM_RENDERING,camera.handle());
        float delta=p?(point(*p)-shot.p).norm():-1;
        bool measured=p&&std::isfinite(delta)&&f&&*f>=1&&*f<=130;
        bool matched=measured?delta<.85f&&std::abs(*f-shot.fov)<3:visible;
        // On a moving subject the rendered frame can be one script tick
        // behind. Compare to both commands before declaring an override.
        if(measured&&previousValid&&visible&&(point(*p)-previousShot.p).norm()<.85f&&std::abs(*f-previousShot.fov)<3)
            matched=true;
        previousShot=shot;previousValid=true;
        if(measured){
            shot.p=point(*p);shot.fov=*f;
            if(auto r=inv.try_call<vise::Vec3>(CAMERA::GET_FINAL_RENDERED_CAM_ROT,2);r&&std::isfinite(point(*r).norm()))shot.r=point(*r);
        }
        if(now>=reportAt){
            log("Camera delta(m) "+std::to_string(delta)+" rendered "+std::to_string(visible)+" fov "+std::to_string(shot.fov));
            reportAt=now+1500;
        }
        if(matched){missed=0;return true;}
        if(!missed){missed=now;retryAt=now+350;}
        if(now>=retryAt){camera.retry();retryAt=now+600;}
        return now-missed<2200;
    }
    bool clean=false;
    bool pathRead=false;
    void persistent(bool save,Capture& c){
        try{
            auto file=folder()/L"Sequence.txt";
            if(!save){
                if(!fs::exists(file))return;
                std::ifstream f(file);
                Sequence path;
                unsigned n;
                if(!(f>>n)||n>64)throw E_FAIL;
                for(unsigned i=0;i<n;i++){
                    Pose k;float time;
                    if(!(f>>time>>k.p.x>>k.p.y>>k.p.z>>k.r.x>>k.r.y>>k.r.z>>k.fov)
                       ||!(time>=0&&time<=30))throw E_FAIL;
                    path.go(time);
                    if(!path.add(k)||path.keys.size()!=i+1)throw E_FAIL;
                }
                path.go(0);rig.seq=std::move(path);
                return;
            }
            fs::create_directories(folder());
            auto tmp=folder()/L"Sequence.tmp";
            std::ofstream f(tmp);
            f<<rig.seq.keys.size()<<"\n"<<std::setprecision(9);
            for(auto& k:rig.seq.keys){
                auto& v=k.shot;
                f<<k.time<<" "<<v.p.x<<" "<<v.p.y<<" "<<v.p.z<<" "<<v.r.x<<" "<<v.r.y<<" "<<v.r.z<<" "<<v.fov<<"\n";
            }
            f.close();
            if(!f||!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING))throw E_FAIL;
            c.tell("Sequence saved");
        }catch(...){c.tell(save?"Could not save camera sequence":"Could not load camera sequence");}
    }
    U last=0,updated=0;
    int timer=-1;
    void leave(Capture& c){
        take.stop();missed=reportAt=exportFrom=finishAt=0;previousValid=false;
        if(camera.active()){
            bool ok=camera.end();
            log(ok?"Returned to gameplay camera":"Camera release failed");
        }
        if(c.review)review.end(c);
        subject={};clean=false;
    }
    Status tick(const vise_host_api_v1* host,bool busy,Capture& c,U now){
        Inv inv(host);
        DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        bool focus=pid==GetCurrentProcessId();
        input.poll(focus,camera.active()||c.review,now);
        U elapsed=last?std::min<U>(now-last,100):0;
        last=now;
        auto dt=float(elapsed)*.001f;
        if(focus&&input.pressed('H')&&input.down(VK_SHIFT)){
            std::lock_guard lock(c.guard);
            c.widescreen=!c.widescreen.load();
            c.display.reset();c.preview.reset();
            c.notice=c.widescreen?"Clean widescreen export":"Full frame export";
            c.until=now+1800;
        }
        bool videoKey=input.pressed(VK_F12)&&!input.down(VK_MENU);
        if(focus&&videoKey&&input.down(VK_CONTROL)&&!c.review){
            c.toggle();c.tell(c.enabled?"Rolling capture on":"Rolling capture off");
        }else if(focus&&!c.review&&videoKey&&!input.down(VK_SHIFT)){
            c.save(c.snapshot());
        }
        auto ped=inv.call<Handle>(PLAYER::PLAYER_PED_ID);
        auto clock=inv.try_call<int>(MISC::GET_GAME_TIMER);
        if(clock&&*clock!=timer){timer=*clock;updated=now;}
        if(!focus||!ped.valid()||!clock||now-updated>300||inv.call<bool>(ANIMSCENE::_IS_CUTSCENE_PLAYING)
           ||inv.call<bool>(CAMERA::IS_SCREEN_FADED_OUT)){
            c.activeUntil=0;leave(c);return {};
        }
        bool inside=inv.call<bool>(PED::IS_PED_SITTING_IN_ANY_VEHICLE,ped);
        auto entity=inside?inv.call<Handle>(PED::GET_VEHICLE_PED_IS_USING,ped,false):ped;
        if(!entity.valid()){leave(c);return {};}
        auto pos=point(inv.call<vise::Vec3>(ENTITY::GET_ENTITY_COORDS,entity,true));
        auto angles=point(inv.call<vise::Vec3>(ENTITY::GET_ENTITY_ROTATION,entity,2));
        float speed=inv.try_call<float>(ENTITY::GET_ENTITY_SPEED,entity).value_or(-1);
        Target t{pos+Point{0,0,inside?.48f:1.05f},angles.z};
        vise::game::Camera game(host);
        Pose view{point(game.coords()),point(game.cam_rot_rad()),game.fov()};
        if(!std::isfinite(pos.norm())||pos.norm()>85000||!std::isfinite(angles.norm())){
            leave(c);return {};
        }
        auto model=inv.call<U>(ENTITY::GET_ENTITY_MODEL,entity);
        bool phone=inv.call<bool>(MOBILE::_IS_PED_MOBILE_PHONE_ACTIVE,ped);
        bool quit=input.pressed(VK_BACK,XINPUT_GAMEPAD_B)||busy||phone;
        bool reviewKey=videoKey&&input.down(VK_SHIFT)&&!input.down(VK_CONTROL);
        bool toggle=input.pressed(VK_F11);
        if(take.running&&(!(speed>=0&&speed<.55f)||model!=take.model||!inside||!c.enabled||c.failed))quit=true;
        if(!quit&&!toggle&&!videoKey&&!c.review&&!camera.active()&&inside&&speed>=0&&speed<.2f
           &&c.enabled&&!c.failed&&!c.saving&&view.valid()&&(view.p-pos).norm()<=90&&now>=take.search
           &&inv.call<Handle>(VEHICLE::GET_PED_IN_VEHICLE_SEAT,entity,-1)==ped
           &&inv.call<bool>(CAMERA::IS_GAMEPLAY_CAM_RENDERING)&&take.poll(now,model,t))toggle=true;
        if(c.review){
            if(quit||toggle||reviewKey||!(speed>=0&&speed<.9f)){leave(c);return {};}
            mask(inv,true);
            return review.update(c,input,elapsed);
        }
        if(camera.active()&&(quit||toggle||reviewKey||subject!=entity||!game.does_cam_exist(camera.handle()))){
            leave(c);toggle=false;
        }
        if(!quit&&reviewKey){
            if(!(speed>=0&&speed<.5f))c.tell("Stop before reviewing. F12 saves while moving.");
            else {review.begin(c);if(c.review)return review.update(c,Input{},0);}
        }
        if(!quit&&toggle&&!camera.active()){
            if(!view.valid()||(view.p-pos).norm()>90||!inv.call<bool>(CAMERA::IS_GAMEPLAY_CAM_RENDERING)){
                take.stop();c.tell("Return to normal gameplay to start Director");
            }else{
                if(camera.begin(host,vec(view.p),vec(view.r),view.fov)&&game.does_cam_exist(camera.handle())){
                    if(!pathRead){persistent(false,c);pathRead=true;}
                    rig.begin(view);subject=entity;log("Script camera active");
                }else{
                    leave(c);c.tell("Unable to start the script camera");log("Camera creation failed");
                }
            }
        }
        Status s;
        if(camera.active()){
            mask(inv,false);
            auto& seq=rig.seq;
            if(!take.running){
                if(input.tapped&XINPUT_GAMEPAD_RIGHT_THUMB)c.save(c.snapshot());
                if(input.pressed('H',XINPUT_GAMEPAD_A)&&!input.down(VK_SHIFT))clean=!clean;
                bool seekPad=input.pad.wButtons&XINPUT_GAMEPAD_LEFT_THUMB;
                int horizontal=int(bool(input.tapped&XINPUT_GAMEPAD_DPAD_RIGHT))-int(bool(input.tapped&XINPUT_GAMEPAD_DPAD_LEFT));
                int dir=input.pressed(VK_TAB)?1:seekPad?0:horizontal;
                if(dir)rig.select((rig.mode+Modes+dir)%Modes,t);
                if(input.pressed('R')&&view.valid()){rig.begin(view);clean=false;}
                if(input.pressed('P'))persistent(!input.down(VK_SHIFT),c);
                if(input.pressed('K',XINPUT_GAMEPAD_X)){
                    c.tell(seq.add(t.local(rig.pose))?"Camera key saved":"Key limit reached",1000);
                }
                if(input.pressed(VK_DELETE)){
                    if(input.down(VK_CONTROL))seq.keys.clear();
                    else seq.erase();
                    seq.playing=false;rig.path=false;rig.select(Free,t);
                }
                int seekDir=int(input.pressed(VK_OEM_6))-int(input.pressed(VK_OEM_4))+(seekPad?horizontal:0);
                if(seekDir){
                    seq.go(seq.cursor+seekDir*(input.down(VK_SHIFT)?.25f:1.f));
                    rig.path=!seq.keys.empty();
                }
                if(input.pressed(VK_SPACE,XINPUT_GAMEPAD_Y)){
                    exportFrom=finishAt=0;
                    if(input.edge[VK_SPACE]&&input.down(VK_SHIFT)&&seq.keys.size()>1){
                        if(!c.enabled||c.failed||c.saving)c.tell("Enable recording and finish the current export first");
                        else{
                            seq.go(seq.keys.front().time);
                            seq.toggle();rig.path=true;exportFrom=now;
                            c.tell("Auto export armed",1200);
                        }
                    }else if(seq.toggle())rig.path=true;
                    else c.tell("Set keys at two different times");
                }
                auto move=input.movement();
                rig.update(t,move,dt,input.down(VK_SHIFT)?12.f:input.down(VK_CONTROL)?1.f:4.f);
                if(exportFrom){
                    if(!rig.path||seq.keys.empty()||!c.enabled||c.failed||videoKey||seekDir||
                       input.pressed('K',XINPUT_GAMEPAD_X)||input.pressed('P')||
                       (input.tapped&XINPUT_GAMEPAD_RIGHT_THUMB)){
                        exportFrom=finishAt=0;
                    }else if(!seq.playing){
                        if(!finishAt)finishAt=now+250;
                        if(now>=finishAt){
                            auto clip=c.snapshot();
                            while(!clip.empty()&&clip.front()->time<exportFrom+75)clip.pop_front();
                            if(!clip.empty()&&clip.front()->time>exportFrom+350)log("Auto export starts late: rolling buffer limit");
                            exportFrom=finishAt=0;c.save(std::move(clip));
                        }
                    }
                }
            }
            auto shot=take.running?take.sample(dt):rig.pose;
            if(take.running&&take.hold>.7f){take.finish(c);leave(c);return {};}
            if(!shot.valid()||(shot.p-pos).norm()>95||!camera.update(vec(shot.p),vec(shot.r),shot.fov)){
                leave(c);c.tell("Camera released. Check distance to subject.");
            }else if(!verify(inv,shot,now)){
                log("Camera verification failed. Restoring gameplay.");
                leave(c);c.tell("Game camera override. Director released.");
            }else{
                view=shot;
                s.live=true;s.clean=clean||take.running;s.mode=rig.mode;s.path=rig.path;
                s.lens=shot.fov;s.roll=shot.r.y;s.running=seq.playing;s.time=seq.cursor;
                for(auto& k:seq.keys)s.marks.push_back(k.time);
            }
        }
        {std::lock_guard lock(c.guard);
            c.pose={model,pos.x,pos.y,pos.z,angles.x,angles.y,angles.z,speed,
                view.p.x,view.p.y,view.p.z,view.r.x,view.r.y,view.r.z,view.fov};
        }
        c.activeUntil=now+250;
        return s;
    }
};
extern "C" __declspec(dllexport) void DirectorTickV1(const vise_host_api_v1* api,bool busy)noexcept{
    static Editor ed;
    if(!api)return;
    try{
        auto& c=recorder();
        U now=clockMs();
        Status s=ed.tick(api,busy,c,now);
        lastTick=now;
        std::lock_guard lock(screenLock);screen=std::move(s);
    }catch(...){ed.leave(recorder());lastTick=0;}
}
extern "C" __declspec(dllexport) bool DirectorFrameV1(const nav::Canvas* ctx)noexcept{
    if(!ctx)return false;
    try{
        auto& c=recorder();
        U now=clockMs();
        Status s;
        if(now-lastTick.load()<500){std::lock_guard lock(screenLock);s=screen;}
        {
            std::lock_guard lock(c.guard);
            if(c.until>now)s.note=c.notice;
            if(!c.buffer.frames.empty())s.seconds=(c.buffer.frames.back()->time-c.buffer.frames.front()->time)*.001f;
        }
        s.widescreen=c.widescreen;s.record=c.enabled&&!c.failed;s.exporting=c.saving;
        draw(*ctx,s);
        return s.live||s.review;
    }catch(...){return false;}
}
using Screen=bool(*)(void*,const unsigned char*,float);
extern "C" __declspec(dllexport) void DirectorVideoV1(ID3D12Device* dev,ID3D12GraphicsCommandList* list,
    ID3D12Resource* rt,ID3D12Fence* f,U value,void* state,Screen show)noexcept{
    try{
        auto& c=recorder();
        static auto still=new photo::Still;
        still->tick(c,dev,list,rt,f,value);
        if(c.review&&clockMs()-lastTick.load()<500){
            static std::shared_ptr<Bytes> last;
            std::shared_ptr<Bytes> rgba;
            float aspect=1;
            {std::lock_guard lock(c.guard);rgba=c.preview;if(c.display)aspect=float(c.display->w)/gate(c.display->h,c.widescreen).height;}
            if(rgba&&show&&show(state,rgba==last?nullptr:rgba->data(),aspect))last=rgba;
        }else c.submit(dev,list,rt,f,value);
    }catch(...){recorder().failed=true;}
}
}
