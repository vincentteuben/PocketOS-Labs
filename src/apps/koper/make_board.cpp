//
//  PocketOS Labs - RIZZISTA - from schematic to board
//

// Includes
#include "make_board.h"
#include "erc.h"
#include "packages.h"
#include "walk.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <set>

namespace pocketos::koper {

namespace {

constexpr size_t MAX_PARTS_HERE = 1000;
constexpr float GRID = 0.5f;
constexpr float BETWEEN = 1.0f;  // Room between two parts, for tracks.
constexpr float NAME_ROOM = 1.8f; // Above each part.
constexpr float LETTER = 0.95f;  // Width of a printed letter of 1 mm.
constexpr float RIM = 3;         // From the parts to the edge.
constexpr int NEW_VERSION = 20221018; // KiCad 7, so that every newer one reads it.

std::string number( float value ) {
    char text[40];
    std::snprintf( text, sizeof( text ), "%.3f", double( value ) );
    std::string result = text;
    while ( result.back() == '0' ) result.pop_back();
    if ( result.back() == '.' ) result.pop_back();
    return result == "-0" ? "0" : result;
}

std::string pair( const char* name, Point p ) { return std::string( "(" ) + name + " " + number( p.x ) + " " + number( p.y ) + ")"; }

// 2 comes before 10, and A2 before B1.
bool before( const std::string& a, const std::string& b ) {
    const int na = std::atoi( a.c_str() ), nb = std::atoi( b.c_str() );
    return na && nb ? na < nb : a.size() != b.size() && !na && !nb ? a.size() < b.size() : a < b;
}

struct Writer {
    int version = NEW_VERSION;
    std::mt19937 dice{ std::random_device{}() };

    bool newer() const { return version >= 20231120; }

    std::string id() {
        constexpr char DIGITS[] = "0123456789abcdef";
        std::string text;
        for ( const char c : std::string( "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx" ) ) text += c == 'x' ? DIGITS[dice() % 16] : c == 'y' ? DIGITS[8 + dice() % 4] : c;
        return newer() ? "(uuid \"" + text + "\")" : "(tstamp " + text + ")";
    }

