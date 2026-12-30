#pragma once
// RAITH Arcade's 800x480 drawing/input surface mapped directly to the
// existing PocketOS Core framebuffer. No RAITH runtime, SDL or second buffer.
#include "pocketos/app.h"
#include <algorithm>
#include <cstdint>

namespace arcade_port {
using Color = uint32_t;
constexpr Color White = 0xffffffffu, Black = 0x000000ffu;
constexpr int WIDTH = 800, HEIGHT = 480;

struct Touch {
    struct Contact { int x, y; };
    Contact point{};
    bool down = false;
    unsigned get(Contact* out, unsigned count) const {
        if (!down || !out || !count) return 0;
        out[0] = point;
        return 1;
    }
};

class Game {
    PocketOSAppContext& c;
    int w, h, ox, oy;
    Touch input;
    static uint16_t rgb(Color color) {
        return uint16_t(((color >> 16) & 0xf800) | ((color >> 13) & 0x07e0) | ((color >> 11) & 0x001f));
    }
    int sx(int x) const { return x * w / WIDTH; }
    int sy(int y) const { return y * h / HEIGHT; }
public:
    Game(PocketOSAppContext& context, bool blocked) : c(context) {
        w = std::min(int(c.width()), int(c.height()) * WIDTH / HEIGHT);
        h = w * HEIGHT / WIDTH;
        ox = (c.width() - w) / 2;
        oy = (c.height() - h) / 2;
        int x = c.service_int("INPUT", "x") - ox, y = c.service_int("INPUT", "y") - oy;
        input.down = !blocked && c.service_bool("INPUT", "touching");
        input.point = x >= 0 && y >= 0 && x < w && y < h
            ? Touch::Contact{x * WIDTH / std::max(1, w), y * HEIGHT / std::max(1, h)}
            : Touch::Contact{-1000, -1000};
    }
    const Touch& touch() const { return input; }
    void clear(Color color) {
        c.clear(0);
        c.fill_rect(ox, oy, w, h, 0, rgb(color));
    }
    void rect(int x, int y, int width, int height, Color color) {
        int x0 = std::clamp(x, 0, WIDTH), y0 = std::clamp(y, 0, HEIGHT);
        int x1 = std::clamp(x + width, 0, WIDTH), y1 = std::clamp(y + height, 0, HEIGHT);
        if (x1 <= x0 || y1 <= y0) return;
        c.fill_rect(ox + sx(x0), oy + sy(y0), sx(x1) - sx(x0), sy(y1) - sy(y0), 0, rgb(color));
    }
    int text_width(const char* value, int size) const {
        const int px = c.text_width_at_height(value, PocketOSTextSize::Normal, std::max(1, sy(size)));
        return (px * WIDTH + w / 2) / std::max(1, w);
    }
    void text(int x, int baseline, const char* value, int size, Color color) {
        c.text_at_height(ox + sx(x), oy + sy(baseline - size), PocketOSTextSize::Normal,
            std::max(1, sy(size)), rgb(color), value);
    }
};
}

void reset_doekie();
void doekie_test_park(arcade_port::Game&, unsigned steps);
int doekie_mode();
int doekie_stars();
int doekie_piece(int slot);
void reset_ninja_chess();
void ninja_chess(arcade_port::Game&, unsigned steps);
int ninja_piece(int square);
int ninja_turn();
int ninja_result();
