//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - electrical check
//
//  Follows every connection through all sheets of a project and reports what
//  cannot work: pins without a line, outputs against each other, a supply that
//  nothing feeds. The rules are those of KiCad's own check with its standard
//  settings, found by comparing the two.
//
//     Project -> all sheets -> Circuit per sheet -> nets of the project -> faults
//

#pragma once

// Includes
#include "project.h"

#include <string>
#include <vector>

namespace pocketos::koper {

enum class Rule : uint8_t {
    PinOpen,        // A pin without a connection.
    InputOpen,      // Only inputs, so nothing gives them a signal.
    PowerMissing,   // Nothing feeds a supply pin.
    PinsFight,      // Two kinds of pins that should not meet, such as two outputs.
    CrossUsed,      // A cross for "not connected" on something that is connected.
    CrossLoose,     // A cross on nothing.
    NameLoose,      // A name without any pin.
    NameAlone,      // A name with one pin in the whole project.
    LineLoose,      // A line without any pin or name.
    LineEnd,        // A line that ends on nothing.
    TwoNames,       // Two names on one connection.
    LocalAndGlobal, // The same name for this sheet and for the whole project.
    AlmostSame,     // Names that differ in capitals only.
    SheetPin,       // A sheet and its pins do not match.
    SameName,       // Two parts with one name.
    NoNumber,       // A part without a number.
    UnitValues,     // Units of one chip with different values.
    UnitFootprints, // Units of one chip with different footprints.
    UnitMissing,    // A chip of which not every unit is placed.
    PinTwice,       // One pin of a chip on two connections.
    SheetTwice,     // Two sheets with one name.
    BusMix,         // The name of a bus on a line, or the other way round.
    NotInBus,       // A line from a bus that has no place in it.
    GroundPin,      // A ground pin that is not on ground.
    NoDrawing,      // A part without pins in the file, so nothing to check.
    Unclear         // A place that not every KiCad reads the same way.
};

struct Fault {
    Rule rule;
    bool error = false; // Otherwise a warning.
    Place sheet;
    Point at;
    std::string detail; // Which pins or names.
};

const char* describe( Rule rule );

// Everything that is connected, over all sheets.
struct Net {
    struct End {
        std::string part;
        std::string pin;
        bool operator<( const End& o ) const { return part != o.part ? part < o.part : pin < o.pin; }
        bool operator==( const End& o ) const { return part == o.part && pin == o.pin; }
    };
    std::vector<End> ends;
    std::string name; // As a board file of KiCad has it, such as "/OUT" or "Net-(Q1-B)".
    std::vector<std::pair<Place, Point>> places; // Of all its pins, names and power signs.
};

struct Electrical {
    std::vector<Fault> faults; // Errors first.
    std::vector<Net> nets;
    int errors = 0;
    int warnings = 0;
    int left_out = 0; // Faults beyond the limit; they do count above.
    std::vector<std::string> missing; // Sheets that are not among the opened files.
    std::string problem; // Why nothing could be checked, or empty.
};

// (first) is the main sheet. Changes nothing.
Electrical electrical_check( const Project& project, const Place& first );

} // namespace pocketos::koper
