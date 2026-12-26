//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - neat drawing
//
//  Two services for a tidy sheet:
//
//  - tidy_texts() moves the name or value of a part a little when it would
//    stand on a line or on another text. Only the picture changes, never the
//    file.
//  - check() reports what is wrong in the drawing itself: colliding lines,
//    lines through a part and lines that leave a pin the wrong way.
//

#pragma once

// Includes
#include "schematic.h"

namespace pocketos::koper {

// Longest shift of a text, in millimetres: two steps of the KiCad grid.
constexpr float MAX_TEXT_SHIFT = 5.08f;

struct TidyResult {
    int moved = 0;
    int unsolved = 0; // Still collides, because there is no free place nearby.
    bool complete = true;
};

TidyResult tidy_texts( Schematic& schematic );


enum class Problem : uint8_t {
    LinesOverlap,   // Two wires run on top of each other.
    LineThroughPart, // A wire crosses the drawing of a part.
    PartsOverlap,   // Two parts stand on top of each other.
    WrongTakeOff,   // A wire leaves a pin backwards, over the pin itself.
    NearMiss,       // A wire ends just beside a pin and does not connect.
    TextClash       // A text stands on a line or on another text.
};

struct Finding {
    Problem problem;
    Point place;
    std::string detail;
};

const char* describe( Problem problem );
struct CheckResult {
    std::vector<Finding> findings;
    bool complete = true; // False when the drawing was too large to finish.
};

CheckResult check( const Schematic& schematic );

} // namespace pocketos::koper
