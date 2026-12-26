//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - printed circuit board
//
//  Reads a KiCad board, version 6 up to 10, into plain shapes per layer.
//  Everything is a thick line, a filled outline or a text; arcs and circles
//  become short lines here, so that the picture needs to know nothing of them.
//
//     .kicad_pcb -> Tree -> Board -> BoardView
//

#pragma once

// Includes
#include "schematic.h"

#include <map>
#include <string>
#include <vector>

namespace pocketos::koper {

constexpr int NO_NET = 0; // Copper that belongs to no connection.

// What a layer is for; the view decides on its colour.
enum class LayerKind : uint8_t { Copper, Silk, Edge, Courtyard, Fab, Other };

struct Stroke {
    Point a;
    Point b;            // The same as (a) for a dot.
    float width = 0;
    int net = NO_NET;
    int part = NO_OWNER;
};

struct Fill {
    size_t begin = 0;   // In the points of the board.
    size_t count = 0;
    Box box;
    int net = NO_NET;
    int part = NO_OWNER;
    bool zone = false;  // A copper area, which lies below the tracks.
};

struct BoardText {
    std::string value;  // One line.
    Point at;           // The middle of the line, after its alignment.
    float height = 0;   // Of a capital.
    float width = 0;    // Of the whole line.
    float thickness = 0;
    float angle = 0;    // Radians, to the left as seen on the screen.
    bool mirrored = false;
    int part = NO_OWNER;
};

struct BoardLayer {
    std::string name;   // As in the file, such as F.Cu.
    std::string title;  // The name that the user gave, or the same.
    LayerKind kind = LayerKind::Other;
    bool back = false;  // Seen from below.
    std::vector<Stroke> strokes;
    std::vector<Fill> fills;
    std::vector<BoardText> texts;

    bool empty() const { return strokes.empty() && fills.empty() && texts.empty(); }
};

// A drilled hole with the copper around it, which is on every layer.
struct Hole {
    Stroke drill;       // A dot, or a line for a slot.
    bool plated = true;
    bool via = false;
};

struct Pad {
    std::string number;
    std::string function; // The name of its pin in the schematic.
    int part = NO_OWNER;
    int net = NO_NET;
    Point at;
    bool through = false;
    std::vector<std::pair<int, size_t>> fills;   // Layer (through_ is -1) and place in it.
    std::vector<std::pair<int, size_t>> strokes;
};

struct Part {
    std::string reference;
    std::string value;
    std::string library;     // Such as Resistor_THT:R_Axial.
    std::string description;
    Point at;
    float angle = 0;         // Degrees.
    bool back = false;
    bool dnp = false;
    int pads = 0;
    Box box;
    std::string kind;        // SMD, through-hole or empty.
};

class Board {
public:
    // Takes ownership of the text. Returns null, or a readable reason.
    const char* load( std::string text );

    std::vector<BoardLayer> layers; // In the order of the file: copper first, from the top.
    BoardLayer through;             // The copper of plated holes and vias.
    std::vector<Hole> holes;
    std::vector<Pad> pads;
    std::vector<Part> parts;
    std::vector<std::string> nets;  // By number of this program; 0 is no net.
    std::vector<Point> points;      // Of all fills.
    std::vector<std::vector<Point>> outline; // The edge of the board, closed.

    Box extent;             // Of everything on it.
    Box size;               // Of the edge alone; empty without one.
    std::string title;
    std::string revision;
    std::string date;
    std::string company;
    float thickness = 0;    // Of the board, in millimetres.
    int copper = 0;         // Number of copper layers.
    int tracks = 0;
    int vias = 0;
    int placed = 0;         // Parts that connect; a hole for a screw or a logo is none.
    std::map<std::string, int> not_shown;
    int lost_letters = 0;
    bool newer_format = false;

    int layer( std::string_view name ) const; // -1 when there is none.

    // What a finger means. (visible) has one entry for each layer.
    int pad_at( Point p, const std::vector<bool>& visible, float reach ) const;
    int track_at( Point p, const std::vector<bool>& visible, float reach ) const; // A net.
    int area_at( Point p, const std::vector<bool>& visible ) const;               // The same, of a copper area.
    int part_at( Point p, bool back ) const;

    bool inside( const Fill& fill, Point p ) const;

private:
    class Reader;
};

} // namespace pocketos::koper
