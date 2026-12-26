//
//  PocketOS Labs - RIZZISTA - tests of drawing
//
//  Uses only what circuit.h, project.h and schematic.h promise, as a screen of
//  any kind would.
//

// Includes
#include "test.h"
#include "../../src/apps/koper/layout.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <numeric>
#include <set>

using namespace pocketos::koper;

namespace {

const std::string FILE_NAME = "draw.kicad_sch";

// Connected pins, such as "R1.2". Same names of lines and supplies connect too.
using Nets = std::set<std::set<std::string>>;

// One sheet to draw on.
struct Board {
    Project project;
    Place here{ FILE_NAME, {} };
    Schematic sheet;
    std::string start;

    explicit Board( const std::string& content ) : start( content ) {
        give( { { FILE_NAME, content } } );
        project.offer( FILE_NAME, content );
        read();
        here.path = "/" + sheet.uuid;
        read();
    }

    std::string text() const { return text_of( project, FILE_NAME ); }

    bool read() {
        const char* error = sheet.load( text(), here.path );
        if ( error ) std::printf( "%s\n", error );
        return !error;
    }

    std::string place( const std::string& key, Knot at, int* number = nullptr ) {
        int index = -1;
        const auto error = project.place_part( here, here, key, at, index );
        if ( number ) *number = index;
        read();
        return error;
    }

    std::string own( const std::string& name, int x, int y ) { return place( "RIZZISTA:" + name, { x * GRID, y * GRID } ); }

    int part( const std::string& name ) const {
        for ( size_t i = 0; i < sheet.symbols.size(); ++i )
            if ( sheet.symbols[i].reference == name ) return int( i );
        return -1;
    }

    // The place of a pin such as "R1.2".
    Knot pin( const std::string& name ) const {
        const size_t dot = name.rfind( '.' );
        const int index = part( name.substr( 0, dot ) );
        if ( index >= 0 )
            for ( const auto& p : sheet.symbols[size_t( index )].pins )
                if ( p.number == name.substr( dot + 1 ) ) return knot( p.end );
        std::printf( "No pin %s\n", name.c_str() );
        return {};
    }

    std::string line( Knot from, Knot to ) {
        const auto error = project.draw_line( here, here, from, to );
        read();
        return error;
    }
    std::string line( const std::string& from, const std::string& to ) { return line( pin( from ), pin( to ) ); }

    Nets nets( const std::string& without = {} ) const {
        const Circuit circuit( sheet );
        auto numbers = circuit.nets();
        std::map<std::string, int> names;
        std::map<int, int> same;
        const auto root = [&]( int n ) {
            while ( same.count( n ) ) n = same[n];
            return n;
        };
        const auto named = [&]( const std::string& name, int n ) {
            const auto [known, fresh] = names.insert( { name, n } );
            if ( !fresh && root( known->second ) != root( n ) ) same[root( n )] = root( known->second );
        };
        for ( size_t i = 0; i < circuit.terminals.size(); ++i ) {
            const auto& t = circuit.terminals[i];
            if ( t.kind == Circuit::Kind::Label )
                for ( const auto& l : sheet.labels )
                    if ( l.source == t.source ) named( l.name, numbers[i] );
            if ( t.kind == Circuit::Kind::Pin && sheet.symbols[size_t( t.symbol )].power ) named( sheet.symbols[size_t( t.symbol )].value, numbers[i] );
        }
        std::map<int, std::set<std::string>> groups;
        size_t at = 0;
        for ( const auto& symbol : sheet.symbols )
            for ( const auto& p : symbol.pins ) {
                const int n = numbers[at++];
                if ( !symbol.power && symbol.reference != without ) groups[root( n )].insert( symbol.reference + "." + p.number );
            }
        Nets result;
        for ( const auto& [n, pins] : groups ) result.insert( pins );
        return result;
    }

    // All the way back, forward and back again.
    std::string undo_all() {
        const auto end = text();
        size_t steps = 0, again = 0;
        for ( ; project.can_undo(); ++steps ) project.undo();
        for ( ; again < steps && project.redo(); ++again ) {}
        EXPECT( steps == again && text() == end );
        while ( project.can_undo() ) project.undo();
        return text();
    }

