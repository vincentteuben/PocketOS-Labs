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
constexpr int TOOLBAR = 92;     // Height below a tall screen, for one row of buttons.
constexpr int TOOLBAR_ROW = 74; // For each row more.
constexpr int SIDEBAR = 136;    // Width beside a wide screen.
constexpr int CARD = 128;
constexpr int MARGIN = 18;
constexpr int ONE_ROW = 6;      // More buttons than this stand in two rows below a tall screen.
constexpr int CARD_BUTTONS = 76; // Extra height for the buttons on a tall screen.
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

// One of the buttons beside or below the picture, and how much of the height they take.
Button tool( PocketOSAppContext& c, int index, int total );
int toolbar( PocketOSAppContext& c, int total );

// A message that stays until the next tap.
struct Notice {
    std::string title;
    std::string second;
    std::string third;
    bool warning = false;
};

// Save, Undo and Redo at the right of the header. They keep their places, so a second
// tap never lands on another button.
struct Changes {
    bool undo = false, redo = false, unsaved = false, saving = false;
    bool any() const { return undo || redo || unsaved; }
    int width() const { return any() ? ( redo ? 3 : 2 ) * ( BACK_WIDTH + 10 ) - 10 : 0; }
};
enum class Press : uint8_t { None, Save, Undo, Redo };
void draw_changes( PocketOSAppContext& c, const Changes& changes );
Press changes_at( PocketOSAppContext& c, const Changes& changes, int x ); // Of a tap in the header.

// Shortens a text with dots until it fits.
std::string fitted( PocketOSAppContext& c, std::string value, Size size, int width );

// Breaks a text at its spaces. What does not fit in (most) lines ends with dots.
std::vector<std::string> wrapped( PocketOSAppContext& c, std::string text, int width, size_t most );

std::string count( int number, const char* one, const char* many );

// A button on a panel has the colour of that panel, so it gets an edge.
void panel_button( PocketOSAppContext& c, const Button& b, const char* label, bool selected = false );

// The minus or plus on a button; those of the font are too small to aim at.
void draw_sign( PocketOSAppContext& c, const Button& b, bool plus );

// Three texts at the foot of (area). (taken) is the room for buttons. A long
// text gets more lines, and the card is then higher. Returns its height.
int card( PocketOSAppContext& c, const Canvas& area, const std::string& title, const std::string& second, const std::string& third,
    uint16_t accent, int height = CARD, int taken = 0 );

// The same with buttons: beside the texts on a wide screen, below them on a tall one.
// (at_least) is their width on a wide screen.
int card_with_buttons( PocketOSAppContext& c, const Canvas& area, const std::string& title, const std::string& second, const std::string& third,
    const std::vector<const char*>& labels, int at_least );
Button card_button( PocketOSAppContext& c, const Canvas& area, int index, int total, int at_least );

} // namespace pocketos::koper
