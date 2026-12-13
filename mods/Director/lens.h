#pragma once
#include "camera.h"
#include <vise_game.hpp>

namespace director {
struct Lens {
    vise::game::Camera api;
    int id=-1;
    bool active()const{return id>=0;}
    int handle()const{return id;}
    bool begin(const vise_host_api_v1* host,vise::Vec3 position,vise::Vec3 angles,float fov){
        api=vise::game::Camera(host);
        // Scarlett's animated camera can allocate successfully but leave the
        // vehicle chase camera on screen. Create the scripted rig with its pose.
        id=api.create_camera_with_params(0x019286A9u,position,angles,fov,true,2);
        if(id<0||!api.does_cam_exist(id)){id=-1;return false;}
        return api.set_active(id,true)&&api.render_script_cams(true,false,0,true,false,0);
    }
    bool update(vise::Vec3 position,vise::Vec3 angles,float fov)const{
        return active()&&api.set_coord(id,position,false)&&api.set_rot(id,angles,2,false)&&api.set_fov(id,fov);
    }
    bool retry()const{
        return active()&&api.set_active(id,true)&&api.render_script_cams(true,false,0,true,false,0);
    }
    bool end(){
        if(!active())return true;
        int old=id;id=-1;
        bool off=api.render_script_cams(false,false,0,true,false,0);
        return api.destroy_cam(old)&&off;
    }
};
}
