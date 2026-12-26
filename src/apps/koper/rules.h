//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - rules for a board
//
//  How far copper stays away from other copper, from holes and from the edge.
//  Without a project file these are the rules that KiCad gives a new project.
//
//     .kicad_pro -> Rules -> Copper, Check, new tracks
//

#pragma once

// Includes
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace pocketos::koper {

// Nets that keep the same distance, such as those of the mains.
struct NetClass {
    std::string name;
    float clearance = 0.2f;
    float track = 0.2f;
    float via = 0.6f;
    float drill = 0.3f;
    float gap = 0.25f; // Between the two tracks of a pair.
};

class Board;

struct Rules {
    // Never less than this, whatever the class. Millimetres.
    float clearance = 0;
    float track = 0.2f;
    float via = 0.5f;
    float ring = 0.1f;            // Copper around a hole.
    float hole = 0.3f;
    float edge = 0.5f;            // From copper to the edge of the board.
    float hole_to_copper = 0.25f;
    float hole_to_hole = 0.25f;

    bool from_project = false;

    // Reads the text of a .kicad_pro file. False when it is none; then the
    // rules of a new project remain.
    bool load( const std::string& text );

    // The rules that an old board has in itself replace those of the project.
    void follow( const Board& board );

    // The class of a net, by its full name such as "/amplifier/IN".
    // As the file has it, so with {slash} and letters of any kind.
    NetClass of( const std::string& net ) const;

    // A pattern for nets that cannot be followed here, or empty.
    const std::string& strange() const { return strange_; }

    // The other net of a pair, such as USB_N for USB_P, or empty.
    static std::string partner( const std::string& net );

    // How serious the project finds a rule, by the name that KiCad has for it.
    enum class Level : uint8_t { Usual, Error, Warning, Ignore };
    Level level( const char* rule ) const;

private:
    struct Named : NetClass {
        long priority = 0; // The lowest number goes first.
        bool has_clearance = false, has_track = false, has_via = false, has_drill = false, has_gap = false;
    };
    std::vector<Named> classes_;                               // The first is for all other nets.
    std::vector<std::pair<std::string, std::string>> patterns_; // Pattern and class.
    std::map<std::string, std::vector<std::string>> assigned_; // By net.
    std::map<std::string, Level> levels_;
    mutable std::map<std::string, NetClass> known_; // What of() found before.
    mutable size_t steps_ = 0;                      // Of comparing names with patterns.
    mutable std::string strange_;
};

} // namespace pocketos::koper
