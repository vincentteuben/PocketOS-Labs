//
//  HEKTA - WASM host ABI (file chooser and physical screen only)
//

// Includes
#include "host.h"
#include "../apps/hekta/hekta.h"
#include "../apps/hekta/studio.h"
#include <emscripten.h>

extern "C" {
EMSCRIPTEN_KEEPALIVE int hekta_falcon(){return hekta::studio::viewing_falcon();}
EMSCRIPTEN_KEEPALIVE void hekta_zoom(float ratio){hekta::studio::falcon_zoom(ratio);hekta_host::refresh();}
EMSCRIPTEN_KEEPALIVE int hekta_start() { return hekta_host::start(); }
EMSCRIPTEN_KEEPALIVE void hekta_step( unsigned ms ) { hekta_host::step(ms); }
EMSCRIPTEN_KEEPALIVE void hekta_touch( int x,int y,int down ) { hekta_host::touch(x,y,down!=0); }
EMSCRIPTEN_KEEPALIVE void hekta_key( unsigned code ) { hekta_host::key(uint16_t(code)); }
EMSCRIPTEN_KEEPALIVE void hekta_keyboard( int on ) { hekta_host::keyboard(on!=0); }
EMSCRIPTEN_KEEPALIVE int hekta_editing() { return hekta_host::editing(); }
EMSCRIPTEN_KEEPALIVE const uint16_t* hekta_pixels() { return hekta_host::pixels(); }
EMSCRIPTEN_KEEPALIVE unsigned hekta_frames() { return hekta_host::frames(); }

EMSCRIPTEN_KEEPALIVE int hekta_take_open() { return hekta::take_open(); }
EMSCRIPTEN_KEEPALIVE int hekta_take_save() { return hekta::take_save(); }
EMSCRIPTEN_KEEPALIVE int hekta_import( const char* data, int bytes ) {
    const bool ok=data&&bytes>=0&&size_t(bytes)<=hekta::cad::MAX_FILE&&hekta::import_document(std::string(data,size_t(bytes)));
    if (ok) hekta_host::refresh();
    return ok;
}
EMSCRIPTEN_KEEPALIVE const char* hekta_export() {
    static std::string text;
    text=hekta::export_document();
    return text.c_str();
}
EMSCRIPTEN_KEEPALIVE void hekta_saved() { hekta::saved(); hekta_host::refresh(); }
EMSCRIPTEN_KEEPALIVE int hekta_studio() { return hekta::studio::active(); }
EMSCRIPTEN_KEEPALIVE int hekta_sketches() { return int(hekta::studio::document().sketches.size()); }
EMSCRIPTEN_KEEPALIVE int hekta_bodies() { return int(hekta::studio::document().bodies.size()); }
EMSCRIPTEN_KEEPALIVE int hekta_studio_mode() { return hekta::studio::mode(); }
EMSCRIPTEN_KEEPALIVE int hekta_studio_selected() { return hekta::studio::selected(); }
EMSCRIPTEN_KEEPALIVE int hekta_studio_triangles() { return int(hekta::studio::triangles()); }
EMSCRIPTEN_KEEPALIVE int hekta_studio_finish() {
    const auto& d=hekta::studio::document();int n=hekta::studio::selected();
    return hekta::studio::mode()==1&&n>=0&&size_t(n)<d.bodies.size()?d.bodies[n].finish:-1;
}
EMSCRIPTEN_KEEPALIVE int hekta_studio_material() {
    const auto& d=hekta::studio::document();int n=hekta::studio::selected();
    return hekta::studio::mode()==1&&n>=0&&size_t(n)<d.bodies.size()?d.bodies[n].material:-1;
}
EMSCRIPTEN_KEEPALIVE int hekta_stage() { return hekta::stage(); }
EMSCRIPTEN_KEEPALIVE int hekta_texture_resolution() { return hekta::texture_resolution(); }
EMSCRIPTEN_KEEPALIVE int hekta_selection() { return hekta::selection(); }
EMSCRIPTEN_KEEPALIVE float hekta_orbit_pitch() { return hekta::orbit_pitch(); }
EMSCRIPTEN_KEEPALIVE float hekta_orbit_yaw() { return hekta::orbit_yaw(); }
EMSCRIPTEN_KEEPALIVE float hekta_side() { return hekta::document().width; }
EMSCRIPTEN_KEEPALIVE float hekta_depth() { return hekta::document().d(); }
EMSCRIPTEN_KEEPALIVE int hekta_material() { return hekta::document().material; }
}
