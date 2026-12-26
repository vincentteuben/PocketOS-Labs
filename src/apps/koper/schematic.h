//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - schematic model
//
//  Turns a .kicad_sch file into lines, areas and texts in millimetres, plus
//  the parts, pins and wires that belong to them. It knows nothing about
//  screens, so it is tested without PocketOS.
//
//     file text -> Tree -> Schematic -> View -> PocketOS drawing calls
//                             |
//                             +-> tidy_texts() and check()
//

#pragma once

// Includes
#include "sexpr.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace pocketos::koper {

struct Point {
    float x = 0;
    float y = 0;
};

struct Box {
    float x0 = 1e9f;
    float y0 = 1e9f;
    float x1 = -1e9f;
    float y1 = -1e9f;

    bool empty() const { return x0 > x1 || y0 > y1; }
    void add( Point p );
    void add( const Box& other );
    Box grown( float margin ) const;
    bool overlaps( const Box& other ) const;
    bool contains( Point p ) const;
    Point center() const { return { ( x0 + x1 ) / 2, ( y0 + y1 ) / 2 }; }
    float width() const { return x1 - x0; }
    float height() const { return y1 - y0; }
};

// What something is; the app decides on its colour.
enum class Role : uint8_t {
    Wire,
    Bus,
    Body,
    Pin,
    Label,
    Sheet,
    Note,
    Reference,
    Value,
    PinName,
    PinNumber,
    Mark
};

constexpr int NO_OWNER = -1;

struct Line {
    Point a;
    Point b;
    float width = 0;
    Role role = Role::Note;
    int symbol = NO_OWNER;
};

struct Area {
    std::vector<Point> points;
    bool solid = false; // Solid takes the line colour, otherwise the surface colour.
    Role role = Role::Body;
};

struct Dot {
    Point center;
    float radius = 0;
    Role role = Role::Wire;
};

// One line of text. (center) is the middle of the box; vertical text reads
// from bottom to top.
struct Text {
    std::string value;
    std::vector<std::pair<uint16_t, uint16_t>> bars; // Characters below a bar: begin, end.
    Point center;
    Point moved; // Shift made by tidy_texts(), zero when untouched.
    float height = 0;
    float width = 0;
    bool vertical = false;
    Role role = Role::Note;
    int symbol = NO_OWNER;

    Box box() const;
};

struct Pin {
    std::string number;
    std::string name;
    std::string type;
    Point end;       // Where a wire connects.
    Point inward;    // Unit direction from the end to the body.
    float length = 0;
    bool hidden = false; // Not in the picture, but it does connect.
};

struct Symbol {
    std::string reference;
    std::string part; // Reference without the letter of a unit.
    std::string value;
    std::string library;
    std::string footprint;
    std::string description;
    std::string stored_reference; // As the file has them, before any
    std::string stored_value;     // replacement for the screen.
    int units = 1;
    int unit = 1;                  // This one.
    bool drawn = true;             // False when the file has no drawing, so no pins either.
    enum Needs : uint8_t { NeedsPower = 1, NeedsInput = 2, NeedsTwoWay = 4 };
    std::vector<uint8_t> needs;    // For each unit, 0 is for all of them: which pins cannot stay open.
    bool power = false;
    bool local_power = false; // Its name only counts on its own sheet.
    bool dnp = false;
    Box body; // Drawing without pins and texts.
    Box box;  // Drawing with pins.
    std::vector<Pin> pins;
    // Pins inside one jumper group are one connection: the groups of each pin number, or
    // nothing. All parts with the same drawing share it.
    using Jumpers = std::map<std::string, std::vector<int>>;
    std::shared_ptr<const Jumpers> jumpers;
    bool same_number_joined = false; // Also all pins with one number.
    size_t source = 0; // Where the part begins in the file.
};

struct Wire {
    Point a;
    Point b;
    bool bus = false;
    bool plain = true; // Two points, as KiCad writes every line.
    size_t source = 0;
};