    // (net_of) gives the words for the net of a pin, or nothing.
    template <typename F>
    std::string footprint( const Netlist::Part& part, const Package& package, Point at, F net_of ) {
        const std::string line = newer() ? "\n\t\t" : "\n    ";
        const auto text = [&]( const char* key, const std::string& value, Point p, const char* layer, float size ) {
            const std::string body = "\"" + escaped( value ) + "\" (at " + number( p.x ) + " " + number( p.y ) + " 0) (layer \"" + layer + "\") ";
            const std::string effects = "(effects (font (size " + number( size ) + " " + number( size ) + ") (thickness " + number( size * 0.15f ) + ")))";
            const bool first = key[0] == 'R';
            return newer() ? line + "(property \"" + key + "\" " + body + id() + " " + effects + ")" : line + "(fp_text " + ( first ? "reference " : "value " ) + body + effects + " " + id() + ")";
        };
        const auto draw = [&]( const PackageLine& l, const char* layer, const char* width ) {
            return line + ( l.circle ? "(fp_circle " + pair( "center", l.a ) : "(fp_line " + pair( "start", l.a ) ) + " " + pair( "end", l.b ) + " (stroke (width " + width + ") (type solid))" + ( l.circle ? " (fill none)" : "" ) +
                " (layer \"" + layer + "\") " + id() + ")";
        };

        const Box& room = package.room;
        const Point middle = room.center();
        const float size = std::clamp( room.width() * 0.8f / ( LETTER * float( std::max<size_t>( part.value.size(), 1 ) ) ), 0.4f, 1.0f );
        std::string out = ( newer() ? "(footprint \"" : "(footprint \"" ) + escaped( package.name ) + "\" (layer \"F.Cu\") " + id() + " " + pair( "at", at );
        out += line + "(descr \"" + escaped( package.title ) + "\")";
        out += text( "Reference", part.reference, { middle.x, room.y0 - 0.8f }, "F.SilkS", 1 );
        out += text( "Value", part.value, middle, "F.Fab", size );
        out += line + "(path \"" + escaped( part.path ) + "\")";
        out += line + "(attr " + ( package.surface ? "smd" : "through_hole" ) + ( part.dnp && newer() ? " dnp" : "" ) + ")";
        for ( const auto& l : package.lines ) out += draw( l, "F.SilkS", "0.12" );
        for ( const auto& l : package.body ) out += draw( l, "F.Fab", "0.1" );
        const Point corners[] = { { room.x0, room.y0 }, { room.x1, room.y0 }, { room.x1, room.y1 }, { room.x0, room.y1 } };
        for ( int i = 0; i < 4; ++i ) out += draw( { corners[i], corners[( i + 1 ) % 4] }, "F.CrtYd", "0.05" );
        for ( const auto& pad : package.pads ) {
            const bool round = !pad.square && pad.drill > 0;
            out += line + "(pad \"" + escaped( pad.number ) + "\" " + ( !pad.plated ? "np_thru_hole " : pad.drill > 0 ? "thru_hole " : "smd " ) + ( pad.drill <= 0 ? "roundrect " : round ? ( pad.width == pad.height ? "circle " : "oval " ) : "rect " ) + pair( "at", pad.at ) + " (size " + number( pad.width ) + " " +
                number( pad.height ) + ") " + ( pad.drill > 0 ? "(drill " + number( pad.drill ) + ") (layers \"*.Cu\" \"*.Mask\")" : "(layers \"F.Cu\" \"F.Paste\" \"F.Mask\") (roundrect_rratio 0.2)" );
            if ( const std::string net = net_of( pad.number ); !net.empty() ) out += " " + net;
            out += " " + id() + ")";
        }
        return out + ( newer() ? "\n\t)" : "\n  )" );
    }
};

Package package_of( const Netlist::Part& part, std::vector<std::string>& guessed ) {
    auto package = package_for( part.package, part.symbol, part.pins );
    if ( !package.known ) guessed.push_back( part.reference );
    return package;
}

std::string named( const std::vector<std::string>& names ) {
    constexpr size_t MOST = 4;
    std::string result;
    for ( size_t i = 0; i < names.size() && i < MOST; ++i ) result += ( i ? ", " : "" ) + names[i];
    return result + ( names.size() > MOST ? " and " + std::to_string( names.size() - MOST ) + " more" : "" );
}

std::string guess_remark( const std::vector<std::string>& guessed ) {
    return guessed.empty() ? "" : "Not every package is known here, so " + named( guessed ) + ( guessed.size() == 1 ? " got a usual one" : " got usual ones" ) + "; look at " + ( guessed.size() == 1 ? "it" : "them" );
}

// The room of a part with its name.
Box cell_of( const Netlist::Part& part, const Package& package ) {
    Box box = package.room;
    const float name = LETTER * float( part.reference.size() );
    const float side = std::max( 0.0f, ( name - box.width() ) / 2 );
    box.x0 -= side, box.x1 += side, box.y0 -= NAME_ROOM;
    return box.grown( BETWEEN / 2 );
}

// Fills rows from the left, one below the other. Returns the size.
Point pack( const std::vector<Box>& cells, const std::vector<size_t>& order, float width, std::vector<Point>& places ) {
    float x = 0, y = 0, high = 0, wide = 0;
    for ( const size_t i : order ) {
        const Box& c = cells[i];
        if ( x > 0 && x + c.width() > width ) x = 0, y += high, high = 0;
        places[i] = { std::ceil( ( x - c.x0 ) / GRID ) * GRID, std::ceil( ( y - c.y0 ) / GRID ) * GRID };
        x = places[i].x + c.x1;
        high = std::max( high, places[i].y + c.y1 - y );
        wide = std::max( wide, x );
    }
    return { wide, y + high };
}

// Where a text in quotes ends that begins at (at).
size_t quote_after( const std::string& text, size_t at ) {
    while ( at < text.size() && text[at] != '"' ) at += text[at] == '\\' ? 2 : 1;
    return at;
}

} // namespace


Netlist netlist_of( const Project& project, const Place& first ) {
    Netlist result;
    Walk walk( project );
    const Tree* top = walk.open( first.file );
    if ( !top ) {
        result.problem = first.file + " is not among the opened files";
        return result;
    }
    result.problem = project.closed( first.file );
    walk.visit( first );
    if ( result.problem.empty() ) result.problem = walk.problem;
    if ( result.problem.empty() && !walk.complete ) result.problem = "Not all sheets of this project are open; choose all its files at once";
    if ( !result.problem.empty() ) return result;

    const auto circuit = electrical_check( project, first );
    if ( !circuit.problem.empty() ) {
        result.problem = circuit.problem;
        return result;
    }

    struct Found {
        Netlist::Part part;
        size_t sheet;
        Point at;
        int unit;
    };
    std::map<std::string, Found> parts;
    std::map<std::string, std::vector<std::string>> paths; // Of all units.
    for ( const auto& use : walk.uses ) {
        const Node symbol = use.symbol;
        if ( use.reference.empty() || use.reference[0] == '#' || symbol.find( "on_board" ).word( 1 ) == "no" ) continue;
        if ( use.reference.back() == '?' || use.reference.find_first_of( "0123456789" ) == std::string::npos ) {
            result.problem = use.reference + " has no number yet; give each part its own name first";
            return result;
        }
        const int unit = symbol.find( "unit" ) ? std::atoi( std::string( symbol.find( "unit" ).word( 1 ) ).c_str() ) : 1;
        const auto known = parts.find( use.reference );
        const std::string key( symbol.find( "lib_id" ).word( 1 ) );
        const std::string name = key.substr( key.find( ':' ) == key.npos ? 0 : key.find( ':' ) + 1 );
        if ( known != parts.end() ) {
            if ( known->second.part.symbol != name || known->second.unit == unit ) {
                result.problem = "Two parts are called " + use.reference + "; give each its own name first";
                return result;
            }
        }
        const size_t below = use.path.find( '/', 1 );
        const std::string path = ( below == use.path.npos ? "" : use.path.substr( below ) ) + "/" + std::string( symbol.find( "uuid" ).word( 1 ) );
        paths[use.reference].push_back( path );
        if ( known != parts.end() && known->second.unit < unit ) continue;
        Found found;
        found.part.path = path;
        found.part.reference = use.reference;
        found.part.value = property( symbol, "Value" ).word( 2 );
        if ( found.part.value.find( "${" ) != std::string::npos ) found.part.value = name; // Meant for a simulation.
        found.part.package = property( symbol, "Footprint" ).word( 2 );
        found.part.symbol = name;
        found.part.dnp = symbol.find( "dnp" ).word( 1 ) == "yes";
        found.sheet = size_t( std::find_if( walk.visits.begin(), walk.visits.end(), [&]( const Place& p ) { return p.path == use.path; } ) - walk.visits.begin() );
        found.at = { symbol.find( "at" ).value( 1 ), symbol.find( "at" ).value( 2 ) };
        found.unit = unit;
        parts[use.reference] = std::move( found );
    }
    if ( parts.empty() ) result.problem = "There are no parts yet; draw the schematic first";
    if ( parts.size() > MAX_PARTS_HERE ) result.problem = "More than " + std::to_string( MAX_PARTS_HERE ) + " parts are too many to place here";
    if ( !result.problem.empty() ) return result;

    for ( const auto& net : circuit.nets )
        for ( const auto& end : net.ends )
            if ( const auto part = parts.find( end.part ); part != parts.end() ) part->second.part.nets[end.pin] = net.name;

    std::vector<Found> all;
    for ( auto& [name, found] : parts ) {
        for ( const auto& path : paths[name] )
            if ( path != found.part.path ) found.part.others.push_back( path );
        for ( const auto& [pin, net] : found.part.nets ) found.part.pins.push_back( pin );
        std::sort( found.part.pins.begin(), found.part.pins.end(), before );
        std::string kind = found.part.symbol;
        std::transform( kind.begin(), kind.end(), kind.begin(), []( unsigned char c ) { return char( std::tolower( c ) ); } );
        const bool hole = kind.find( "mountinghole" ) != kind.npos || kind.find( "mounting_hole" ) != kind.npos;
        if ( !found.part.pins.empty() || hole ) all.push_back( std::move( found ) );
        else result.left_out.push_back( name ), result.left_paths.push_back( found.part.path );
    }
    if ( std::all_of( all.begin(), all.end(), []( const Found& f ) { return f.part.pins.empty(); } ) ) result.problem = "No part has pins, so there is nothing to connect";
    constexpr float BAND = 40; // Parts this close in height stand in one row.
    std::stable_sort( all.begin(), all.end(), []( const Found& a, const Found& b ) {
        const int ra = int( std::floor( a.at.y / BAND ) ), rb = int( std::floor( b.at.y / BAND ) );
        return a.sheet != b.sheet ? a.sheet < b.sheet : ra != rb ? ra < rb : a.at.x < b.at.x;
    } );
    for ( auto& found : all ) result.parts.push_back( std::move( found.part ) );
    if ( const Node title = top->root().find( "title_block" ) ) {
        std::string text;
        project.read( first.file, text );
        result.title = text.substr( title.position(), title.end() - title.position() );
    }
    return result;
}


std::string make_board( const Netlist& netlist, std::string& remark ) {
    Writer writer;
    std::vector<std::string> guessed;
    std::vector<Package> packages;
    std::vector<Box> cells;
    std::map<std::string, int> nets;
    double area = 0;
    float widest = 0;
    for ( const auto& part : netlist.parts ) {
        packages.push_back( package_of( part, guessed ) );
        cells.push_back( cell_of( part, packages.back() ) );
        area += double( cells.back().width() ) * double( cells.back().height() );
        widest = std::max( widest, cells.back().width() );
        for ( const auto& [pin, net] : part.nets ) nets.insert( { net, 0 } );
    }
    int count = 0;
    for ( auto& [name, index] : nets ) index = name.empty() ? 0 : ++count;

    // The pads of each net, to judge how far everything is from its friends.
    std::vector<std::vector<std::pair<size_t, Point>>> ends( size_t( count ) + 1 );
    for ( size_t i = 0; i < netlist.parts.size(); ++i )
        for ( const auto& pad : packages[i].pads )
            if ( const auto net = netlist.parts[i].nets.find( pad.number ); net != netlist.parts[i].nets.end() ) ends[size_t( nets[net->second] )].push_back( { i, pad.at } );
    ends[0].clear();

    std::vector<size_t> order( cells.size() );
    for ( size_t i = 0; i < order.size(); ++i ) order[i] = i;
    std::vector<Point> places( cells.size() ), best_places;
    const float base = std::max( widest, float( std::sqrt( area * 1.5 ) ) );
    float width = base;
    const auto judge = [&]( Point size ) {
        double sum = 0.15 * double( size.x ) * double( size.y ) / std::sqrt( area );
        for ( const auto& net : ends ) {
            Box box;
            for ( const auto& [part, at] : net ) box.add( Point{ places[part].x + at.x, places[part].y + at.y } );
            if ( !box.empty() ) sum += double( box.width() + box.height() );
        }
        return sum;
    };
    Point size = pack( cells, order, width, places );
    double best = judge( size );
    best_places = places;
    // Two parts change places as long as that helps. The dice always fall the same.
    std::mt19937 dice( 5 );
    const size_t tries = order.size() < 2 ? 0 : std::min<size_t>( 6000, 2000000 / ( order.size() + 1 ) );
    for ( size_t t = 0; t < tries; ++t ) {
        const size_t a = dice() % order.size(), b = dice() % order.size();
        const float old = width;
        if ( t % 8 == 0 ) width = base * ( 0.8f + 0.1f * float( dice() % 6 ) );
        width = std::max( width, widest );
        auto next = order;
        if ( t % 3 ) std::swap( next[a], next[b] );
        else {
            next.erase( next.begin() + long( a ) );
            next.insert( next.begin() + long( std::min( b, next.size() ) ), order[a] );
        }
        const Point now = pack( cells, next, width, places );
        if ( const double value = judge( now ); value < best ) best = value, best_places = places, size = now, order = next;
        else width = old;
    }

    // In the middle of an A4, on whole millimetres.
    const float board_width = std::ceil( size.x + 2 * RIM ), board_height = std::ceil( size.y + 2 * RIM );
    const Point corner{ std::max( 20.0f, std::round( ( 297 - board_width ) / 2 ) ), std::max( 20.0f, std::round( ( 210 - board_height ) / 2 ) ) };
    const Point begin{ corner.x + RIM, corner.y + RIM };

    std::string out = "(kicad_pcb (version " + std::to_string( NEW_VERSION ) + ") (generator rizzista)\n\n  (general\n    (thickness 1.6)\n  )\n\n  (paper \"A4\")\n";
    if ( !netlist.title.empty() ) out += "  " + netlist.title + "\n";
    out += "\n  (layers\n    (0 \"F.Cu\" signal)\n    (31 \"B.Cu\" signal)\n    (34 \"B.Paste\" user)\n    (35 \"F.Paste\" user)\n    (36 \"B.SilkS\" user \"B.Silkscreen\")\n    (37 \"F.SilkS\" user \"F.Silkscreen\")\n"
        "    (38 \"B.Mask\" user)\n    (39 \"F.Mask\" user)\n    (44 \"Edge.Cuts\" user)\n    (45 \"Margin\" user)\n    (46 \"B.CrtYd\" user \"B.Courtyard\")\n    (47 \"F.CrtYd\" user \"F.Courtyard\")\n"
        "    (48 \"B.Fab\" user)\n    (49 \"F.Fab\" user)\n  )\n\n  (setup\n    (pad_to_mask_clearance 0)\n  )\n\n  (net 0 \"\")\n";
    for ( const auto& [name, index] : nets )
        if ( index ) out += "  (net " + std::to_string( index ) + " \"" + escaped( name ) + "\")\n";
    out += "\n";
    for ( size_t i = 0; i < netlist.parts.size(); ++i ) {
        const auto& part = netlist.parts[i];
        out += "  " + writer.footprint( part, packages[i], { begin.x + best_places[i].x, begin.y + best_places[i].y }, [&]( const std::string& pin ) {
            const auto net = part.nets.find( pin );
            return net == part.nets.end() || net->second.empty() ? std::string() : "(net " + std::to_string( nets[net->second] ) + " \"" + escaped( net->second ) + "\")";
        } ) + "\n\n";
    }
    out += "  (gr_rect " + pair( "start", corner ) + " " + pair( "end", { corner.x + board_width, corner.y + board_height } ) + " (stroke (width 0.1) (type solid)) (fill none) (layer \"Edge.Cuts\") " + writer.id() + ")\n)\n";
    remark = guess_remark( guessed );
    if ( !netlist.left_out.empty() ) remark += ( remark.empty() ? "" : ". " ) + named( netlist.left_out ) + ( netlist.left_out.size() == 1 ? " has" : " have" ) + " no pins and " + ( netlist.left_out.size() == 1 ? "is" : "are" ) + " not on the board";
    return out;
}


Follow follow_schematic( const Desk& desk, const Netlist& netlist ) {
    Follow result;
    if ( !netlist.problem.empty() ) return result;
    const auto& board = desk.board();
    Tree tree;
    if ( tree.parse( desk.text() ) ) return result;
    const Node root = tree.root();
    std::map<size_t, Node> footprints;
    Node last_net, last_footprint, last_drawing;
    int highest = 0;
    std::map<std::string, std::string> numbers; // Of nets by name, in files that number them.
    for ( Node item = root.first(); item; item = item.next() ) {
        if ( item.name() == "footprint" || item.name() == "module" ) footprints[item.position()] = last_footprint = item;
        if ( item.name() == "net" ) {
            last_net = item;
            highest = std::max( highest, std::atoi( std::string( item.word( 1 ) ).c_str() ) );
            numbers.insert( { std::string( item.word( 2 ) ), std::string( item.word( 1 ) ) } );
        }
        if ( item.list() && item.name() != "embedded_fonts" && item.name() != "embedded_files" && item.name() != "group" ) last_drawing = item;
    }

    // Which part of the board belongs to which of the schematic: by its path, else by its name.
    std::map<std::string, int> by_path, by_name;
    for ( size_t i = 0; i < board.parts.size(); ++i ) {
        if ( !board.parts[i].path.empty() ) by_path.insert( { board.parts[i].path, int( i ) } );
        by_name.insert( { board.parts[i].reference, int( i ) } );
    }
    std::vector<int> on_board( netlist.parts.size(), NO_OWNER );
    std::set<int> taken;
    const auto shown = []( const std::string& raw ) {
        int ignored = 0;
        return printable( unescape( raw ), ignored );
    };
    for ( const bool path : { true, false } )
        for ( size_t i = 0; i < netlist.parts.size(); ++i ) {
            if ( on_board[i] != NO_OWNER ) continue;
            const auto& known = path ? by_path : by_name;
            auto found = known.find( path ? netlist.parts[i].path : shown( netlist.parts[i].reference ) );
            // Another unit can have given its name to the part of the board.
            for ( size_t k = 0; path && k < netlist.parts[i].others.size() && found == known.end(); ++k ) found = known.find( netlist.parts[i].others[k] );
            if ( found == known.end() || taken.count( found->second ) ) continue;
            on_board[i] = found->second;
            taken.insert( found->second );
        }

    // A net of the board keeps its name when it has the same pads. So only a real
    // difference changes something, whatever names another program gave.
    std::map<std::pair<int, std::string>, std::vector<int>> pads; // By part of the board and number.
    std::map<int, std::vector<int>> of_net;
    for ( size_t i = 0; i < board.pads.size(); ++i ) {
        pads[{ board.pads[i].part, board.pads[i].number }].push_back( int( i ) );
        if ( board.pads[i].net != NO_NET ) of_net[board.pads[i].net].push_back( int( i ) );
    }
    std::map<std::string, std::vector<int>> wanted; // Pads by net of the schematic.
    std::map<std::string, size_t> pins;
    std::vector<std::pair<size_t, std::string>> lacking;
    for ( size_t i = 0; i < netlist.parts.size(); ++i )
        for ( const auto& [pin, net] : netlist.parts[i].nets ) {
            ++pins[net];
            auto& list = wanted[net];
            if ( on_board[i] == NO_OWNER ) continue;
            if ( const auto found = pads.find( { on_board[i], shown( pin ) } ); found != pads.end() ) list.insert( list.end(), found->second.begin(), found->second.end() );
            else lacking.push_back( { i, pin } );
        }

    struct Claim {
        size_t shared;
        std::string net;
        int here;
    };
    std::vector<Claim> claims;
    for ( const auto& [net, list] : wanted ) {
        std::map<int, size_t> shared;
        for ( const int p : list )
            if ( board.pads[size_t( p )].net != NO_NET ) ++shared[board.pads[size_t( p )].net];
        for ( const auto& [here, count] : shared ) claims.push_back( { count, net, here } );
    }
    // With as many pads, the one that has the name already goes first.
    const auto same_name = [&]( const Claim& c ) { return board.net_names[size_t( c.here )] == c.net; };
    std::stable_sort( claims.begin(), claims.end(), [&]( const Claim& a, const Claim& b ) { return a.shared != b.shared ? a.shared > b.shared : same_name( a ) && !same_name( b ); } );
    std::map<std::string, int> kept; // Net of the schematic to that of the board.
    std::set<int> used;
    for ( const auto& c : claims )
        if ( !kept.count( c.net ) && !used.count( c.here ) ) kept[c.net] = c.here, used.insert( c.here );

    for ( const auto& [part, pin] : lacking )
        if ( pins[netlist.parts[part].nets.at( pin )] > 1 ) result.lacking.push_back( "pin " + shown( pin ) + " of " + shown( netlist.parts[part].reference ) );

    // Two nets cannot have one name. A net that kept an older name of the board
    // gets its own when another one now needs that name.
    std::set<std::string> asked;
    for ( const auto& [net, count] : pins )
        if ( !kept.count( net ) ) asked.insert( net );
    std::map<std::string, std::string> renamed; // From the older to its own name.
    for ( bool again = true; again; ) {
        again = false;
        for ( const auto& [net, here] : kept ) {
            const auto& old = board.net_names[size_t( here )];
            if ( net.empty() || old == net || ( !asked.count( old ) && !pins.count( old ) ) || !renamed.insert( { old, net } ).second ) continue;
            asked.insert( net );
            again = true;
        }
    }

    const auto pad_node = [&]( int pad ) {
        const auto& p = board.pads[size_t( pad )];
        const auto owner = footprints.find( board.parts[size_t( p.part )].source );
        for ( Node n = owner == footprints.end() ? Node() : owner->second.first(); n; n = n.next() )
            if ( n.position() == p.source && n.list() ) return n;
        return Node();
    };
    std::map<std::string, std::string> words; // For a pad, by net of the schematic.
    std::string fresh;
    const auto net_words = [&]( const std::string& net ) -> std::string {
        if ( net.empty() ) return {};
        const auto known = words.find( net );
        if ( known != words.end() ) return known->second;
        const auto here = kept.find( net );
        const std::string old = here == kept.end() ? net : board.net_names[size_t( here->second )];
        const std::string name = "\"" + escaped( here == kept.end() || renamed.count( old ) ? net : old ) + "\")";
        if ( !last_net ) return words[net] = "(net " + name;
        // A number goes with its net, also when that gets another name.
        const auto number = numbers.find( old );
        if ( number != numbers.end() && ( here != kept.end() || !renamed.count( old ) ) ) return words[net] = "(net " + number->second + " " + name;
        fresh += "\n  (net " + std::to_string( ++highest ) + " " + name;
        return words[net] = "(net " + std::to_string( highest ) + " " + name;
    };
    std::set<size_t> replaced;
    for ( const auto& [net, list] : wanted ) {
        const auto here = kept.find( net );
        for ( const int p : list ) {
            const int now = board.pads[size_t( p )].net;
            if ( here != kept.end() ? now == here->second : now == NO_NET && pins[net] < 2 ) continue; // A pin alone needs no net.
            // Loose pads with one number each have a net of their own on the board.
            if ( now != NO_NET && pins[net] < 2 ) {
                const auto& name = board.net_names[size_t( now )];
                if ( name.size() > net.size() + 1 && !name.compare( 0, net.size() + 1, net + "_" ) && name.find_first_not_of( "0123456789", net.size() + 1 ) == std::string::npos ) continue;
            }
            const Node pad = pad_node( p ), old = pad.find( "net" );
            const auto text = net_words( net );
            if ( !pad || text.empty() ) continue;
            if ( old ) result.edits.push_back( { old.position(), old.end() - old.position(), text } ), replaced.insert( old.position() );
            else result.edits.push_back( { pad.end() - 1, 0, " " + text } );
            ++result.nets;
        }
    }

    // The other places with a name that changes: tracks, vias, areas, pads and the list.
    const std::function<void( Node )> rename = [&]( Node list ) {
        for ( Node n = list.first(); n; n = n.next() ) {
            if ( !n.list() ) continue;
            if ( n.name() != "net" && n.name() != "net_name" ) {
                rename( n );
                continue;
            }
            const Node name = n.at( 2 ) ? n.at( 2 ) : n.at( 1 );
            if ( replaced.count( n.position() ) || !name.quoted() ) continue;
            const auto found = renamed.find( std::string( name.text() ) );
            if ( found != renamed.end() ) result.edits.push_back( { name.position(), quote_after( desk.text(), name.position() ) - name.position(), escaped( found->second ) } );
        }
    };
    const size_t before = result.edits.size();
    if ( !renamed.empty() ) rename( root );
    if ( !result.nets && result.edits.size() > before ) // Only names went to another net.
        for ( const auto& p : board.pads ) result.nets += int( renamed.count( board.net_names[size_t( p.net )] ) );

    // Names and values.
    for ( size_t i = 0; i < netlist.parts.size(); ++i ) {
        if ( on_board[i] == NO_OWNER ) continue;
        const auto& part = netlist.parts[i];
        const auto& here = board.parts[size_t( on_board[i] )];
        const auto owner = footprints.find( here.source );
        if ( owner == footprints.end() ) continue;
        bool changed = false;
        for ( const bool name : { true, false } ) {
            const auto& text = name ? part.reference : part.value;
            if ( shown( text ) == ( name ? here.reference : here.value ) ) continue;
            for ( Node n = owner->second.first(); n; n = n.next() ) {
                const auto kind = n.word( 1 );
                const bool field = n.name() == "property" && kind == ( name ? "Reference" : "Value" ), old = n.name() == "fp_text" && kind == ( name ? "reference" : "value" );
                if ( !field && !old ) continue;
                const Node value = n.at( 2 );
                const size_t end = value.quoted() ? quote_after( desk.text(), value.position() ) : value.position() + value.text().size();
                result.edits.push_back( { value.position(), end - value.position(), value.quoted() ? escaped( text ) : "\"" + escaped( text ) + "\"" } );
                changed = true;
                break;
            }
        }
        result.changed += changed;
    }

    // New parts stand beside the board, in rows.
    std::vector<std::string> guessed;
    std::vector<Package> packages;
    std::vector<Box> cells;
    std::vector<size_t> missing, order;
    for ( size_t i = 0; i < netlist.parts.size(); ++i )
        if ( on_board[i] == NO_OWNER ) {
            order.push_back( missing.size() );
            missing.push_back( i );
            packages.push_back( package_of( netlist.parts[i], guessed ) );
            cells.push_back( cell_of( netlist.parts[i], packages.back() ) );
        }
    if ( !missing.empty() ) {
        std::vector<Point> places( cells.size() );
        pack( cells, order, 50, places );
        Box all = board.extent.empty() ? board.size : board.extent;
        const Point begin{ all.empty() ? 50 : std::ceil( all.x1 ) + 5, all.empty() ? 50 : std::floor( ( board.size.empty() ? all : board.size ).y0 ) };
        Writer writer;
        writer.version = std::atoi( std::string( root.find( "version" ).word( 1 ) ).c_str() );
        std::string text;
        for ( size_t k = 0; k < missing.size(); ++k ) {
            const auto& part = netlist.parts[missing[k]];
            text += ( writer.newer() ? "\n\t" : "\n  " ) + writer.footprint( part, packages[k], { begin.x + places[k].x, begin.y + places[k].y }, [&]( const std::string& pin ) {
                const auto net = part.nets.find( pin );
                return net == part.nets.end() ? std::string() : net_words( net->second );
            } );
        }
        const Node behind = last_footprint ? last_footprint : last_drawing;
        result.edits.push_back( { behind.end(), 0, text } );
        result.added = int( missing.size() );
    }
    if ( !fresh.empty() ) result.edits.push_back( { last_net.end(), 0, fresh } );

    // A logo has nothing to connect, so it is neither missing nor too much.
    const std::set<std::string> left( netlist.left_paths.begin(), netlist.left_paths.end() );
    std::set<std::string> left_names;
    for ( const auto& name : netlist.left_out ) left_names.insert( shown( name ) );
    for ( size_t i = 0; i < board.parts.size(); ++i )
        if ( !taken.count( int( i ) ) && !board.parts[i].path.empty() && !left.count( board.parts[i].path ) && !left_names.count( board.parts[i].reference ) ) result.extra.push_back( board.parts[i].reference );
    if ( !result.extra.empty() ) result.remark = named( result.extra ) + ( result.extra.size() == 1 ? " is" : " are" ) + " not in the schematic any more; to take one off, tap it and press Delete";
    if ( !result.lacking.empty() ) result.remark += ( result.remark.empty() ? "" : ". " ) + ( "There is no pad for " + named( result.lacking ) ) + "; give the part another package in KiCad";
    if ( const auto guess = guess_remark( guessed ); !guess.empty() ) result.remark += ( result.remark.empty() ? "" : ". " ) + guess;
    return result;
}

} // namespace pocketos::koper
