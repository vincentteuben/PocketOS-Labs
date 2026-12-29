// PocketOS Labs - engine-only Doomgeneric transport.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "doomgeneric.h"
#include "doomkeys.h"
#include <emscripten.h>
#include <array>
#include <cstdint>

namespace {
constexpr unsigned Width = 320, Height = 200;
std::array<uint16_t, Width * Height> frame{};
bool created = false, ready = false, running = false;
uint16_t requested = 0, delivered = 0;
double elapsed = 0, epoch = 0;
constexpr unsigned char keys[] = {
    KEY_UPARROW, KEY_DOWNARROW, KEY_LEFTARROW, KEY_RIGHTARROW,
    KEY_FIRE, KEY_USE, KEY_ENTER, KEY_ESCAPE, KEY_STRAFE_L, KEY_STRAFE_R,
    '1', '2', '3', '4', '5', '6'
};
}

extern "C" {
void DG_Init() {}
void DG_DrawFrame() {
    if (!DG_ScreenBuffer) return;
    for (size_t i = 0; i < frame.size(); ++i) {
        const uint32_t p = DG_ScreenBuffer[i];
        frame[i] = uint16_t(((p >> 8) & 0xf800) | ((p >> 5) & 0x07e0) | ((p >> 3) & 31));
    }
    ready = true;
}
void DG_SleepMs(uint32_t ms) { emscripten_sleep(ms ? ms : 1); }
uint32_t DG_GetTicksMs() { return uint32_t(elapsed + (running ? emscripten_get_now() - epoch : 0)); }
int DG_GetKey(int* pressed, unsigned char* key) {
    const uint16_t changed = requested ^ delivered;
    for (unsigned i = 0; i < 16; ++i) {
        const uint16_t bit = uint16_t(1u << i);
        if (!(changed & bit)) continue;
        delivered ^= bit;
        *pressed = !!(delivered & bit);
        *key = keys[i];
        return 1;
    }
    return 0;
}
void DG_SetWindowTitle(const char*) {}

EMSCRIPTEN_KEEPALIVE void arcade_foreground(int active) {
    if (bool(active) == running) return;
    const double now = emscripten_get_now();
    if (running) { elapsed += now - epoch; requested = 0; }
    else epoch = now;
    running = active != 0;
}
EMSCRIPTEN_KEEPALIVE void arcade_key(int key, int down) {
    if (key < 0 || key >= 16) return;
    const uint16_t bit = uint16_t(1u << key);
    if (down && running) requested |= bit;
    else requested &= uint16_t(~bit);
}
EMSCRIPTEN_KEEPALIVE int arcade_start() {
    if (created) return 1;
    static char name[] = "doomlab", iwad[] = "-iwad", wad[] = "/game.wad";
    static char config[] = "-config", devnull[] = "/dev/null";
    static char* argv[] = { name, iwad, wad, config, devnull, nullptr };
    doomgeneric_Create(5, argv);
    created = true;
    return 1;
}
EMSCRIPTEN_KEEPALIVE void arcade_step() { if (running && created) doomgeneric_Tick(); }
EMSCRIPTEN_KEEPALIVE const uint16_t* arcade_pixels() { return ready ? frame.data() : nullptr; }
EMSCRIPTEN_KEEPALIVE int arcade_done() { return 0; }
}
