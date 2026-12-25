//
//  PocketOS Labs - RIZZISTA - our own parts
//
//  A small set of parts for a new drawing, in the European style. Drawn for
//  RIZZISTA under the MIT licence; nothing comes from the KiCad libraries.
//  The numbers of the pins are the ones that KiCad uses for the same part.
//

#pragma once

// Includes
#include <string>
#include <vector>

namespace pocketos::koper {

constexpr const char* OWN_LIBRARY = "RIZZISTA:";

struct PartDrawing {
    const char* name;   // Behind OWN_LIBRARY.
    const char* title;
    const char* prefix;
    const char* value;
    bool power;
    bool words;         // Shows the names of its pins.
    const char* shapes;
    const char* pins;
};

const std::vector<PartDrawing>& part_drawings();

// The part as KiCad stores it inside a schematic of this version.
std::string library_text( const PartDrawing& part, int version );

} // namespace pocketos::koper
