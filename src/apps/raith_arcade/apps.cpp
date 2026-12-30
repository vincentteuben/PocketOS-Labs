// PocketOS Labs - the two original RAITH Arcade games, one shared Core.
#include "apps.h"
#include "game.h"
#include "apps/app_support.h"

namespace raith_arcade {
namespace {
struct Session {
    bool initialized = false, blocked = true;
    uint32_t last = 0, fraction = 0;
};
Session coaster, chess;

template<Session& s, void (*reset)()>
void enter(PocketOSAppContext& c) {
    if (!s.initialized) { reset(); s.initialized = true; }
    s.last = c.millis();
    s.fraction = 0;
    s.blocked = true;
    c.set_core_mode(PocketOSCoreMode::NoBrakes);
}
void leave(PocketOSAppContext& c) {
    c.set_core_mode(PocketOSCoreMode::SleepyCore);
}
template<Session& s, void (*frame)(arcade_port::Game&, unsigned)>
void update(PocketOSAppContext& c) {
    const uint32_t now = c.millis();
    const uint32_t elapsed = std::min(now - s.last, 67u);
    s.last = now;
    if (c.hidden()) { s.blocked = true; s.fraction = 0; return; }
    if (!c.service_bool("INPUT", "touching")) s.blocked = false;
    // 60 original game steps per second, independent of render frequency.
    s.fraction += elapsed * 60;
    const unsigned steps = s.fraction / 1000;
    s.fraction %= 1000;
    arcade_port::Game g(c, s.blocked);
    frame(g, steps);
    c.invalidate();
}
bool event(PocketOSAppContext&, const PocketOSEvent& e) {
    // Games handle raw touch edges; Silk keeps its global HOME navigation.
    return e.type == PocketOSEventType::Tap;
}
}
PocketOSApp doekie_app() {
    return pocketos_app::make_descriptor("DOEKIE", "Doekie Test Park - Timo edition",
        pocket_os_app_icon("FLAPPY"), enter<coaster, reset_doekie>, update<coaster, doekie_test_park>,
        leave, event, nullptr, 0, nullptr, 0, 0xdec7, true, true);
}
PocketOSApp chess_app() {
    return pocketos_app::make_descriptor("NINJACHESS", "Ninja Chess - Timo edition",
        pocket_os_app_icon("REGISTRY"), enter<chess, reset_ninja_chess>, update<chess, ninja_chess>,
        leave, event, nullptr, 0, nullptr, 0, 0xf64d, true, true);
}
}