// A place that belongs to one item in the file.
struct Spot : Point {
    size_t source = 0;
};

struct Label : Spot {
    std::string kind; // "label", "global_label" or "hierarchical_label".
    std::string name; // As the file has it.
    Box box;          // The letters.
};

struct Sheet {
    std::string name;
    std::string file;
    std::string uuid;
    Box box;
};

// A sign on the edge of a sheet. It belongs to a hierarchical label inside.
struct SheetPin : Point {
    std::string name;
    int sheet = 0; // Number in Schematic::sheets.
};

// Name and unit of a part for each place where its sheet is used.
using Uses = std::map<std::string, std::pair<std::string, int>>;

// The table with those names in the first sheet of a KiCad 6 project.
Uses read_uses( Node root );
std::string use_key( const std::string& path, Node symbol );

// Name and unit of a part when its sheet is used at (path).
struct Placed {
    std::string reference;
    int unit = 1;
};

// The two fixed properties of a sheet. KiCad 6 translates their names, so there
// their number decides.
bool is_sheet_name( Node property );
bool is_sheet_file( Node property );

// Whether a file is, or once was, the first sheet of a project. Only there KiCad
// keeps the list of all sheets.
bool is_main_sheet( Node root );

Placed placed( Node symbol, const std::string& path, const Uses& uses );

// Names such as {slash} stand for characters that KiCad cannot store as is.
std::string unescape( std::string_view value );

// Text with the letters that the system font has. Counts the others.
std::string printable( std::string_view source, int& lost );

struct Schematic {
    std::vector<Area> areas;
    std::vector<Line> lines;
    std::vector<Dot> dots;
    std::vector<Text> texts;

    std::vector<Symbol> symbols;
    std::vector<Wire> wires;
    std::vector<Spot> junctions;
    std::vector<Spot> no_connects;
    std::vector<Point> bus_entries; // Both ends of each entry.
    std::vector<Label> labels;
    std::vector<Spot> flags; // Signs that give a line its net class.
    std::vector<std::pair<Point, Point>> rule_edges; // Around areas with rules; such a sign can stand there too.
    std::vector<SheetPin> sheet_pins;
    std::vector<Sheet> sheets;
    std::map<std::string, std::vector<std::string>> aliases; // Names for a group of lines in a bus.
    Uses uses; // Only filled by the first sheet of a KiCad 6 project.

    std::string title;
    std::string date;
    std::string revision;
    std::string company;
    std::string uuid;
    Box page;
    Box extent;

    // Honest limits: what the file holds and this app does not show.
    std::map<std::string, int> not_shown;
    int lost_letters = 0; // Shown as a question mark.
    int outside = 0; // Lines and texts far away from the page.
    bool newer_format = false;
    bool power_by_pin = false; // Up to KiCad 7 the pin of a power sign has its name, later the value.

    // Reads one sheet. (path) selects the names of a repeated sheet, such as
    // "/root-uuid/sheet-uuid"; empty takes the names stored in the parts.
    // (shared) is what the first sheet holds in (uses).
    // Returns null, or a readable reason. The old content is then gone.
    const char* load( std::string text, const std::string& path = {}, const Uses* shared = nullptr );
};

// Linear part of a symbol placement, from library axes (y up) to page axes
// (y down).
struct Transform {
    float xx = 1, xy = 0;
    float yx = 0, yy = -1;
    Point origin;

    Point direction( float x, float y ) const { return { xx * x + xy * y, yx * x + yy * y }; }

    Point operator()( float x, float y ) const {
        const auto d = direction( x, y );
        return { origin.x + d.x, origin.y + d.y };
    }
};

Transform placement( Node symbol );

// Width of a text in units of its height, in the PocketOS font.
float text_width( const std::string& value );

// Height of a PocketOS font cell compared with the height of a capital.
constexpr float CELL_PER_CAPITAL = 33.0f / 25.0f;

} // namespace pocketos::koper
