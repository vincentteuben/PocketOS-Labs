// PocketOS Labs - engine-only Intenseflow transport, one parked engine fiber.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "bridge.h"
#include <SDL3/SDL.h>
#include <emscripten.h>
#include <emscripten/fiber.h>
#include <array>
#include <cstring>

EM_JS(void, engine_exited, (int code), { Module.arcadeExit = code + 1; });

namespace {
constexpr double SliceMs = 12;
std::array<uint16_t, WOLF_WIDTH * WOLF_HEIGHT> frame{};
std::array<int16_t, 2 * 8192> sound{};
emscripten_fiber_t host_fiber, engine_fiber;
alignas(16) std::array<char, 512 * 1024> stack;
std::array<char, 64 * 1024> host_asyncify, engine_asyncify;
constexpr uint32_t keys[] = { SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_SPACE,
    SDLK_E, SDLK_RETURN, SDLK_ESCAPE, SDLK_Q, SDLK_R, SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_5, SDLK_6 };
bool ready = false, created = false, done = false, running = false;
uint16_t held = 0;
double slice_start = 0, elapsed = 0, epoch = 0;

void engine_entry(void*) {
    static char name[] = "wolf3d", game[] = "--game", wl1[] = "wl1", config[] = "--configdir", save[] = "/save";
    static char* argv[] = { name, game, wl1, config, save, nullptr };
    wolf_set_default_keys();
    wolf_engine_main(5, argv);
    done = true;
    engine_exited(0);
    for (;;) wolf_yield();
}
}

uint32_t wolf_ticks() { return uint32_t(elapsed + (running ? emscripten_get_now() - epoch : 0)); }
bool wolf_slice_used() { return emscripten_get_now() - slice_start > SliceMs; }
void wolf_yield() { emscripten_fiber_swap(&engine_fiber, &host_fiber); }
void wolf_present(const uint16_t* pixels, int stride) {
    for (int y = 0; y < WOLF_HEIGHT; ++y)
        std::memcpy(frame.data() + y * WOLF_WIDTH, pixels + y * stride, WOLF_WIDTH * 2);
    ready = true;
}

extern "C" {
[[noreturn]] void wolf_exit(int code) {
    done = true;
    engine_exited(code);
    for (;;) wolf_yield();
}
EMSCRIPTEN_KEEPALIVE void arcade_key(int key, int down) {
    if (key < 0 || key >= 16 || done) return;
    const uint16_t bit = uint16_t(1u << key);
    const bool active = down && running;
    if (bool(held & bit) == active) return;
    held ^= bit;
    wolf_push_key(keys[key], active);
}
EMSCRIPTEN_KEEPALIVE void arcade_foreground(int active) {
    if (bool(active) == running) return;
    const double now = emscripten_get_now();
    if (running) {
        elapsed += now - epoch;
        for (int i = 0; i < 16; ++i) if (held & (1u << i)) arcade_key(i, 0);
    } else epoch = now;
    running = active != 0;
}
EMSCRIPTEN_KEEPALIVE int arcade_start() {
    if (done) return 0;
    if (!created) {
        emscripten_fiber_init_from_current_context(&host_fiber, host_asyncify.data(), host_asyncify.size());
        emscripten_fiber_init(&engine_fiber, engine_entry, nullptr, stack.data(), stack.size(),
                              engine_asyncify.data(), engine_asyncify.size());
        created = true;
    }
    return 1;
}
EMSCRIPTEN_KEEPALIVE void arcade_step() {
    if (!running || !created || done) return;
    slice_start = emscripten_get_now();
    emscripten_fiber_swap(&host_fiber, &engine_fiber);
}
EMSCRIPTEN_KEEPALIVE const uint16_t* arcade_pixels() { return ready ? frame.data() : nullptr; }
EMSCRIPTEN_KEEPALIVE int arcade_done() { return done; }
EMSCRIPTEN_KEEPALIVE int arcade_mix(int count) {
    if (!running || done || count <= 0) return 0;
    return wolf_mix_audio(sound.data(), count < 8192 ? count : 8192);
}
EMSCRIPTEN_KEEPALIVE const int16_t* arcade_sound() { return sound.data(); }
}
