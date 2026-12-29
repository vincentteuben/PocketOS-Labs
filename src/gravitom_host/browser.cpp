#include "host.h"
#include "../apps/gravitom/gravitom.h"
#include <array>
#include <emscripten.h>
using namespace gravitom_host;
namespace { std::array<uint8_t,SAVE_CAPACITY> upload{}; }
extern "C" {
EMSCRIPTEN_KEEPALIVE int gravitom_start(){return start();}
EMSCRIPTEN_KEEPALIVE int gravitom_home_state(){return home_state();}
EMSCRIPTEN_KEEPALIVE int gravitom_toggle_home(){return toggle_home();}
EMSCRIPTEN_KEEPALIVE void gravitom_step(double ms){step(uint32_t(ms));}
EMSCRIPTEN_KEEPALIVE void gravitom_touch(int x,int y,int down){touch(x,y,down!=0);}
EMSCRIPTEN_KEEPALIVE void gravitom_cancel(){cancel();}
EMSCRIPTEN_KEEPALIVE void gravitom_axes(float x,float y,float lx,float ly){axes(x,y,lx,ly);}
EMSCRIPTEN_KEEPALIVE void gravitom_press(unsigned k){press(Key(k));}
EMSCRIPTEN_KEEPALIVE int gravitom_replaying(){return gravitom::is_replay();}
EMSCRIPTEN_KEEPALIVE int gravitom_replay_score(){return gravitom::replay_score();}
EMSCRIPTEN_KEEPALIVE unsigned gravitom_record_celebrations(){return gravitom::record_celebrations();}
EMSCRIPTEN_KEEPALIVE const uint16_t* gravitom_pixels(){return pixels();}
EMSCRIPTEN_KEEPALIVE unsigned gravitom_frames(){return frames();}
EMSCRIPTEN_KEEPALIVE const int16_t* gravitom_pcm(){return pull();}
EMSCRIPTEN_KEEPALIVE int gravitom_ready(){return ready();}
EMSCRIPTEN_KEEPALIVE uint8_t* gravitom_save_buffer(){return upload.data();}
EMSCRIPTEN_KEEPALIVE int gravitom_save_load(size_t size){return size<=upload.size()&&load_save(upload.data(),size);}
EMSCRIPTEN_KEEPALIVE const uint8_t* gravitom_save_data(){return save_data();}
EMSCRIPTEN_KEEPALIVE size_t gravitom_save_size(){return save_size();}
EMSCRIPTEN_KEEPALIVE unsigned gravitom_save_revision(){return save_revision();}
EMSCRIPTEN_KEEPALIVE int gravitom_mode(){return gravitom::mode();}
EMSCRIPTEN_KEEPALIVE int gravitom_score(){return gravitom::robot().score;}
EMSCRIPTEN_KEEPALIVE int gravitom_best(){return gravitom::high_score();}
EMSCRIPTEN_KEEPALIVE int gravitom_hits(){return gravitom::robot().hits;}
EMSCRIPTEN_KEEPALIVE int gravitom_stair_hits(){return gravitom::robot().stair_hits;}
EMSCRIPTEN_KEEPALIVE int gravitom_stair_steps(){return gravitom::robot().stair_steps;}
EMSCRIPTEN_KEEPALIVE int gravitom_stair_breaks(){return gravitom::robot().stair_breaks;}
EMSCRIPTEN_KEEPALIVE int gravitom_ground_score(){return gravitom::robot().ground_score;}
EMSCRIPTEN_KEEPALIVE int gravitom_ticks(){return gravitom::robot().ticks;}
EMSCRIPTEN_KEEPALIVE float gravitom_camera(){return gravitom::camera();}
EMSCRIPTEN_KEEPALIVE float gravitom_result_camera(){return gravitom::result_camera();}
EMSCRIPTEN_KEEPALIVE float gravitom_camera_focus_error(){return gravitom::camera_focus_error();}
EMSCRIPTEN_KEEPALIVE float gravitom_overview_yaw(){return gravitom::overview_yaw();}
EMSCRIPTEN_KEEPALIVE float gravitom_overview_tilt(){return gravitom::overview_tilt();}
EMSCRIPTEN_KEEPALIVE int gravitom_aim_phase(){return gravitom::aim_phase();}
EMSCRIPTEN_KEEPALIVE int gravitom_target(){return gravitom::selected_target();}
EMSCRIPTEN_KEEPALIVE int gravitom_flips(){return gravitom::robot().flips;}
EMSCRIPTEN_KEEPALIVE float gravitom_yaw(){return gravitom::direction_yaw();}
EMSCRIPTEN_KEEPALIVE float gravitom_pitch(){return gravitom::direction_pitch();}
EMSCRIPTEN_KEEPALIVE int gravitom_force(){return gravitom::launch_force();}
}
