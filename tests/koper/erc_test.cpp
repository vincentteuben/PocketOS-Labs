//
//  PocketOS Labs - RIZZISTA - tests for the electrical check
//
//  One small circuit for each rule. What each rule says was compared with
//  KiCad 10; kicad_erc_test.py does that again for whole projects.
//

// Includes
#include "test.h"

#include <algorithm>
#include <cstdio>

using namespace pocketos::koper;

namespace {

// Every part T:X_kind has one pin of that kind at its own place.
std::string library() {
    std::string text = "(lib_symbols";
    for ( const std::string kind : { "output", "input", "power_in", "power_out", "passive", "bidirectional", "no_connect", "open_collector" } )
        text += "(symbol \"T:" + kind + "\" (property \"Reference\" \"U\" (at 0 0 0)) (property \"Value\" \"X\" (at 0 0 0)) (symbol \"" + kind +
            "_1_1\" (pin " + kind + " line (at 0 0 180) (length 2.54) (name \"P\") (number \"1\"))))";
    // A supply sign, such as GND.
    text += "(symbol \"T:GND\" (power) (property \"Reference\" \"#PWR\" (at 0 0 0)) (property \"Value\" \"GND\" (at 0 0 0)) (symbol \"GND_1_1\" (pin power_in line (at 0 0 270) (length 0) (name \"GND\") (number \"1\"))))";
    // A chip with two switches and a third unit for its supply; both switches share pin 9.
    text += "(symbol \"T:chip\" (property \"Reference\" \"U\" (at 0 0 0)) (property \"Value\" \"X\" (at 0 0 0))"
            "(symbol \"chip_1_1\" (pin passive line (at 0 0 180) (length 2.54) (name \"C\") (number \"9\")))"
            "(symbol \"chip_2_1\" (pin passive line (at 0 0 180) (length 2.54) (name \"C\") (number \"9\")))"
            "(symbol \"chip_3_1\" (pin power_in line (at 0 0 180) (length 2.54) (name \"GND\") (number \"4\")) (pin power_in line (at 0 -5.08 180) (length 2.54) (name \"VDD\") (number \"8\"))))";
    const auto two = [&]( const std::string& name, const std::string& how, const std::string& second ) {
        text += "(symbol \"T:" + name + "\" " + how + " (property \"Reference\" \"JP\" (at 0 0 0)) (property \"Value\" \"X\" (at 0 0 0)) (symbol \"" + name +
            "_1_1\" (pin passive line (at 0 0 180) (length 2.54) (name \"A\") (number \"1\")) (pin passive line (at 0 -10.16 180) (length 2.54) (name \"B\") (number \"" + second + "\"))))";
    };
    two( "jumper", "(jumper_pin_groups (\"1\" \"2\"))", "2" );
    two( "twins", "(duplicate_pin_numbers_are_jumpers yes)", "1" );
    return text + ")";
}

int parts = 0;

std::string at( int x, int y ) { return std::to_string( x * 2.54 ) + " " + std::to_string( y * 2.54 ); }

std::string pin( const std::string& kind, int x, int y, std::string name = "" ) {
    ++parts;
    if ( name.empty() ) name = "U" + std::to_string( parts );
    return "(symbol (lib_id \"T:" + kind + "\") (at " + at( x, y ) + " 0) (unit 1) (uuid 2222-" + std::to_string( parts ) + ") (property \"Reference\" \"" + name +
        "\" (at 0 0 0)) (property \"Value\" \"" + ( kind == "GND" ? "GND" : "X" ) + "\" (at 0 0 0)))\n";
}

std::string unit( int number, int x, int y, const std::string& footprint = "" ) {
    return "(symbol (lib_id \"T:chip\") (at " + at( x, y ) + " 0) (unit " + std::to_string( number ) + ") (uuid 5555-" + std::to_string( number ) +
        ") (property \"Reference\" \"U9\" (at 0 0 0)) (property \"Value\" \"X\" (at 0 0 0)) (property \"Footprint\" \"" + footprint + "\" (at 0 0 0)))\n";
}

std::string bus( int x0, int y0, int x1, int y1 ) { return "(bus (pts (xy " + at( x0, y0 ) + ") (xy " + at( x1, y1 ) + ")) (stroke (width 0)) (uuid 6))\n"; }
std::string line( int x0, int y0, int x1, int y1 ) { return "(wire (pts (xy " + at( x0, y0 ) + ") (xy " + at( x1, y1 ) + ")) (stroke (width 0)) (uuid 3))\n"; }
std::string label( const std::string& kind, const std::string& name, int x, int y ) { return "(" + kind + " \"" + name + "\" (at " + at( x, y ) + " 0) (uuid 4))\n"; }
std::string cross( int x, int y ) { return "(no_connect (at " + at( x, y ) + ") (uuid 5))\n"; }

std::string page( const std::string& content, const char* id = "1111" ) {
    return std::string( "(kicad_sch (version 20250114) (generator test) (uuid " ) + id + ") (paper \"A4\")" + library() + content + "(sheet_instances (path \"/\" (page \"1\"))))";
}

Electrical judged( const std::string& content, const std::string& other = "" ) {
    std::vector<ProjectFile> files{ { "main.kicad_sch", page( content ) } };
    if ( !other.empty() ) files.push_back( { "sub.kicad_sch", page( other, "3333" ) } );
    give( files );
    Project project;
    return electrical_check( project, { "main.kicad_sch", "/1111" } );
}

// How often each of (rules) was found; anything else must not be there.
bool only( const Electrical& result, std::vector<std::pair<Rule, int>> rules ) {
    int total = 0;
    bool good = result.problem.empty();
    for ( const auto& [rule, number] : rules ) {
        const int real = int( std::count_if( result.faults.begin(), result.faults.end(), [&, r = rule]( const Fault& f ) { return f.rule == r; } ) );
        good = good && real == number;
        total += number;
    }
    if ( good && total == int( result.faults.size() ) ) return true;
    std::printf( "Found instead: %s\n", result.problem.c_str() );
    for ( const auto& f : result.faults ) std::printf( "    %s: %s\n", describe( f.rule ), f.detail.c_str() );
    return false;
}

} // namespace

