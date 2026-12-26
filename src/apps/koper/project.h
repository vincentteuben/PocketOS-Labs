//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - changes in a project
//
//  Changes the name or the value of a part inside the text of the file. Only
//  the letters of that name or value are replaced: every other byte stays as
//  KiCad wrote it, also things that RIZZISTA does not know.
//
//     host file -> read() -> change() -> unsaved() -> host saves -> saved()
//                               |
//                               +-> undo() -> redo()
//
//  Drawing works the same way: it adds, moves or takes away whole items, and
//  leaves everything else as it was. That part is in drawing.cpp.
//

#pragma once

// Includes
#include "circuit.h"
#include "files.h"
#include "schematic.h"

#include <map>
#include <string>
#include <vector>

namespace pocketos::koper {

// One open sheet, and how to come back to it.
struct Place {
    std::string file;
    std::string path;
};

// The name without its folders.
std::string base_name( const std::string& path );

// Why a sheet that was opened without its main sheet cannot change.
constexpr const char* NOT_MAIN = "This sheet is part of a project, open its main sheet";

enum class Field : uint8_t { Name, Value };

// A part that can be placed: one of our own, or one that the sheet has already.
struct Choice {
    std::string key;    // Name in the library, such as "RIZZISTA:R".
    std::string title;
    std::string prefix; // First letters of its name.
};

class Project {
public:
    // Forgets every change and every file.
    void clear() { *this = {}; }

    // Adds a file that the host does not have, such as the example. A new file (unsaved)
    // still has to be stored.
    void offer( const std::string& name, std::string content, bool unsaved = false );

    // The file with its changes.
    bool read( const std::string& name, std::string& content ) const;

    // Why nothing can change when (first) is the first sheet, or empty.
    std::string closed( const std::string& first ) const;

    // Changes part number (index) of the sheet (here), as counted in
    // Schematic::symbols. All units of one chip change together. (first) is
    // the main sheet, from where the others are found.
    // Returns an empty text, or a readable reason; then nothing changed.
    std::string change( const Place& first, const Place& here, const Symbol& part, int index, Field field,
        const std::string& text );

    // A sheet without anything on it.
    static std::string empty_sheet();

    std::vector<Choice> choices( const Place& here ) const;

    // Drawing on the sheet (here). Each returns an empty text, or a readable
    // reason; then nothing changed. A part is counted as in Schematic::symbols,
    // a line or label is known by its place in the file.
    std::string place_part( const Place& first, const Place& here, const std::string& key, Knot at, int& index );
    std::string move_part( const Place& first, const Place& here, int index, Knot by );
    enum class Turn : uint8_t { Left, Mirror };
    std::string turn_part( const Place& first, const Place& here, int index, Turn turn );
    std::string remove_part( const Place& first, const Place& here, int index );
    std::string draw_line( const Place& first, const Place& here, Knot from, Knot to );
    std::string remove_line( const Place& first, const Place& here, size_t source );
    std::string put_label( const Place& first, const Place& here, Knot at, const std::string& name );
    std::string rename_label( const Place& first, const Place& here, size_t source, const std::string& name );
    std::string remove_label( const Place& first, const Place& here, size_t source );

    // What else changed with the last change, in words, or empty.
    const std::string& remark() const { return remark_; }

    // A board and the schematic are different files, so each has its own steps
    // back: undoing a line on the sheet leaves the board alone.
    enum class Kind : uint8_t { Sheets, Board };

    // Takes back the last change and says which. Empty when there is none.
    std::string undo( Kind kind = Kind::Sheets );
    bool can_undo( Kind kind = Kind::Sheets ) const { return !history( kind ).steps.empty(); }

    // Does again what undo() took back, until something new changes.
    bool redo( Kind kind = Kind::Sheets );
    bool can_redo( Kind kind = Kind::Sheets ) const { return !history( kind ).undone.empty(); }

    bool changed( const std::string& name ) const;
    std::vector<ProjectFile> unsaved() const;

    // The host stored exactly these texts.
    void saved( const std::vector<ProjectFile>& files );

    // One piece of a file for another.
    struct Edit {
        size_t at = 0;
        size_t length = 0;
        std::string text;
    };

    // Changes a board as one step. All places count in the text as it is now.
    // (undone) says what undo() did. The caller has checked the result.
    std::string change_board( const std::string& file, std::vector<Edit> edits, const std::string& undone );

private:
    friend class Draft; // Collects one change, in drawing.cpp.

    struct Document {
        std::string stored;  // As the host has it.
        std::string current;
    };

    struct Splice {
        std::string file;
        size_t at = 0;
        std::string before;
        std::string after;
    };

    struct Step {
        std::vector<Splice> splices;
        std::string description;
    };

    struct History {
        std::vector<Step> steps;
        std::vector<Step> undone;
    };
    History& history( Kind kind ) { return histories_[size_t( kind )]; }
    const History& history( Kind kind ) const { return histories_[size_t( kind )]; }
    void add( Step step, Kind kind );

    std::string shift_part( const Place& first, const Place& here, int index, Knot by, const Turn* turn );

    std::map<std::string, Document> documents_;
    History histories_[2];
    std::string remark_;
};

} // namespace pocketos::koper