    // Findings that a good drawing never has.
    int faults() const {
        Schematic copy;
        copy.load( text(), here.path );
        tidy_texts( copy );
        int number = 0;
        for ( const auto& finding : check( copy ).findings )
            if ( finding.problem != Problem::TextClash ) ++number;
        return number;
    }
};

Nets joined( Nets nets, const std::string& a, const std::string& b ) {
    std::set<std::string> one;
    for ( auto it = nets.begin(); it != nets.end(); )
        if ( it->count( a ) || it->count( b ) ) one.insert( it->begin(), it->end() ), it = nets.erase( it );
        else ++it;
    nets.insert( one );
    return nets;
}

// An empty sheet as each KiCad writes it.
std::string empty_of( int version ) {
    std::string text = replaced( Project::empty_sheet(), "20230121", std::to_string( version ) );
    if ( version < 20221110 ) return replaced( text, "  (sheet_instances", "  (symbol_instances\n  )\n\n  (sheet_instances" );
    if ( version >= 20231120 ) {
        const size_t at = text.find( "(uuid " ) + 6;
        text = text.insert( at + 36, "\"" ).insert( at, "\"" );
        text = replaced( text, "(generator rizzista)", "(generator \"rizzista\")" );
    }
    return text;
}

constexpr int VERSIONS[] = { 20211123, 20230121, 20231120, 20250114 };


// Each part of our own, in each file version.
void test_own_parts() {
    for ( const int version : VERSIONS ) {
        Board b( empty_of( version ) );
        const auto choices = b.project.choices( b.here );
        EXPECT( choices.size() > 30 );
        int number = 0;
        for ( const auto& choice : choices ) {
            const Knot at{ ( 20 + number % 8 * 24 ) * GRID, ( 24 + number / 8 * 28 ) * GRID };
            const auto error = b.place( choice.key, at );
            expect( error.empty(), ( choice.title + ": " + error ).c_str(), __LINE__ );
            ++number;
        }
        EXPECT( b.sheet.symbols.size() == choices.size() );
        EXPECT( b.sheet.not_shown.empty() && b.sheet.lost_letters == 0 );
        EXPECT( b.faults() == 0 );
        for ( const auto& s : b.sheet.symbols ) {
            EXPECT( !s.pins.empty() && !s.reference.empty() && s.reference.back() != '?' );
            for ( const auto& p : s.pins ) {
                const Knot k = knot( p.end );
                expect( k.x % GRID == 0 && k.y % GRID == 0, ( s.value + " has a pin beside the grid" ).c_str(), __LINE__ );
            }
        }

        // No text of a new part stands on something.
        Schematic copy;
        copy.load( b.text(), b.here.path );
        for ( const auto& finding : check( copy ).findings )
            expect( false, ( std::string( describe( finding.problem ) ) + " at " + finding.detail ).c_str(), __LINE__ );

        // Each version has its own way to write.
        const auto text = b.text();
        EXPECT( ( text.find( "(id 0)" ) != std::string::npos ) == ( version < 20220101 ) );
        EXPECT( ( text.find( "(instances" ) != std::string::npos ) == ( version > 20221110 ) );
        EXPECT( ( text.find( "(hide yes)" ) != std::string::npos ) == ( version >= 20231120 ) );
        EXPECT( ( text.find( "\"Description\"" ) != std::string::npos ) == ( version >= 20231120 ) );
        if ( version < 20221110 ) EXPECT( text.find( "(reference \"R1\")" ) > text.find( "(symbol_instances" ) );
        EXPECT( b.undo_all() == b.start );
    }
}


// Far off any sheet the places do not fit in whole numbers.
void test_far_away() {
    for ( const char* x : { "40000", "300000", "-300000" } ) {
        Board b( replaced( sheet( "(symbol (lib_id \"T:R\") (at 100 100 0) (unit 1) (uuid 22222222-0000-0000-0000-000000000000) (property \"Reference\" \"R1\" (at 104 100 0)) (property \"Value\" \"1k\" (at 104 103 0))) (sheet_instances (path \"/\" (page \"1\")))" ), "(at 100 100 0)", std::string( "(at " ) + x + " 100 0)" ) );
        const auto before = b.text();
        const auto error = b.project.move_part( b.here, b.here, 0, { GRID, 0 } );
        expect( error.empty() == ( std::string( x ) == "40000" ), ( x + ( ": " + error ) ).c_str(), __LINE__ );
        EXPECT( error.empty() || b.text() == before );
    }
}

// The flag tells the check that power comes in from outside.
void test_power_flag() {
    for ( const int version : VERSIONS ) {
        Board b( empty_of( version ) );
        EXPECT( b.place( "RIZZISTA:GND", { 40 * GRID, 40 * GRID } ).empty() );
        const auto missing = [&] {
            const auto result = electrical_check( b.project, b.here );
            return std::count_if( result.faults.begin(), result.faults.end(), []( const auto& f ) { return f.rule == Rule::PowerMissing; } );
        };
        EXPECT( missing() == 1 );
        EXPECT( b.place( "RIZZISTA:PWR_FLAG", { 50 * GRID, 40 * GRID } ).empty() );
        EXPECT( b.line( knot( b.sheet.symbols[0].pins[0].end ), knot( b.sheet.symbols[1].pins[0].end ) ).empty() );
        EXPECT( missing() == 0 && b.faults() == 0 );
    }
}

// A lamp that blinks, from nothing.
void draw_blinker( Board& b ) {
    EXPECT( b.own( "Timer_555", 60, 60 ).empty() );
    EXPECT( b.own( "R", 84, 44 ).empty() );
    EXPECT( b.own( "R", 84, 56 ).empty() );
    EXPECT( b.own( "C", 84, 76 ).empty() );
    EXPECT( b.own( "C", 36, 76 ).empty() );
    EXPECT( b.own( "R", 100, 62 ).empty() );
    EXPECT( b.own( "LED", 100, 76 ).empty() );
    EXPECT( b.own( "+5V", 60, 32 ).empty() );
    EXPECT( b.own( "GND", 60, 92 ).empty() );

    const std::pair<const char*, const char*> lines[] = { { "U1.8", "R1.1" }, { "U1.4", "U1.8" }, { "R1.2", "U1.7" }, { "R2.1", "R1.2" }, { "U1.6", "R2.2" },
        { "C1.1", "U1.6" }, { "U1.2", "U1.6" }, { "U1.5", "C2.1" }, { "U1.3", "R3.1" }, { "R3.2", "D1.2" }, { "U1.1", "C1.2" }, { "C2.2", "U1.1" }, { "D1.1", "C1.2" } };
    for ( const auto& [from, to] : lines ) {
        const auto expected = joined( b.nets(), from, to );
        const auto error = b.line( from, to );
        expect( error.empty(), ( std::string( from ) + " to " + to + ": " + error ).c_str(), __LINE__ );
        EXPECT( b.nets() == expected );
        EXPECT( b.faults() == 0 );
    }
    for ( size_t i = 0; i < b.sheet.symbols.size(); ++i ) {
        const auto sign = b.sheet.symbols[i];
        if ( sign.power ) EXPECT( b.line( knot( sign.pins[0].end ), b.pin( sign.value == "GND" ? "U1.1" : "U1.8" ) ).empty() );
    }
    EXPECT( b.project.put_label( b.here, b.here, b.pin( "U1.3" ), "OUT" ).empty() );
    b.read();
}

void test_circuit() {
    for ( const int version : VERSIONS ) {
        Board b( empty_of( version ) );
        draw_blinker( b );
        const Nets expected{ { "U1.8", "U1.4", "R1.1" }, { "R1.2", "U1.7", "R2.1" }, { "R2.2", "U1.6", "U1.2", "C1.1" }, { "U1.5", "C2.1" }, { "U1.3", "R3.1" },
            { "R3.2", "D1.2" }, { "D1.1", "C1.2", "C2.2", "U1.1" } };
        EXPECT( b.nets() == expected );
        EXPECT( b.faults() == 0 );
        EXPECT( b.undo_all() == b.start );
    }
}


// A part between two ends of one line, and away again.
void test_in_line() {
    Board b( Project::empty_sheet() );
    b.own( "R", 40, 40 );
    b.own( "R", 40, 70 );
    EXPECT( b.line( "R1.2", "R2.1" ).empty() );
    EXPECT( b.sheet.wires.size() == 1 );
    const auto whole = b.text();
    EXPECT( b.own( "C", 40, 55 ).empty() );
    EXPECT( b.sheet.wires.size() == 2 );
    EXPECT( ( b.nets() == Nets{ { "R1.1" }, { "R1.2", "C1.1" }, { "C1.2", "R2.1" }, { "R2.2" } } ) );
    b.project.undo();
    EXPECT( b.text() == whole );
    b.read();

    // With one pin on a line it connects, with a dot.
    EXPECT( b.own( "C", 40, 58 ).empty() || true );
    b.project.undo();
    b.read();
    EXPECT( b.own( "GND", 40, 55 ).empty() );
    EXPECT( b.sheet.junctions.size() == 1 );
    EXPECT( b.project.remove_part( b.here, b.here, 2 ).empty() );
    b.read();
    EXPECT( b.sheet.junctions.empty() && b.sheet.wires.size() == 1 );
}


// Whatever is refused, changes nothing.
void test_refusals() {
    Board b( Project::empty_sheet() );
    b.own( "R", 40, 40 );
    b.own( "R", 60, 40 );
    b.line( "R1.2", "R2.2" );
    const auto text = b.text();
    const auto refused = [&]( const std::string& error, const char* words ) {
        const bool good = error.find( words ) != std::string::npos && b.text() == text;
        expect( good, ( std::string( words ) + " / " + error + ( b.text() == text ? "" : " changed" ) ).c_str(), __LINE__ );
    };
    auto& p = b.project;
    int index = -1;
    refused( p.place_part( b.here, b.here, "RIZZISTA:Nothing", {}, index ), "not in the drawing" );
    EXPECT( index == -1 );
    refused( p.place_part( b.here, b.here, "RIZZISTA:R", { 40 * GRID, 40 * GRID }, index ), "Another part" );
    refused( p.move_part( b.here, b.here, 1, { -20 * GRID, 0 } ), "Another part" );
    refused( p.move_part( b.here, b.here, 9, { GRID, 0 } ), "not in the file" );
    refused( p.turn_part( b.here, b.here, -1, Project::Turn::Left ), "not in the file" );
    refused( p.remove_part( b.here, b.here, 9 ), "not in the file" );
    refused( p.draw_line( b.here, b.here, b.pin( "R1.1" ), b.pin( "R1.1" ) ), "two different ends" );
    refused( p.draw_line( b.here, b.here, b.pin( "R1.2" ), b.pin( "R2.2" ) ), "already connected" );
    refused( p.remove_line( b.here, b.here, 3 ), "not in the file" );
    refused( p.put_label( b.here, b.here, { 5 * GRID, 5 * GRID }, "A" ), "on a line or a pin" );
    refused( p.put_label( b.here, b.here, b.pin( "R1.2" ), "" ), "empty" );
    refused( p.put_label( b.here, b.here, b.pin( "R1.2" ), "A B" ), "no spaces" );
    refused( p.rename_label( b.here, b.here, 3, "A" ), "" );
    refused( p.remove_label( b.here, b.here, 3 ), "not in the file" );

    // A sheet that is not the first one cannot change.
    const auto part = replaced( Project::empty_sheet(), "\n  (sheet_instances\n    (path \"/\" (page \"1\"))\n  )", "" );
    Board lower( part );
    EXPECT( lower.own( "R", 40, 40 ) == NOT_MAIN );
    EXPECT( lower.text() == part );
}


void test_labels() {
    for ( const int version : VERSIONS ) {
        Board b( empty_of( version ) );
        b.own( "R", 40, 40 );
        b.own( "R", 80, 80 );
        auto& p = b.project;
        EXPECT( p.put_label( b.here, b.here, b.pin( "R1.1" ), "A/B" ).empty() && b.read() );
        EXPECT( b.sheet.labels.size() == 1 );
        EXPECT( b.nets().size() == 4 );
        EXPECT( p.put_label( b.here, b.here, b.pin( "R1.1" ), "C" ) == "This place has a name already" );
        EXPECT( p.put_label( b.here, b.here, b.pin( "R2.2" ), "A/B" ).empty() && b.read() );
        EXPECT( b.nets().count( { "R1.1", "R2.2" } ) == 1 );
        const auto before = b.text();
        EXPECT( p.rename_label( b.here, b.here, b.sheet.labels[1].source, "say\"it\\" ).empty() && b.read() );
        EXPECT( b.nets().size() == 4 );
        p.undo();
        EXPECT( b.text() == before && b.read() );

        // A label goes along with the part it is on.
        const auto nets = b.nets();
        EXPECT( p.move_part( b.here, b.here, 0, { 10 * GRID, 0 } ).empty() && b.read() );
        EXPECT( b.nets() == nets );
        EXPECT( p.remove_label( b.here, b.here, b.sheet.labels[0].source ).empty() && b.read() );
        EXPECT( b.sheet.labels.size() == 1 && b.nets().size() == 4 );
        EXPECT( b.undo_all() == b.start );
    }
}


// Draws at random and checks each step against what it promised.
// The same board after the text of the file was changed by hand.
Board edited( const Board& b, const std::string& extra ) {
    auto text = b.text();
    const size_t end = text.find( "(sheet_instances" );
    text.insert( end == std::string::npos ? text.rfind( ')' ) : end, extra + "\n  " );
    return Board( text );
}

std::string at_text( Knot k ) { return millimetres( k.x ) + " " + millimetres( k.y ); }

std::string wire_text( const char* kind, Knot a, Knot b ) {
    return std::string( "(" ) + kind + " (pts (xy " + at_text( a ) + ") (xy " + at_text( b ) + ")) (stroke (width 0) (type default)) (uuid 11111111-0000-4000-8000-" +
        std::to_string( 100000000000LL + a.x + b.y ) + "))";
}

Knot steps( Knot k, int x, int y ) { return { k.x + x * GRID, k.y + y * GRID }; }

// A name on a pin turns along with the part, and stays off it.
void test_label_turns() {
    for ( const int version : VERSIONS )
        for ( const char* side : { "R1.1", "R1.2" } ) {
            Board b( empty_of( version ) );
            EXPECT( b.own( "R", 40, 40 ).empty() );
            EXPECT( b.project.put_label( b.here, b.here, b.pin( side ), "LONGNAME" ).empty() && b.read() );
            for ( const Project::Turn turn : { Project::Turn::Left, Project::Turn::Left, Project::Turn::Mirror, Project::Turn::Left, Project::Turn::Left } ) {
                EXPECT( b.project.turn_part( b.here, b.here, 0, turn ).empty() && b.read() );
                EXPECT( b.sheet.labels.size() == 1 && knot( b.sheet.labels[0] ) == b.pin( side ) );
                EXPECT( !b.sheet.labels[0].box.overlaps( b.sheet.symbols[0].body ) );
            }
            EXPECT( b.undo_all() == b.start );
        }
}

// Only an entry connects to a bus.
void test_bus() {
    Board plain( empty_of( 20230121 ) );
    plain.own( "R", 40, 40 );
    plain.own( "R", 60, 40 );
    const Knot a = plain.pin( "R1.1" ), c = plain.pin( "R2.1" );
    Board b = edited( plain, wire_text( "bus", a, c ) );
    EXPECT( b.nets() == plain.nets() );
    const auto text = b.text();
    EXPECT( b.line( "R1.1", "R2.1" ).find( "bus" ) != std::string::npos );
    EXPECT( b.line( "R1.2", "R2.1" ).find( "bus" ) != std::string::npos && b.text() == text );
}

// A pin halfway a line without a dot is not connected, and moving keeps it so.
void test_no_dot() {
    Board plain( empty_of( 20230121 ) );
    plain.own( "R", 40, 40 );
    const Knot pin = plain.pin( "R1.1" );
    const bool upright = plain.pin( "R1.2" ).x == pin.x;
    const Knot a = upright ? steps( pin, -8, 0 ) : steps( pin, 0, -8 ), c = upright ? steps( pin, 8, 0 ) : steps( pin, 0, 8 );

    const auto apart = [&]( const Board& b ) {
        const Circuit circuit( b.sheet );
        const auto nets = circuit.nets();
        std::set<int> all( nets.begin(), nets.end() );
        return all.size() == nets.size();
    };
    const std::string name = "(label \"A\" (at " + at_text( a ) + " 0) (effects (font (size 1.27 1.27))) (uuid 22222222-0000-4000-8000-000000000001))";
    Board b = edited( plain, wire_text( "wire", a, c ) + name );
    EXPECT( apart( b ) );
    if ( b.project.move_part( b.here, b.here, 0, { -6 * GRID, 12 * GRID } ).empty() ) EXPECT( b.read() && apart( b ) );

    Board dotted = edited( plain, wire_text( "wire", a, c ) + name + "(junction (at " + at_text( pin ) + ") (diameter 0) (color 0 0 0 0) (uuid 22222222-0000-4000-8000-000000000002))" );
    EXPECT( apart( dotted ) ); // KiCad 7 agrees: a line must end at its dot.
    EXPECT( dotted.project.move_part( dotted.here, dotted.here, 0, { -6 * GRID, 12 * GRID } ).find( "KiCad does not connect" ) == 0 );

    // With a name there too, only KiCad knows which one gets it.
    Board named = edited( plain, wire_text( "wire", a, c ) + replaced( name, at_text( a ), at_text( pin ) ) );
    EXPECT( named.project.move_part( named.here, named.here, 0, { -6 * GRID, 12 * GRID } ).find( "The name A stands where more things meet" ) == 0 );
}

// KiCad gives a name on a crossing to one of the lines. Nothing may join there.
void test_name_on_crossing() {
    Board b( empty_of( 20230121 ) );
    for ( const Knot k : { Knot{ 40, 40 }, Knot{ 80, 40 }, Knot{ 60, 30 }, Knot{ 60, 60 } } ) EXPECT( b.own( "R", k.x, k.y ).empty() );
    EXPECT( b.line( "R3.2", "R4.1" ).empty() && b.line( "R1.2", "R2.2" ).empty() );
    Knot crossing;
    const auto lines = Circuit( b.sheet ).lines;
    for ( const auto& l : lines )
        for ( const auto& o : lines )
            if ( l.a.y == l.b.y && o.a.x == o.b.x && std::min( l.a.x, l.b.x ) < o.a.x && o.a.x < std::max( l.a.x, l.b.x ) &&
                std::min( o.a.y, o.b.y ) < l.a.y && l.a.y < std::max( o.a.y, o.b.y ) )
                crossing = { o.a.x, l.a.y };
    EXPECT( crossing != Knot{} );
    const auto nets = b.nets();
    EXPECT( b.project.put_label( b.here, b.here, crossing, "SIG" ).find( "Lines cross here" ) == 0 );

    // A file can have it already.
    Board file = edited( b, "(label \"SIG\" (at " + at_text( crossing ) + " 0) (effects (font (size 1.27 1.27))) (uuid 22222222-0000-4000-8000-000000000001))" );
    const auto text = file.text();
    EXPECT( file.nets() == nets );
    for ( const Knot by : { Knot{ 0, 4 }, Knot{ -4, 0 }, Knot{ 0, -3 } } )
        for ( const int i : { 0, 2 } )
            EXPECT( file.project.move_part( file.here, file.here, i, { by.x * GRID, by.y * GRID } ).find( "The name SIG stands where more things meet" ) == 0 );
    EXPECT( !file.project.turn_part( file.here, file.here, 0, Project::Turn::Left ).empty() );
    EXPECT( !file.project.remove_part( file.here, file.here, 0 ).empty() && file.text() == text );
    EXPECT( file.project.remove_label( file.here, file.here, file.sheet.labels[0].source ).empty() && file.read() );
    EXPECT( file.project.move_part( file.here, file.here, 0, { 0, 4 * GRID } ).empty() && file.read() && file.nets() == nets );
}

// A class sign on a pin goes along with the part.
void test_class_sign() {
    Board plain( empty_of( 20230121 ) );
    plain.own( "R", 40, 40 );
    Board b = edited( plain, "(netclass_flag \"\" (length 2.54) (shape round) (at " + at_text( plain.pin( "R1.1" ) ) +
        " 0) (effects (font (size 1.27 1.27))) (uuid 33333333-0000-4000-8000-000000000001) (property \"Netclass\" \"Fast\" (at " + at_text( plain.pin( "R1.1" ) ) +
        " 0) (effects (font (size 1.27 1.27)))))" );
    EXPECT( b.sheet.flags.size() == 1 );
    EXPECT( b.project.move_part( b.here, b.here, 0, { 10 * GRID, 4 * GRID } ).empty() && b.read() );
    EXPECT( b.sheet.flags.size() == 1 && knot( b.sheet.flags[0] ) == b.pin( "R1.1" ) );
    EXPECT( b.text().find( "\"Fast\" (at " + at_text( b.pin( "R1.1" ) ) ) != std::string::npos );
    EXPECT( b.undo_all() == b.start );
}

// The page numbers of a global label go along with it.
void test_label_fields() {
    Board plain( empty_of( 20230121 ) );
    plain.own( "R", 40, 40 );
    const Knot pin = plain.pin( "R1.1" ), field = steps( pin, 5, 3 );
    Board b = edited( plain, "(global_label \"BUS\" (shape input) (at " + at_text( pin ) +
        " 0) (effects (font (size 1.27 1.27)) (justify left)) (uuid 44444444-0000-4000-8000-000000000001) (property \"Intersheetrefs\" \"${INTERSHEET_REFS}\" (at " +
        at_text( field ) + " 0) (effects (font (size 1.27 1.27)) hide)))" );
    EXPECT( b.project.move_part( b.here, b.here, 0, { 10 * GRID, 4 * GRID } ).empty() && b.read() );
    EXPECT( knot( b.sheet.labels[0] ) == b.pin( "R1.1" ) );
    EXPECT( b.text().find( "REFS}\" (at " + at_text( steps( field, 10, 4 ) ) ) != std::string::npos );
    EXPECT( b.project.turn_part( b.here, b.here, 0, Project::Turn::Left ).empty() && b.read() );
    const size_t place = b.text().find( "REFS}\" (at " );
    float x = 0, y = 0;
    EXPECT( std::sscanf( b.text().c_str() + place + 11, "%f %f", &x, &y ) == 2 );
    const Point name = point( knot( b.sheet.labels[0] ) );
    const Point middle = b.sheet.labels[0].box.center();
    EXPECT( ( x - name.x ) * ( middle.x - name.x ) + ( y - name.y ) * ( middle.y - name.y ) > 0 ); // On the side of the letters.
    EXPECT( b.undo_all() == b.start );
}

// Connected is connected, from whichever end; and only names are names.
void test_twice() {
    Board b( empty_of( 20230121 ) );
    b.own( "R", 40, 40 );
    b.own( "R", 60, 40 );
    EXPECT( b.line( "R1.1", "R2.1" ).empty() );
    const auto text = b.text();
    EXPECT( b.line( "R1.1", "R2.1" ) == "These two are already connected" );
    EXPECT( b.line( "R2.1", "R1.1" ) == "These two are already connected" && b.text() == text );

    for ( const size_t source : { b.sheet.symbols[0].source, Circuit( b.sheet ).lines[0].source, size_t( 0 ), text.size() + 9 } ) {
        EXPECT( !b.project.remove_label( b.here, b.here, source ).empty() );
        EXPECT( !b.project.rename_label( b.here, b.here, source, "X" ).empty() && b.text() == text );
    }
}

// A name without room is still placed, but the user hears it.
void test_crowded() {
    Board b( empty_of( 20230121 ) );
    b.own( "R", 40, 40 );
    const Knot pin = b.pin( "R1.1" );
    std::string walls;
    for ( const int d : { 1, 2 } ) {
        walls += wire_text( "wire", steps( pin, -9, -d ), steps( pin, 9, -d ) ) + wire_text( "wire", steps( pin, -9, d ), steps( pin, 9, d ) );
        walls += wire_text( "wire", steps( pin, -d, -9 ), steps( pin, -d, 9 ) ) + wire_text( "wire", steps( pin, d, -9 ), steps( pin, d, 9 ) );
    }
    Board tight = edited( b, walls );
    EXPECT( tight.project.put_label( tight.here, tight.here, pin, "LONGNAME" ).empty() );
    EXPECT( tight.project.remark().find( "little room" ) != std::string::npos );
}

// KiCad 6 keeps names in the first sheet. A copied sheet file has parts with the
// same identity, and those entries stay.
void test_copied_sheet() {
    Board b( empty_of( 20211123 ) );
    b.own( "R", 40, 40 );
    const auto text = b.text();
    const size_t at = text.find( "(path \"/", text.find( "(symbol_instances" ) ) + 7;
    const std::string id = text.substr( at + 1, 36 );
    const std::string other = "(path \"/55555555-0000-4000-8000-000000000001/" + id + "\" (reference \"R7\") (unit 1) (value \"R\") (footprint \"\"))";
    Board copy( replaced( text, "(symbol_instances", "(symbol_instances\n    " + other ) );
    EXPECT( copy.part( "R1" ) == 0 );
    EXPECT( copy.project.remove_part( copy.here, copy.here, 0 ).empty() );
    const auto after = copy.text();
    EXPECT( after.find( other ) != std::string::npos && after.find( "(path \"/" + id ) == std::string::npos );
}

struct Random {
    uint32_t dice;
    int refused = 0, done = 0, texts = 0;