void test_electrical() {
    // Two pins on a line: good, whatever feeds the input.
    EXPECT( only( judged( pin( "output", 10, 10 ) + pin( "input", 20, 10 ) + line( 10, 10, 20, 10 ) ), {} ) );
    EXPECT( only( judged( "" ), {} ) );

    EXPECT( only( judged( pin( "passive", 10, 10 ) ), { { Rule::PinOpen, 1 } } ) );
    EXPECT( only( judged( pin( "passive", 10, 10 ) + cross( 10, 10 ) ), {} ) );
    EXPECT( only( judged( pin( "input", 10, 10 ) + pin( "input", 20, 10 ) + line( 10, 10, 20, 10 ) ), { { Rule::InputOpen, 1 } } ) );
    EXPECT( only( judged( pin( "power_in", 10, 10 ) + pin( "passive", 20, 10 ) + line( 10, 10, 20, 10 ) ), { { Rule::PowerMissing, 1 } } ) );
    EXPECT( only( judged( pin( "power_in", 10, 10 ) + pin( "power_out", 20, 10 ) + line( 10, 10, 20, 10 ) ), {} ) );
    EXPECT( only( judged( pin( "output", 10, 10 ) + pin( "output", 20, 10 ) + line( 10, 10, 20, 10 ) ), { { Rule::PinsFight, 1 } } ) );
    EXPECT( only( judged( pin( "open_collector", 10, 10 ) + pin( "open_collector", 20, 10 ) + line( 10, 10, 20, 10 ) ), {} ) );
    EXPECT( only( judged( pin( "output", 10, 10 ) + pin( "input", 20, 10 ) + line( 10, 10, 20, 10 ) + cross( 10, 10 ) ), { { Rule::CrossUsed, 1 } } ) );
    EXPECT( only( judged( cross( 10, 10 ) ), { { Rule::CrossLoose, 1 } } ) );

    // Names.
    const std::string pair = pin( "output", 10, 10 ) + pin( "input", 20, 10 ) + line( 10, 10, 20, 10 );
    EXPECT( only( judged( pair + label( "label", "A", 14, 10 ) ), {} ) );
    EXPECT( only( judged( pair + label( "label", "A", 14, 10 ) + label( "label", "B", 16, 10 ) ), { { Rule::TwoNames, 1 } } ) );
    EXPECT( only( judged( label( "label", "A", 14, 10 ) ), { { Rule::NameLoose, 1 } } ) );
    EXPECT( only( judged( pin( "passive", 10, 10 ) + line( 10, 10, 20, 10 ) + label( "global_label", "A", 20, 10 ) ), { { Rule::NameAlone, 1 } } ) );
    // The same name joins two places.
    EXPECT( only( judged( pin( "output", 10, 10 ) + line( 10, 10, 14, 10 ) + label( "label", "A", 14, 10 ) + pin( "input", 30, 10 ) + line( 30, 10, 34, 10 ) + label( "label", "A", 34, 10 ) ), {} ) );
    const std::string second = pin( "output", 10, 20 ) + pin( "input", 20, 20 ) + line( 10, 20, 20, 20 );
    EXPECT( only( judged( pair + second + label( "label", "Clock", 14, 10 ) + label( "label", "CLOCK", 14, 20 ) ), { { Rule::AlmostSame, 1 } } ) );

    // Lines.
    EXPECT( only( judged( line( 10, 10, 20, 10 ) ), { { Rule::LineLoose, 1 }, { Rule::LineEnd, 2 } } ) );
    EXPECT( only( judged( pair + line( 20, 10, 20, 15 ) ), { { Rule::LineEnd, 1 } } ) );

    // Names of parts.
    EXPECT( only( judged( pin( "output", 10, 10, "U1" ) + pin( "input", 20, 10, "U1" ) + line( 10, 10, 20, 10 ) ), { { Rule::SameName, 1 } } ) );
    EXPECT( only( judged( pin( "output", 10, 10, "U1" ) + pin( "input", 20, 10, "U?" ) + line( 10, 10, 20, 10 ) ), { { Rule::NoNumber, 1 } } ) );

    // Over two sheets: the pin of the sheet meets the name inside it.
    const auto sub = []( const std::string& name ) {
        return "(sheet (at " + at( 40, 5 ) + ") (size 25.4 25.4) (uuid 7777) (property \"Sheetname\" \"Sub\" (at 0 0 0)) (property \"Sheetfile\" \"sub.kicad_sch\" (at 0 0 0)) (pin \"" + name +
            "\" input (at " + at( 40, 10 ) + " 180) (uuid 8)))\n";
    };
    const std::string outside = pin( "output", 10, 10 ) + line( 10, 10, 40, 10 ), inside = pin( "input", 10, 10 ) + line( 10, 10, 20, 10 );
    EXPECT( only( judged( outside + sub( "IN" ), inside + label( "hierarchical_label", "IN", 20, 10 ) ), {} ) );
    const auto wrong = judged( outside + sub( "OUT" ), inside + label( "hierarchical_label", "IN", 20, 10 ) );
    EXPECT( std::count_if( wrong.faults.begin(), wrong.faults.end(), []( const Fault& f ) { return f.rule == Rule::SheetPin; } ) == 2 );
    EXPECT( wrong.errors > 0 && wrong.missing.empty() );

    // A sheet that is not there is told, not guessed.
    const auto alone = judged( outside + sub( "IN" ) );
    EXPECT( alone.missing.size() == 1 && alone.missing[0] == "sub.kicad_sch" );

    // Two sheets with one name, for KiCad also with other capitals.
    auto twin = sub( "IN" );
    twin.replace( twin.find( "\"Sub\"" ), 5, "\"SUB\"" );
    twin.replace( twin.find( "7777" ), 4, "7778" );
    const auto twins = judged( outside + sub( "IN" ) + twin, inside + label( "hierarchical_label", "IN", 20, 10 ) );
    EXPECT( std::count_if( twins.faults.begin(), twins.faults.end(), []( const Fault& f ) { return f.rule == Rule::SheetTwice; } ) == 1 );

    // Units of a chip. Without its supply unit it is an error, without another one a warning.
    const auto to = [&]( const std::string& name, int y ) { return pin( "passive", 20, y ) + line( 10, y, 20, y ) + label( "label", name, 14, y ); };
    const auto supply = unit( 3, 10, 30 ) + pin( "power_out", 20, 30 ) + line( 10, 30, 20, 30 ) + pin( "power_out", 20, 32 ) + line( 10, 32, 20, 32 );
    const std::string good = label( "label", "GND", 14, 30 );
    EXPECT( only( judged( unit( 1, 10, 10 ) + to( "A", 10 ) + unit( 2, 10, 20 ) + to( "A", 20 ) + supply + good ), {} ) );
    const auto powerless = judged( unit( 1, 10, 10 ) + to( "A", 10 ) + unit( 2, 10, 20 ) + to( "A", 20 ) );
    EXPECT( only( powerless, { { Rule::UnitMissing, 1 } } ) && powerless.errors == 1 );
    const auto half = judged( unit( 1, 10, 10 ) + to( "A", 10 ) + supply + good );
    EXPECT( only( half, { { Rule::UnitMissing, 1 } } ) && half.errors == 0 && half.warnings == 1 );
    EXPECT( only( judged( unit( 1, 10, 10 ) + to( "A", 10 ) + unit( 2, 10, 20 ) + to( "B", 20 ) + supply + good ), { { Rule::PinTwice, 1 } } ) );
    EXPECT( only( judged( unit( 1, 10, 10, "F:A" ) + to( "A", 10 ) + unit( 2, 10, 20, "F:B" ) + to( "A", 20 ) + supply + good ), { { Rule::UnitFootprints, 1 } } ) );
    // The names of the supply lines are changed over.
    EXPECT( only( judged( unit( 1, 10, 10 ) + to( "A", 10 ) + unit( 2, 10, 20 ) + to( "A", 20 ) + supply + label( "label", "GND", 14, 32 ) ), { { Rule::GroundPin, 1 } } ) );

    // Buses and lines.
    EXPECT( only( judged( pair + label( "label", "Q[0..3]", 14, 10 ) ), { { Rule::BusMix, 1 } } ) );
    EXPECT( only( judged( bus( 10, 10, 10, 20 ) + label( "label", "Q[0..3]", 10, 12 ) ), {} ) );
    EXPECT( only( judged( bus( 10, 10, 10, 20 ) + label( "label", "PLAIN", 10, 12 ) ), { { Rule::BusMix, 1 } } ) );
    const auto entry = [&]( const std::string& name ) {
        return bus( 10, 10, 10, 20 ) + label( "label", "Q[0..3]", 10, 12 ) + "(bus_entry (at " + at( 10, 15 ) + ") (size 2.54 2.54) (stroke (width 0)) (uuid 8))\n" + pin( "output", 20, 16 ) + pin( "input", 26, 16 ) + line( 11, 16, 20, 16 ) + line( 20, 16, 26, 16 ) + label( "label", name, 14, 16 );
    };
    EXPECT( only( judged( entry( "Q1" ) ), {} ) );
    EXPECT( only( judged( entry( "Z" ) ), { { Rule::NotInBus, 1 } } ) );

    // A jumper joins its pins inside the part, by a list or by their number.
    const auto jumper = [&]( const std::string& kind ) {
        return pin( kind, 10, 10, "JP1" ) + pin( "output", 20, 10 ) + line( 10, 10, 20, 10 ) + pin( "output", 20, 14 ) + line( 10, 14, 20, 14 );
    };
    EXPECT( only( judged( jumper( "jumper" ) ), { { Rule::PinsFight, 1 } } ) );
    EXPECT( only( judged( jumper( "twins" ) ), { { Rule::PinsFight, 1 } } ) );
    // A cross on a pin that has no connection inside is what people do.
    EXPECT( only( judged( pin( "no_connect", 10, 10 ) + cross( 10, 10 ) ), {} ) );

    // Files made to be difficult get a refusal instead of a full memory.
    std::string wide_buses;
    for ( int i = 0; i < 600; ++i ) wide_buses += label( "label", "B" + std::to_string( i ) + "_[0..1023]", 10, 40 + 2 * i );
    EXPECT( !judged( wide_buses ).problem.empty() );

    // What cannot be judged is told.
    EXPECT( only( judged( pair + label( "label", "${NAME}", 14, 10 ) ), { { Rule::Unclear, 1 } } ) );
    EXPECT( only( judged( pin( "nothing", 10, 10 ) ), { { Rule::NoDrawing, 1 } } ) );

    // An error stays in the list, however many warnings come before it.
    std::string much;
    for ( int i = 0; i < 1100; ++i ) much += line( 10, 40 + 2 * i, 12, 40 + 2 * i ) + label( "global_label", "N" + std::to_string( i ), 10, 40 + 2 * i );
    const auto full = judged( much + pin( "output", 10, 10 ) + pin( "output", 20, 10 ) + line( 10, 10, 20, 10 ) );
    EXPECT( std::any_of( full.faults.begin(), full.faults.end(), []( const Fault& f ) { return f.rule == Rule::PinsFight; } ) );
    EXPECT( full.errors + full.warnings == int( full.faults.size() ) + full.left_out );

    // Two folders with one name for a sheet.
    auto other = sub( "IN" );
    other.replace( other.find( "\"sub." ), 5, "\"b/sub." );
    other.replace( other.find( "7777" ), 4, "7779" );
    auto deep = sub( "IN" );
    deep.replace( deep.find( "\"sub." ), 5, "\"a/sub." );
    EXPECT( !judged( deep + other, inside ).problem.empty() );
}
