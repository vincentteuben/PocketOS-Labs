//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - packages of parts
//
//  What a part looks like on a board: its pads, its drawing and the room it
//  needs. Drawn for RIZZISTA under the MIT licence from the measures of the parts
//  themselves; nothing comes from the KiCad libraries. A name that KiCad uses for
//  a common package is understood, and gives pads on the same places.
//

#pragma once

// Includes
#include "schematic.h"

#include <string>
#include <vector>

namespace pocketos::koper {

// A line, or a circle around (a) through (b).
struct PackageLine {
    Point a, b;
    bool circle = false;
};

struct PackagePad {
    std::string number;
    Point at;
    float width = 0, height = 0;
    float drill = 0;     // Zero for a pad on the surface.
    bool plated = true;  // Without copper it is only a hole.
    bool square = false; // Otherwise round; a pad on the surface always has corners.
};

struct Package {
    std::string name;    // With its library.
    std::string title;
    std::vector<PackagePad> pads;
    std::vector<PackageLine> lines;   // On the board, beside the pads.
    std::vector<PackageLine> body;    // The part itself, for the drawing of the factory.
    Box room;            // Nothing else can be here.
    bool surface = false;
    bool known = true;   // False when the name says nothing and this is a guess.
};

// (wanted) is the package that the schematic asks for, or empty. (part) is the
// name of the symbol in its library, and (pins) are the numbers of its pins.
Package package_for( const std::string& wanted, const std::string& part, const std::vector<std::string>& pins );

} // namespace pocketos::koper