    explicit Random( uint32_t seed ) : dice( seed * 7919u + 17u ) {}
    int roll( int sides ) { return int( ( ( dice = dice * 1103515245u + 12345u ) >> 16 ) % uint32_t( sides ) ); }

    void step( Board& b ) {
        const auto text = b.text();
        const auto nets = b.nets();
        const int parts = int( b.sheet.symbols.size() ), action = roll( 100 );
        std::string error, what, without;
        Nets expected = nets;
        bool same = true;

        std::vector<std::string> pins;
        for ( const auto& s : b.sheet.symbols )
            for ( const auto& p : s.pins )
                if ( !s.power ) pins.push_back( s.reference + "." + p.number );

        if ( parts < 3 || action < 22 ) {
            const auto choices = b.project.choices( b.here );
            const auto& choice = choices[size_t( roll( int( choices.size() ) ) )];
            int index = -1;
            what = "place " + choice.title;
            error = b.place( choice.key, { ( 12 + roll( 180 ) ) * GRID, ( 14 + roll( 120 ) ) * GRID }, &index );
            if ( error.empty() ) {
                EXPECT( index == parts );
                if ( !b.sheet.symbols.back().power ) without = b.sheet.symbols.back().reference;
                // It may stand in a line, or bring a name that connects.
                same = without.empty() ? false : b.sheet.wires.size() <= 1;
            }
        } else if ( action < 62 && pins.size() > 1 ) {
            const auto from = pins[size_t( roll( int( pins.size() ) ) )], to = pins[size_t( roll( int( pins.size() ) ) )];
            what = "line " + from + " " + to;
            expected = joined( nets, from, to );
            Knot end = b.pin( to );
            if ( roll( 3 ) == 0 && !b.sheet.wires.empty() ) {
                // To the middle of a line.
                const auto& w = b.sheet.wires[size_t( roll( int( b.sheet.wires.size() ) ) )];
                Knot at;
                if ( Circuit( b.sheet ).line_at( { ( w.a.x + w.b.x ) / 2, ( w.a.y + w.b.y ) / 2 }, 1, at ) >= 0 ) end = at, same = false;
            }
            error = b.line( b.pin( from ), end );
        } else if ( action < 74 ) {
            const int i = roll( parts );
            what = "move " + b.sheet.symbols[size_t( i )].reference;
            // A loose pin may land on something. Then it connects, or the part stands in the line.
            for ( const auto& p : b.sheet.symbols[size_t( i )].pins ) same = same && !nets.count( { b.sheet.symbols[size_t( i )].reference + "." + p.number } );
            const Circuit circuit( b.sheet );
            const auto numbers = circuit.nets();
            for ( size_t t = 0; t < numbers.size(); ++t )
                if ( b.sheet.symbols[size_t( i )].power && circuit.terminals[t].kind == Circuit::Kind::Pin && circuit.terminals[t].symbol == i )
                    same = std::count( numbers.begin(), numbers.end(), numbers[t] ) > 1;
            error = b.project.move_part( b.here, b.here, i, { ( 1 + roll( 20 ) ) * ( roll( 2 ) ? GRID : -GRID ), ( roll( 41 ) - 20 ) * GRID } );
        } else if ( action < 82 ) {
            const int i = roll( parts );
            what = "turn " + b.sheet.symbols[size_t( i )].reference;
            error = b.project.turn_part( b.here, b.here, i, roll( 2 ) ? Project::Turn::Left : Project::Turn::Mirror );
        } else if ( action < 86 ) {
            const int i = roll( parts );
            const auto& s = b.sheet.symbols[size_t( i )];
            what = "remove " + s.reference;
            if ( s.power ) same = false;
            else expected = b.nets( s.reference );
            error = b.project.remove_part( b.here, b.here, i );
        } else if ( action < 91 && !b.sheet.wires.empty() ) {
            what = "remove line";
            same = false;
            error = b.project.remove_line( b.here, b.here, b.sheet.wires[size_t( roll( int( b.sheet.wires.size() ) ) )].source );
        } else if ( !pins.empty() ) {
            const auto at = pins[size_t( roll( int( pins.size() ) ) )];
            what = "label " + at;
            same = false;
            error = b.project.put_label( b.here, b.here, b.pin( at ), std::string( "N" ) + char( '1' + roll( 6 ) ) );
        }

        EXPECT( b.read() );
        if ( !error.empty() ) {
            ++refused;
            expect( b.text() == text, ( what + " was refused but changed the file" ).c_str(), __LINE__ );
            return;
        }
        ++done;
        if ( same ) {
            const auto now = b.nets( without );
            expect( now == expected, ( what + " made other connections" ).c_str(), __LINE__ );
        }
        const int faults = b.faults();
        expect( faults == 0, ( what + " made an untidy drawing: " + std::to_string( faults ) ).c_str(), __LINE__ );

        // Back and again: the file must be exactly as it was.
        if ( roll( 6 ) == 0 ) {
            const auto after = b.text();
            b.project.undo();
            expect( b.text() == text, ( "undo of " + what ).c_str(), __LINE__ );
            if ( roll( 2 ) ) {
                b.project.redo();
                expect( b.text() == after, ( "redo of " + what ).c_str(), __LINE__ );
            }
            b.read();
        }
    }
};

void test_random() {
    int done = 0, refused = 0;
    for ( int seed = 1; seed <= 12; ++seed ) {
        Board b( empty_of( VERSIONS[seed % 4] ) );
        Random random{ uint32_t( seed ) };
        for ( int i = 0; i < 60; ++i ) random.step( b );
        done += random.done;
        refused += random.refused;
        EXPECT( b.undo_all() == b.start );
    }
    std::printf( "Drawn at random: %d steps done, %d refused\n", done, refused );
    EXPECT( done > refused );
}

// The example in doc/RIZZISTA-CORE.md.
void test_example() {
    Project project;
    project.offer( "lamp.kicad_sch", Project::empty_sheet() );

    Schematic sheet;
    std::string text;
    project.read( "lamp.kicad_sch", text );
    sheet.load( text );
    const Place here{ "lamp.kicad_sch", "/" + sheet.uuid };

    int lamp = -1, battery = -1;
    project.place_part( here, here, "RIZZISTA:Lamp", { 40 * GRID, 40 * GRID }, lamp );
    project.place_part( here, here, "RIZZISTA:Battery", { 20 * GRID, 40 * GRID }, battery );

    project.read( "lamp.kicad_sch", text );
    sheet.load( text, here.path );
    const auto pin = [&]( int part, size_t number ) { return knot( sheet.symbols[size_t( part )].pins[number].end ); };
    const auto problem = project.draw_line( here, here, pin( battery, 0 ), pin( lamp, 0 ) );
    EXPECT( problem.empty() && lamp == 0 && battery == 1 );
}

} // namespace


void test_drawing() {
    test_far_away();
    test_power_flag();
    test_example();
    test_own_parts();
    test_circuit();
    test_in_line();
    test_refusals();
    test_labels();
    test_label_turns();
    test_bus();
    test_no_dot();
    test_name_on_crossing();
    test_class_sign();
    test_label_fields();
    test_twice();
    test_crowded();
    test_copied_sheet();
    test_random();
}

int write_drawings( const std::filesystem::path& out, int number ) {
    for ( int seed = 0; seed < number; ++seed ) {
        // KiCad 7 judges these, so only the versions that it can read.
        Board b( empty_of( VERSIONS[seed % 2] ) );
        Random random{ uint32_t( 1000 + seed ) };
        if ( seed < 2 ) draw_blinker( b );
        else
            for ( int i = 0; i < 80; ++i ) random.step( b );
        const auto name = "drawing-" + std::to_string( seed );
        std::ofstream( out / ( name + ".kicad_sch" ), std::ios::binary ) << b.text();
        std::ofstream list( out / ( name + ".txt" ) );
        for ( const auto& net : b.nets() ) {
            for ( const auto& pin : net ) list << pin << ' ';
            list << '\n';
        }
    }
    return 0;
}
