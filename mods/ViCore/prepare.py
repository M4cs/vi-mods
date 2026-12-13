"""Build a shared story-mode HUD host from the pinned MIT VISE library.
Only register our own tick, use the VISE DX12 HUD pass and the script scheduler.
No general plugin loader, game UI edits, trainer, file or save hooks.
"""
import sys,json,re,hashlib
from pathlib import Path
out=Path(sys.argv[1])
v=Path(__file__).resolve().parents[2]/'third_party/vise'
def read(p): return (v/p).read_text(encoding='utf-8')
runtime=read('core/src/core_dll.cpp')
if hashlib.sha256(runtime.encode()).hexdigest()!='5d18cc79c98e7ddf99fdda3b104f9e7a6a06ac02c076d8b10613d024e882ff8a':
    raise RuntimeError('Use the supplied VISE sources. Review the host adapter before changing revisions.')
lines=runtime.splitlines(True)
def part(start,end):
    return ''.join(lines[start-1:end])
assert 'DllMain' in part(4655,4655) and 'Core core(' in part(4143,4143)
profile=json.loads(read('profiles/1.0.2.1.json'))
profile['hooks']={k:profile['hooks'][k] for k in ['script_tick','script_context']}
wanted=set("""CREATE_CAMERA CREATE_CAMERA_WITH_PARAMS DOES_CAM_EXIST SET_CAM_COORD SET_CAM_ROT SET_CAM_FOV SET_CAM_ACTIVE RENDER_SCRIPT_CAMS DESTROY_CAM
GET_GAMEPLAY_CAM_COORD GET_GAMEPLAY_CAM_FOV IS_GAMEPLAY_CAM_RENDERING GET_ENTITY_ROTATION IS_CAM_RENDERING
IS_SCREEN_FADED_OUT GET_FINAL_RENDERED_CAM_COORD GET_FINAL_RENDERED_CAM_ROT GET_FINAL_RENDERED_CAM_FOV
ACTIVATE_PHYSICS GET_GAME_TIMER DISABLE_CONTROL_ACTION PLAYER_PED_ID IS_PED_SITTING_IN_ANY_VEHICLE IS_PED_ON_FOOT GET_VEHICLE_PED_IS_USING
GET_PED_IN_VEHICLE_SEAT GET_ENTITY_MODEL GET_ENTITY_SPEED GET_ENTITY_SPEED_VECTOR
GET_VEHICLE_ENVEFF_SCALE GET_VEHICLE_ENGINE_HEALTH _GET_VEHICLE_PETROL_CAPACITY_AND_LEVEL
_IS_VEHICLE_ANY_TYRE_BURST IS_VEHICLE_IN_BURNOUT IS_PED_RUNNING_MOBILE_PHONE_TASK
_IS_PED_MOBILE_PHONE_ACTIVE _GET_PLAYER_MOBILE_PHONE_MODE _IS_UI_MESSAGE_QUEUE_EMPTY IS_THIS_MODEL_A_BIKE IS_THIS_MODEL_A_CAR
IS_THIS_MODEL_A_QUADBIKE _IS_CUTSCENE_PLAYING IS_VEHICLE_ON_ALL_WHEELS
_GET_NUM_AVAILABLE_VEHICLE_GEARS IS_VEHICLE_TYRE_BURST
IS_WAYPOINT_ACTIVE _GET_WAYPOINT_COORDS _GET_POINTS_COUNT_OF_ROUTE_IN_GPS_SLOT
_GET_POINT_OF_ROUTE_IN_GPS_SLOT _HAS_ROUTE_IN_GPS_SLOT _GET_RENDER_ROUTE_IN_GPS_SLOT
GET_GAMEPLAY_CAM_ROT _IS_IN_FULL_FIRST_PERSON_MODE GET_ENTITY_COORDS
_GET_CURRENT_MOD_ITEM_IN_SLOT_ON_VEHICLE _GET_PURCHASABLE_PAINT_RGB""".split())
db=json.loads(read('profiles/natives.1.0.2.1.json'))
db['natives']=[n for n in db['natives'] if n['name'].split('::')[-1] in wanted]
assert len(db['natives'])==len(wanted), wanted-{n['name'].split('::')[-1] for n in db['natives']}
data='constexpr char profileJSON[]=R"json('+json.dumps(profile)+')json";\nconstexpr char nativeJSON[]=R"json('+json.dumps(db)+')json";\n'
(out/'profile.h').write_text(data)
src=part(1,74)+'''
#include "profile.h"
namespace coast {
    void draw();
    void configure(HMODULE module, uint64_t base);
    vise_status_t VISE_CALL start(const vise_host_api_v1*,vise_plugin_info_v1*);
}
'''+part(75,2744)+'''
        vise::core::CoreConfig config{};
        config.enable_luau_watch=false;
'''+part(2762,2937)+'''
        ProfileCatalog catalog{};
        auto profile=vise::core::parse_profile_json(profileJSON);
        auto natives=vise::core::parse_native_map_json(nativeJSON);
        if(profile.error==vise::core::ProfileError::none && natives.error==vise::core::NativeMapError::none){
            catalog.profiles.push_back(std::move(profile.profile));
            catalog.native_maps.push_back(std::move(natives));
        } else log(VISE_LOG_ERROR,"Invalid embedded game profile");
        return catalog;
    }
'''+part(3021,3084)+part(3149,3217)+part(3237,3382)+'''
            }
'''+part(4143,4165)+'''
            coast::configure(g_core_module,matched_base);
            vise::offline::Core::Plugin dash(core);
            if(dash.start(&coast::start)!=VISE_OK){
                log(VISE_LOG_ERROR,"Failed to start ViCore");
                return;
            }
            vise::core::Dx12ImGuiOverlay overlay{};
            vise::core::Dx12ImGuiOverlay::Config cfg{};
            cfg.enable_f2_toggle=false;
            cfg.use_default_window=false;
            overlay.set_hud_fn(&coast::draw);
            if(FAILED(overlay.install_auto_hook(cfg))){
                log(VISE_LOG_ERROR,"DX12 overlay unavailable");
                return;
            }
            overlay.set_toggle_keys(0,0);
            overlay.set_status_toggle_key(0);
            overlay.set_visible(false);
            overlay.set_status_visible(false);
            log(VISE_LOG_INFO,"ViCore DX12 HUD installed");
'''+part(4359,4447).replace('&ped_spawn_state','nullptr').replace('text_labels_offered ? &text_labels_state : nullptr','nullptr').replace('using worker tick loop','telemetry disabled')+'''
            uint64_t total_ticks=0;
            if(using_script_thread_hook){
                g_state.store(VISE_CORE_ACTIVE,std::memory_order_release);
                std::unique_lock<std::mutex> lock(wait_mutex_);
                wait_cv_.wait(lock,[this](){return stop_requested_;});
                lock.unlock();
'''+part(4521,4533)+'''
            overlay.uninstall();
            dash.stop();
            core.set_native_registry(nullptr);
'''+part(4583,4654)+'''
static DWORD WINAPI boot_coast(void*){
    wchar_t file[MAX_PATH]{};
    if (!GetModuleFileNameW(nullptr,file,MAX_PATH)) return 0;
    const auto name=wcsrchr(file,L'\\\\');
    if(!name || _wcsicmp(name+1,L"vodka.exe")) return 0;
    if(GetModuleHandleW(L"vise_core.dll") || GetModuleHandleW(L"ViceHook.dll")){
        OutputDebugStringW(L"ViCore: another script host is loaded, skipping");
        return 0;
    }
    // Older Coastline hosted its own DX12 pass.
    Sleep(1300);
    if(auto mod=GetModuleHandleW(L"Coastline.dll");mod&&GetProcAddress(mod,"CoastlineFrameHostV1"))return 0;
    vise_core_bootstrap(nullptr);
    return 0;
}
'''+part(4655,4660)+'''
        if (HANDLE t=CreateThread(nullptr,0,&boot_coast,nullptr,0,nullptr)) CloseHandle(t);
'''+part(4661,len(lines))
src=src.replace('L"vise.log"','L"ViCore.log"').replace('vise::core::game_ui_game_thread_tick(g_game_ui);','')
(out/'runtime.cpp').write_text(src,encoding='utf8')
ov=read('core/src/dx12_imgui_overlay.cpp')
ov='namespace coast { void fonts(); }\n'+ov.replace('apply_vise_dark_theme();','apply_vise_dark_theme();\n        coast::fonts();')
assert ov.count("        draw_overlay_ui();")==1
ov=ov.replace('namespace vise::core {', '#include "frame_host.h"\nnamespace vise::core {',1)
ov=ov.replace('        draw_overlay_ui();','''        coast::banner::sampleCorner(device_.Get(),command_list_.Get(),back_buffer,
            fence_.Get(),next_fence_value_.load(std::memory_order_acquire)+1u);
        director_host::video(this,device_.Get(),command_list_.Get(),back_buffer,
            fence_.Get(),next_fence_value_.load(std::memory_order_acquire)+1u,
            io.DisplaySize.x,io.DisplaySize.y);
        draw_overlay_ui();
        if(!director_host::exclusive) scooter_host::frame(this,device_.Get(),command_list_.Get(),back_buffer,
            fence_.Get(),next_fence_value_.load(std::memory_order_acquire)+1u,
            io.DisplaySize.x,io.DisplaySize.y);''')
(out/'frame_host.h').write_bytes(Path(__file__).with_name('frame_host.h').read_bytes())
(out/'overlay.cpp').write_text(ov,encoding='utf8')
entries=re.findall(r'\{"([^"]+)", "([^"]+)", "veh_cat_([^"]+)", (0x[0-9A-F]+ULL),',read('plugins/vise-menu/src/vehicle_catalog.hpp'))
assert len(entries)==329, len(entries)
(out/'models.inc').write_text(''.join('{'+h+', "'+m+'", "'+cat+'"},\n' for m,name,cat,h in entries))


