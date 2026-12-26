//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - from schematic to board
//
//     main sheet -> Netlist -> a new board, with every part once
//                           -> or the changes for a board that is there already
//

#pragma once

// Includes
#include "board_edit.h"

#include <map>
#include <string>
#include <vector>

namespace pocketos::koper {

// Everything that a board has to know of a project.
struct Netlist {
    struct Part {
        std::string path;      // As a board names it: the sheets and the part itself.
        std::vector<std::string> others; // The same of its other units; a board can name any.
        std::string reference, value;
        std::string package;   // That the schematic asks for, or empty.
        std::string symbol;    // Its name in the library.
        bool dnp = false;
        std::vector<std::string> pins; // Their numbers, 1 before 2 before 10.
        std::map<std::string, std::string> nets; // By pin.
    };
    std::vector<Part> parts; // As they stand on the sheets: from the top, and from left to right.
    std::vector<std::string> left_out; // Without pins, such as a logo.
    std::vector<std::string> left_paths; // Of the same.
    std::string title;       // The title block of the main sheet, as text.
    std::string problem;     // Why there is no board to make, or empty.
};

Netlist netlist_of( const Project& project, const Place& first );

// A board with all parts, each beside what it connects to when that is possible.
// (remark) tells what the user has to know.
std::string make_board( const Netlist& netlist, std::string& remark );

// What has to change on a board to follow the schematic.
struct Follow {
    std::vector<Project::Edit> edits;
    int added = 0, changed = 0; // Parts.
    int nets = 0;               // Pads that get another net.
    std::vector<std::string> lacking; // Pins without a pad, such as "pin 3 of Q1".
    std::vector<std::string> extra; // On the board, but not in the schematic any more.
    std::string remark;

    bool needed() const { return !edits.empty(); }
};

Follow follow_schematic( const Desk& desk, const Netlist& netlist );

} // namespace pocketos::koper
