//
//  PocketOS Labs - YUANA - all drawings
//
//  Everything is painted by this code, so there are no picture files. Our own
//  figures: the iguana Yuana, the animals and plants of Aruba.
//

#pragma once

// Includes
#include "game.h"
#include "paint.h"

namespace yuana {

constexpr int CARD_W = 128, CARD_H = 104; // A level on the map.

constexpr int RUN_FRAMES = 8;
constexpr int SWAY_FRAMES = 4;

struct Backdrop {
    std::vector<uint16_t> sky; // The size of the screen.
    Picture far, near; // Repeat sideways.
    int far_y = 0, near_y = 0;
};

// Yuana in one size.
struct Figure {
    Picture stand[SWAY_FRAMES], blink, run[RUN_FRAMES], jump, fall, ouch, cheer[2], lick;
};

// All that belongs to one theme.
struct World {
    int theme = -1; // Nothing is painted yet.
    Picture ground[2][2][2][3]; // Open above, left, right; three kinds of stones.
    Picture block[2], cracked, burrow, stone, sharp[2], goal, wind[4], deep;
    Picture palm, divi, cactus, rock, hut;
    Backdrop back;
};

struct Art {
    float scale = 1;

    Figure yuana[5]; // One for each Power, and then the two that duck.
    Picture portrait, tongue, tongue_end;
    Picture crab[4], snake[4], pelican[4], bat[4], king[4], dizzy_king[2];
    Picture papaya, fruit, gold, no_gold, small_flower, no_small_flower, small_gold, no_small_gold;
    Picture mango, flower, no_flower, heart, no_heart, star, puff, petal, crumb;
    Picture parasol[2], flag[2], raised_flag[2], plank, loose, boat, lift;
    Picture logo, card[THEMES], card_frame;
    Picture button_left, button_right, button_jump, button_pause, button_tongue, button_down;

    World world[2]; // The level, and the secret room.
};

// Paints what does not change with the level.
void paint_figures( Art& art, float scale );
// The name of the game and a card for each theme.
void paint_cards( Art& art );
// Paints the world of a theme for a screen of w * h pixels.
void paint_world( World& world, float scale, Theme theme, int w, int h );

} // namespace yuana
