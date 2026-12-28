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

constexpr int CARD_W = 196, CARD_H = 196, SMALL_CARD = 146;

constexpr int RUN_FRAMES = 8;
constexpr int SWAY_FRAMES = 4;

struct Backdrop {
    std::vector<uint16_t> sky; // The size of the screen.
    Picture far, near; // Repeat sideways.
    int far_y = 0, near_y = 0;
};

struct Art {
    float scale = 1;

    Picture stand[SWAY_FRAMES], blink, run[RUN_FRAMES], jump, fall, ouch, cheer[2], big;
    Picture crab[4], snake[4], pelican[4], bat[4];
    Picture mango, flower, no_flower, heart, no_heart, star, puff, petal;
    Picture parasol[2], flag[2], raised_flag[2], plank, loose, boat, lift;
    Picture logo, card[4], small_card[4], card_frame, small_card_frame;
    Picture button_left, button_right, button_jump, button_pause;

    // These belong to the theme of a level.
    Theme theme = Theme::Beach;
    Picture ground[2][2][2][3]; // Open above, left, right; three kinds of stones.
    Picture block[2], sharp[2], goal, wind[4], deep;
    Picture palm, divi, cactus, rock, hut;
    Backdrop back;
};

// Paints what does not change with the level.
void paint_figures( Art& art, float scale );
// The name of the game and a card for each level.
void paint_cards( Art& art );
// Paints the world of a theme for a screen of w * h pixels.
void paint_world( Art& art, Theme theme, int w, int h );

} // namespace yuana
