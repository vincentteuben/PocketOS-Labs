//
//  PocketOS Labs - RIZZISTA - all parts of a project
//
//  Follows a project from its first sheet to every sheet below it. Shared by
//  the changes of names and values and by the drawing.
//

#pragma once

// Includes
#include "project.h"

#include <algorithm>
#include <memory>

namespace pocketos::koper {

constexpr size_t MAX_VISITS = 2000; // Sheets in one project, repeated ones counted each time.
constexpr size_t MAX_DEPTH = 32;
constexpr size_t MAX_PARTS = 100000; // Counted in the same way. The largest KiCad demo has 5,000.

// One part at one place in the project.
struct Use {
    std::string file;
    std::string path;
    int index = 0;
    Node symbol;
    std::string reference;
};

inline std::string escaped( const std::string& text ) {
    std::string result;
    for ( const char c : text ) {
        if ( c == '"' || c == '\\' ) result += '\\';
        result += c;
    }
    return result;
}

inline Node property( Node symbol, std::string_view name ) {
    for ( Node p = symbol.first(); p; p = p.next() )
        if ( p.name() == "property" && p.word( 1 ) == name ) return p;
    return {};
}

// Walks from the first sheet to all sheets below it.
class Walk {
public:
    explicit Walk( const Project& project ) : project_( project ) {}

    void visit( const Place& place, size_t depth = 0 ) {
        if ( !problem.empty() ) return;
        if ( std::find( above_.begin(), above_.end(), place.file ) != above_.end() ) {
            problem = place.file + " contains itself, so nothing can change";
            return;
        }
        if ( depth >= MAX_DEPTH || visits.size() == MAX_VISITS ) {
            problem = TOO_LARGE;
            return;
        }

        const Tree* tree = open( place.file );
        if ( !tree ) {
            complete = false;
            return;
        }
        if ( !depth ) uses_ = read_uses( tree->root() );

        visits.push_back( place );
        above_.push_back( place.file );
        int index = 0;
        for ( Node item = tree->root().first(); item; item = item.next() ) {
            if ( item.name() == "symbol" ) {
                if ( uses.size() == MAX_PARTS ) {
                    problem = TOO_LARGE;
                    return;
                }
                uses.push_back( { place.file, place.path, index++, item, placed( item, place.path, uses_ ).reference } );
            } else if ( item.name() == "sheet" ) {
                std::string file;
                for ( Node p = item.first(); p; p = p.next() )
                    if ( is_sheet_file( p ) ) file = base_name( std::string( p.word( 2 ) ) );
                visit( { file,
                    place.path + "/" + std::string( item.find( "uuid" ).word( 1 ) ) }, depth + 1 );
            }
        }
        above_.pop_back();
    }

    const Tree* open( const std::string& file ) {
        const auto known = trees_.find( file );
        if ( known != trees_.end() ) return known->second.get();

        std::string content;
        auto tree = std::make_unique<Tree>();
        if ( !project_.read( file, content ) || tree->parse( std::move( content ) ) ) tree.reset();
        return ( trees_[file] = std::move( tree ) ).get();
    }

    std::vector<Use> uses;
    std::vector<Place> visits; // Each sheet, once for each place where it is used.
    bool complete = true;  // False when a sheet is not among the opened files.
    std::string problem;   // Why this project cannot be followed to its end.

private:
    static constexpr const char* TOO_LARGE = "This project is too large to change here";

    const Project& project_;
    std::map<std::string, std::unique_ptr<Tree>> trees_;
    Uses uses_;
    std::vector<std::string> above_; // The files from the first sheet to this one.
};

} // namespace pocketos::koper
