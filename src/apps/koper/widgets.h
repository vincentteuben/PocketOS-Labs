//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - pieces of the screen
//
//  The places and pieces that the sheet and the board share, so both look and
//  work the same. All of it is drawn with PocketGUI.
//

#pragma once

// Includes
#include "view.h"

#include <string>
#include <vector>

namespace pocketos::koper {

using Color = PocketOSThemeColor;
using Size = PocketOSTextSize;

constexpr int HEADER = 72;
constexpr int TOOLBAR = 92;     // Height below a tall screen.
constexpr int SIDEBAR = 136;    // Width beside a wide screen.
constexpr int CARD = 128;
constexpr int MARGIN = 18;
constexpr int BUTTONS = 6;
constexpr int BACK_WIDTH = 112;
constexpr float TOUCH = 22;     // Pixels between a finger and what it means.
constexpr float ZOOM_STEP = 1.6f;
constexpr uint16_t WARNING = 0xD9A6;
constexpr uint32_t PRESS_MS = 160;

bool wide( PocketOSAppContext& c );

struct Button {
    int x, y, w, h;
    bool contains( int px, int py ) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// One of the six buttons beside or below the picture.
Button tool( PocketOSAppContext& c, int index );

// Shortens a text with dots until it fits.
std::string fitted( PocketOSAppContext& c, std::string value, Size size, int width );

std::string count( int number, const char* one, const char* many );

// A button on a panel has the colour of that panel, so it gets an edge.
void panel_button( PocketOSAppContext& c, const Button& b, const char* label, bool selected = false );

// The minus or plus on a button; those of the font are too small to aim at.
void draw_sign( PocketOSAppContext& c, const Button& b, bool plus );

// Three texts at the foot of (area). (taken) is the room for buttons. Without buttons a
// long text gets more lines, and the card is then higher. Returns its height.
int card( PocketOSAppContext& c, const Canvas& area, const std::string& title, const std::string& second, const std::string& third,
    uint16_t accent, int height = CARD, int taken = 0 );

} // namespace pocketos::koper
