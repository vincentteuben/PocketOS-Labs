//
//  HEKTA - Labs RAITH-style RGB565 device
//
// Includes
#include "host.h"
#include "../apps/hekta/hekta.h"
#include "apps/launcher/runtime.h"
#include "pocketos/pocket_os.h"
#include <algorithm>
#include <cstring>
#include <deque>
#include <memory>
#include <vector>

namespace {
using namespace hekta_host;

std::vector<uint16_t> framebuffer, presented;
std::unique_ptr<PocketOS> os;
uint32_t now_ms=0, frame_count=0, until=0;
struct Finger { int x,y; bool down; };
Finger finger{};
std::deque<Finger> fingers;
std::deque<uint16_t> keys;
uint32_t finger_since=0;
bool hardware=false, focus=false;

bool platform_init( void*, PocketOSPlatformState* state ) {
    state->video_ready=true;
    state->touch_ready=true;
    state->buttons_ready=true;
    return true;
}

void platform_update( void*, PocketOSPlatformState* state ) {
    if ( !fingers.empty() && ( fingers.front().down==finger.down || now_ms-finger_since>=30 ) ) {
        if ( fingers.front().down!=finger.down ) finger_since=now_ms;
        finger=fingers.front();
        fingers.pop_front();
    }
    focus=state->field_text_focus;
    state->hardware_keyboard=hardware;
    if ( !focus ) keys.clear();
    while ( !keys.empty() && state->enqueue_text_key(keys.front()) ) keys.pop_front();
    state->touching=finger.down;
    state->touch_x=uint16_t(finger.x);
    state->touch_y=uint16_t(finger.y);
}

uint16_t* video_buffer( void*, size_t* capacity ) {
    *capacity=framebuffer.size();
    return framebuffer.data();
}

void video_blit( void*, int x, int y, int w, int h, const uint16_t* data, int stride ) {
    if ( x<0 || y<0 || w<1 || h<1 || x+w>WIDTH || y+h>HEIGHT ) return;
    for ( int row=0; row<h; ++row )
        std::memcpy(presented.data()+size_t(y+row)*WIDTH+x,data+row*stride,size_t(w)*2);
    ++frame_count;
}

void wake() { until=std::max(until,now_ms+1200); }
} // namespace


PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp apps[]={pocket_os_launcher_app(),pocket_os_hekta_app()};
    count=sizeof(apps)/sizeof(apps[0]);
    return apps;
}
PocketOSPlatform pocket_os_platform_default() { return {}; }
PocketOSPlatform pocket_os_platform_null() { return {}; }

namespace hekta_host {
bool start() {
    if ( os ) return false;
    framebuffer.assign(size_t(WIDTH)*HEIGHT,0);
    presented=framebuffer;

    PocketOSPlatform platform{};
    platform.video_width=WIDTH;
    platform.video_height=HEIGHT;
    platform.video_format=PocketOSPixelFormat::RGB565;
    platform.init=platform_init;
    platform.update=platform_update;
    platform.millis=[](void*){return now_ms;};
    platform.micros=[](void*){return now_ms*1000;};
    platform.video_framebuffer=video_buffer;
    platform.video_blit_rgb565=video_blit;
    os=std::make_unique<PocketOS>(platform);
    if (!os->init()) return false;
    os->set_target_fps(30);
    until=7000;
    return true;
}

void step( uint32_t now ) {
    now_ms=now;
    if (focus) wake();
    if (!os || now>=until) return;
    // Core owns scheduling and Shell state. Quiet screen is not repainted.
    os->invalidate();
    os->loop();
}

void touch( int x, int y, bool down ) {
    Finger next{std::clamp(x,0,WIDTH-1),std::clamp(y,0,HEIGHT-1),down};
    if (!fingers.empty() && fingers.back().down==down) fingers.back()=next;
    else if (fingers.size()<128) fingers.push_back(next);
    wake();
}

void key( uint16_t code ) { if (keys.size()<128) keys.push_back(code); wake(); }
void keyboard( bool available ) { hardware=available; wake(); }
void refresh() { wake(); }
const uint16_t* pixels() { return presented.data(); }
uint32_t frames() { return frame_count; }
bool editing() { return focus; }
} // namespace hekta_host
