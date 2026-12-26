//
//  PocketOS Labs - RIZZISTA - tests for a board from a schematic
//

// Includes
#include "test.h"

#include "../../src/apps/koper/make_board.h"
#include "../../src/apps/koper/packages.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace pocketos::koper;

namespace {

constexpr const char* SHEET = "lights.kicad_sch";
constexpr const char* BOARD = "lights.kicad_pcb";

DeskPointer desk_of( const std::string& text ) {
    auto desk = std::make_shared<Desk>();
    const char* error = desk->open( text, {} );
    if ( error ) std::printf( "%s\n", error );
    return error ? nullptr : desk;
}

Netlist netlist_in( const Project& project, const char* file = SHEET ) {
    Schematic top;
    EXPECT( top.load( text_of( project, file ) ) == nullptr );
    return netlist_of( project, { file, "/" + top.uuid } );
}

// Copper apart, holes inside their pads, everything inside its room.
// A chip can have more legs than the schematic uses.
void good( const Package& p, const std::vector<std::string>& pins ) {
    expect( p.pads.size() >= pins.size(), p.name.c_str(), __LINE__ );
    for ( const auto& pin : pins ) expect( std::any_of( p.pads.begin(), p.pads.end(), [&]( const auto& pad ) { return pad.number == pin; } ), p.name.c_str(), __LINE__ );
    for ( size_t i = 0; i < p.pads.size(); ++i ) {
        const auto& a = p.pads[i];
        const Box box{ a.at.x - a.width / 2, a.at.y - a.height / 2, a.at.x + a.width / 2, a.at.y + a.height / 2 };
        expect( a.drill == 0 || !a.plated || std::min( a.width, a.height ) >= a.drill + 0.3f, p.name.c_str(), __LINE__ );
        expect( p.surface == ( a.drill == 0 ), p.name.c_str(), __LINE__ );
        expect( p.room.contains( { box.x0, box.y0 } ) && p.room.contains( { box.x1, box.y1 } ), p.name.c_str(), __LINE__ );
        for ( size_t k = 0; k < i; ++k ) {
            const auto& b = p.pads[k];
            const float dx = std::fabs( a.at.x - b.at.x ) - ( a.width + b.width ) / 2, dy = std::fabs( a.at.y - b.at.y ) - ( a.height + b.height ) / 2;
            expect( std::max( dx, dy ) >= 0.2f && a.number != b.number, p.name.c_str(), __LINE__ );
        }
    }
    for ( const auto& l : p.lines ) expect( p.room.grown( 0.01f ).contains( l.a ) && p.room.grown( 0.01f ).contains( l.b ), p.name.c_str(), __LINE__ );
}

std::vector<std::string> pins( int number ) {
    std::vector<std::string> all;
    for ( int i = 1; i <= number; ++i ) all.push_back( std::to_string( i ) );
    return all;
}

void test_packages() {
    struct {
        const char* name;
        int pins;
    } const known[] = { { "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal", 2 }, { "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm", 2 },
        { "Capacitor_THT:CP_Radial_D5.0mm_P2.00mm", 2 }, { "LED_THT:LED_D5.0mm", 2 }, { "Package_TO_SOT_THT:TO-92_Inline", 3 }, { "Package_TO_SOT_THT:TO-220-3_Vertical", 3 },
        { "Package_DIP:DIP-8_W7.62mm", 8 }, { "Package_DIP:DIP-40_W15.24mm", 40 }, { "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", 8 },
        { "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical", 4 }, { "Resistor_SMD:R_0805_2012Metric", 2 }, { "Resistor_SMD:R_0402_1005Metric", 2 } };
    for ( const auto& k : known ) {
        const auto p = package_for( k.name, "R", pins( k.pins ) );
        good( p, pins( k.pins ) );
        expect( p.pads.size() == size_t( k.pins ), k.name, __LINE__ );
        expect( p.known, k.name, __LINE__ );
    }

    // Any number of pins gets something that fits, whatever the name says.
    for ( const char* name : { "", "Nonsense", "Package_DIP:DIP-8_W7.62mm", "Package_DIP:DIP-99999999999_W1e9mm", "R_Axial_L-5mm_D0mm_P0mm", "PinHeader_1x-3_P0.00mm", ":::", "LED_D1e30mm" } )
        for ( const int number : { 1, 2, 3, 4, 7, 8, 14, 40, 200 } ) {
            const auto p = package_for( name, "Thing", pins( number ) );
            good( p, pins( number ) );
            expect( std::isfinite( p.room.width() ) && p.room.width() < 2000 && p.room.height() < 2000, name, __LINE__ );
        }
    // Numbers that are letters.
    good( package_for( "", "Q", { "B", "C", "E" } ), { "B", "C", "E" } );
    for ( const char* name : { "Package_DIP:DIP-8_W7.62mm", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", "Package_TO_SOT_THT:TO-92_Inline", "Resistor_SMD:R_0805_2012Metric" } ) good( package_for( name, "U", { "1", "9", "A" } ), { "1", "9", "A" } );
}

// A new board of the example: nothing is wrong but what has to be connected, and with
// the tools of the app every connection can be made.
void test_new_board() {
    give( { { SHEET, example_file( SHEET ) } } );
    Project project;
    const auto netlist = netlist_in( project );
    EXPECT( netlist.problem.empty() && netlist.parts.size() == 11 );
    std::string remark;
    const auto text = make_board( netlist, remark );
    const auto desk = desk_of( text );
    EXPECT( desk && desk->board().parts.size() == 11 && desk->board().placed == 11 );
    const auto& faults = desk->faults();
    EXPECT( faults.errors == 16 && faults.warnings == 0 && desk->copper().airwires().size() == 16 );
    for ( const auto& f : faults.faults ) EXPECT( f.rule == BoardRule::Open );
    EXPECT( !follow_schematic( *desk, netlist ).needed() );

    project.offer( BOARD, text, true );
    EXPECT( project.changed( BOARD ) );
    BoardEdit edit( project, BOARD, desk );
    int failed = 0;
    while ( failed < 16 ) {
        const auto now = edit.desk();
        const auto wires = now->copper().airwires();
        if ( size_t( failed ) >= wires.size() ) break;
        const auto& w = wires[size_t( failed )];
        std::vector<Point> way;
        bool done = false;
        for ( const char* side : { "F.Cu", "B.Cu" } ) done = done || edit.draw_track( { w.net, w.a, w.b, now->board().layer( side ), 0.5f }, way ).empty();
        if ( !done ) ++failed;
    }
    EXPECT( failed == 0 && edit.desk()->faults().faults.empty() );
    std::printf( "New board of the example: %zu tracks, %zu errors\n", edit.desk()->board().tracks.size(), edit.desk()->faults().faults.size() );
}

// The schematic changes after the board was made.
void test_follow() {
    const std::string start = example_file( SHEET );
    give( { { SHEET, start } } );
    Project project;
    const Place main = [&] {
        Schematic top;
        top.load( start );
        return Place{ SHEET, "/" + top.uuid };
    }();
    std::string remark;
    const auto text = make_board( netlist_in( project ), remark );
    project.offer( BOARD, text, true );

    // Another value, one part less and one more.
    const auto part_named = [&]( const std::string& name ) -> std::pair<int, const Symbol*> {
        static Schematic now;
        now = {};
        now.load( text_of( project, SHEET ), main.path );
        for ( size_t i = 0; i < now.symbols.size(); ++i )
            if ( now.symbols[i].reference == name ) return { int( i ), &now.symbols[i] };
        return { -1, nullptr };
    };
    auto [index, part] = part_named( "R1" );
    EXPECT( part && project.change( main, main, *part, index, Field::Value, "470" ).empty() );
    EXPECT( project.remove_part( main, main, part_named( "C2" ).first ).empty() );
    int fresh = -1;
    EXPECT( project.place_part( main, main, "RIZZISTA:R", on_grid( { 50, 150 } ), fresh ).empty() );

    const auto desk = desk_of( text );
    const auto netlist = netlist_in( project );
    const auto follow = follow_schematic( *desk, netlist );
    EXPECT( follow.added == 1 && follow.changed == 1 && follow.extra == std::vector<std::string>{ "C2" } );
    BoardEdit edit( project, BOARD, desk );
    EXPECT( edit.catch_up( follow.edits, "Back" ).empty() );
    const auto after = edit.desk();
    EXPECT( after->board().parts.size() == 12 && !follow_schematic( *after, netlist ).needed() );
    for ( const auto& p : after->board().parts ) {
        if ( p.reference == "R1" ) EXPECT( p.value == "470" );
        for ( const auto& q : after->board().parts )
            if ( &p != &q ) EXPECT( !p.box.overlaps( q.box ) );
    }
    int gone = -1;
    for ( size_t i = 0; i < after->board().parts.size(); ++i )
        if ( after->board().parts[i].reference == "C2" ) gone = int( i );
    EXPECT( gone >= 0 && edit.remove_part( gone ).empty() );
    const auto last = follow_schematic( *edit.desk(), netlist );
    EXPECT( !last.needed() && last.extra.empty() );

    // Both steps back give the first board again, and the sheet keeps its own steps.
    EXPECT( project.undo( BOARD ) == "C2 is back" && project.undo( BOARD ) == "Back" );
    EXPECT( text_of( project, BOARD ) == text && project.can_undo() );

    // The board that comes with the app belongs to its sheet.
    const auto known = desk_of( example_file( BOARD ) );
    give( { { SHEET, start } } );
    Project other;
    const auto same = follow_schematic( *known, netlist_in( other ) );
    EXPECT( !same.needed() && same.extra.empty() );
    std::printf( "The example and its board: %d new, %d changed, %d pads, %zu extra\n", same.added, same.changed, same.nets, same.extra.size() );
}

// Names of nets that go from one to another, and parts of more units.
void test_names() {
    const auto part = []( const char* name, const char* path, const char* one, const char* two ) {
        Netlist::Part p;
        p.path = path, p.reference = name, p.value = "1k", p.pins = { "1", "2" };
        p.nets = { { "1", one }, { "2", two } };
        return p;
    };
    const auto follow = [&]( const Netlist& before, const Netlist& after ) {
        std::string remark;
        const auto text = make_board( before, remark );
        give( { { BOARD, text } } );
        Project project;
        const auto desk = desk_of( text );
        BoardEdit edit( project, BOARD, desk );
        // A track shows whether copper goes along with its net.
        std::vector<Point> way;
        for ( const auto& w : desk->copper().airwires() )
            if ( way.empty() ) edit.draw_track( { w.net, w.a, w.b, 0, 0.3f }, way );
        EXPECT( !way.empty() );
        const auto change = follow_schematic( *edit.desk(), after );
        if ( change.needed() ) EXPECT( edit.catch_up( change.edits, "Back" ).empty() );
        const auto& board = edit.desk()->board();
        for ( const auto& p : after.parts )
            for ( const auto& pad : board.pads )
                if ( board.parts[size_t( pad.part )].reference == p.reference ) EXPECT( board.nets[size_t( pad.net )] == p.nets.at( pad.number ) );
        for ( const auto& f : edit.desk()->faults().faults ) EXPECT( f.rule == BoardRule::Open || f.rule == BoardRule::Outside );
        EXPECT( !follow_schematic( *edit.desk(), after ).needed() );
        return change;
    };
    Netlist one, two;
    one.parts = { part( "R1", "/1", "A", "GND" ), part( "R2", "/2", "A", "GND" ), part( "R3", "/3", "B", "GND" ), part( "R4", "/4", "B", "GND" ) };
    // A is now B, B is now C, and there is a new A.
    two.parts = { part( "R1", "/1", "B", "GND" ), part( "R2", "/2", "B", "GND" ), part( "R3", "/3", "C", "GND" ), part( "R4", "/4", "C", "GND" ), part( "R5", "/5", "A", "GND" ), part( "R6", "/6", "A", "GND" ) };
    EXPECT( follow( one, two ).added == 2 );
    // The name goes to a part that joins the net.
    two.parts = { part( "R1", "/1", "RAW", "GND" ), part( "R2", "/2", "RAW", "GND" ), part( "R3", "/3", "B", "GND" ), part( "R4", "/4", "B", "GND" ), part( "R5", "/5", "A", "B" ), part( "R6", "/6", "A", "GND" ) };
    EXPECT( follow( one, two ).added == 2 );

    // Two nets that changed names with each other.
    two.parts = { part( "R1", "/1", "B", "GND" ), part( "R2", "/2", "B", "GND" ), part( "R3", "/3", "A", "GND" ), part( "R4", "/4", "A", "GND" ) };
    EXPECT( follow( one, two ).nets == 4 );

    // Another unit gave its name to the part on the board, and the part got a new name.
    two.parts = one.parts;
    two.parts[0].reference = "R9", two.parts[0].path = "/9", two.parts[0].others = { "/1" };
    const auto change = follow( one, two );
    EXPECT( change.added == 0 && change.changed == 1 && change.extra.empty() );

    // A pin without a pad is told. A part without pins is not too much.
    two.parts = one.parts;
    two.parts[0].pins.push_back( "3" ), two.parts[0].nets["3"] = "GND";
    std::string remark;
    const auto desk = desk_of( make_board( one, remark ) );
    const auto lacking = follow_schematic( *desk, two );
    EXPECT( lacking.lacking == std::vector<std::string>{ "pin 3 of R1" } && !lacking.needed() );
    two.parts.assign( one.parts.begin() + 1, one.parts.end() );
    EXPECT( follow_schematic( *desk, two ).extra == std::vector<std::string>{ "R1" } );
    two.left_out = { "R1" }, two.left_paths = { "/1" };
    EXPECT( follow_schematic( *desk, two ).extra.empty() );

    // A name above its part is also above it after a turn, and can be read there.
    give( { { BOARD, desk->text() } } );
    Project project;
    BoardEdit edit( project, BOARD, desk );
    for ( int i = 3; i > 0; --i ) EXPECT( edit.remove_part( i ).empty() );
    const Point middle = edit.desk()->board().size.center(), now = edit.desk()->board().parts[0].box.center();
    EXPECT( edit.move_part( 0, { middle.x - now.x, middle.y - now.y } ).empty() );
    for ( int turn = 0; turn < 4; ++turn ) {
        EXPECT( edit.turn_part( 0 ).empty() );
        const auto& board = edit.desk()->board();
        const auto& r1 = board.parts[0];
        bool found = false;
        for ( const auto& t : board.layers[size_t( board.layer( "F.SilkS" ) )].texts )
            if ( t.part == 0 && t.value == r1.reference ) found = true, EXPECT( std::fabs( t.angle ) < 0.01f && std::fabs( t.at.x - r1.box.center().x ) < 0.1f && t.at.y < r1.box.y0 && t.at.y > r1.box.y0 - 1.5f );
        EXPECT( found );
    }
}

} // namespace


// A real line break between quotes makes a file that KiCad refuses.
void test_line_breaks() {
    std::string start = example_file( SHEET );
    start.replace( start.find( "\"Value\" \"330\"" ), 13, "\"Value\" \"330\\n1%\\t\\\"x\\\\\"" );
    give( { { SHEET, start } } );
    Project project;
    std::string remark;
    const auto text = make_board( netlist_in( project ), remark );
    EXPECT( text.find( "\"330\\n1%\\t\\\"x\\\\\"" ) != text.npos );
    EXPECT( desk_of( text ) && !follow_schematic( *desk_of( text ), netlist_in( project ) ).needed() );

    // The same value on a board that was there.
    const auto known = desk_of( example_file( BOARD ) );
    give( { { SHEET, start }, { BOARD, known->text() } } );
    Project other;
    BoardEdit edit( other, BOARD, known );
    const auto follow = follow_schematic( *known, netlist_in( other ) );
    EXPECT( follow.changed == 1 && edit.catch_up( follow.edits, "Back" ).empty() );
    EXPECT( text_of( other, BOARD ).find( "330\\n1%\\t\\\"x\\\\\"" ) != std::string::npos );
}

void test_make_board() {
    test_line_breaks();
    test_names();
    test_packages();
    test_new_board();
    test_follow();
}
