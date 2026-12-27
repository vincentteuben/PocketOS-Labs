//
//  PocketOS Labs - RIZZISTA - tests
//
//     koper-test                 tests with small drawings made here
//     koper-test FOLDER          also opens every schematic below FOLDER in the
//                                app itself, zooms, walks through the check, and
//                                changes and restores its parts
//     koper-test --change FOLDER FIRST OUT
//                                changes many parts of the project that starts
//                                with the file FIRST, for kicad_test.py
//     koper-test --move FOLDER FIRST OUT
//                                moves, turns and mirrors every part instead
//     koper-test --add FOLDER FIRST OUT
//                                adds two connected parts to every sheet instead
//     koper-test --check FOLDER FIRST
//         The electrical check of the project, for kicad_erc_test.py.
//     koper-test --board FILE X Y SCALE WIDTH HEIGHT OUT
//                                every layer of a board as a picture in OUT
//     koper-test --draw OUT NUMBER
//                                writes drawings made at random
//

// Includes
#include "test.h"
#include "../../src/apps/koper/circuit.h"
#include "../../src/apps/koper/koper.h"
#include "../../src/apps/koper/studio.h"
#include "../../src/apps/koper/pcb3d.h"
#include "example.h"
#include "../../src/apps/koper/make_board.h"
#include "../../src/apps/koper/layout.h"
#include "../../src/koper_host/host.h"
#include "pocketos/platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>

using namespace pocketos::koper;

namespace {

int failures = 0;
int checks = 0;

} // namespace

void expect( bool good, const char* what, int line ) {
    ++checks;
    if ( good ) return;
    ++failures;
    std::printf( "FAIL line %d: %s\n", line, what );
}

namespace {

bool near( float a, float b ) { return std::fabs( a - b ) < 0.01f; }
bool near( Point p, float x, float y ) { return near( p.x, x ) && near( p.y, y ); }


// A resistor with its pins at 3.81 above and below the middle.
const std::string LIBRARY = R"((lib_symbols (symbol "T:R" (pin_numbers hide) (pin_names (offset 0))
  (property "Reference" "R" (at 0 0 0)) (property "Value" "R" (at 0 0 0))
  (symbol "R_0_1" (rectangle (start -1 -2.54) (end 1 2.54) (stroke (width 0)) (fill (type none))))
  (symbol "R_1_1"
    (pin passive line (at 0 3.81 270) (length 1.27) (name "~" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
    (pin passive line (at 0 -3.81 90) (length 1.27) (name "~" (effects (font (size 1.27 1.27)))) (number "2" (effects (font (size 1.27 1.27)))))))))";

} // namespace

std::string sheet( const std::string& content, const std::string& version ) {
    return "(kicad_sch (version " + version + ") (generator test) (uuid 11111111-0000-0000-0000-000000000000) (paper \"A4\")\n" +
        LIBRARY + content + ")";
}

namespace {

std::string part( const char* at, const char* extra = "", const char* name_at = "104 100 0" ) {
    return std::string( "(symbol (lib_id \"T:R\") (at " ) + at + ") " + extra +
        " (unit 1) (uuid 22222222-0000-0000-0000-000000000000)"
        " (property \"Reference\" \"R1\" (at " + name_at + ") (effects (font (size 1.27 1.27)) (justify left)))"
        " (property \"Value\" \"10k\" (at 104 103 0) (effects (font (size 1.27 1.27)) (justify left))))\n";
}

std::string wire( const char* a, const char* b ) {
    return std::string( "(wire (pts (xy " ) + a + ") (xy " + b + ")) (stroke (width 0) (type default)) (uuid 1))\n";
}

int found( const std::string& content, Problem problem ) {
    Schematic schematic;
    if ( schematic.load( sheet( content ) ) ) return -1;
    int number = 0;
    for ( const auto& finding : check( schematic ).findings ) number += finding.problem == problem;
    return number;
}


void test_errors() {
    Schematic s;
    EXPECT( s.load( "" ) != nullptr );
    EXPECT( s.load( "hello" ) != nullptr );
    EXPECT( s.load( std::string( "\0\1\2", 3 ) ) != nullptr );
    EXPECT( s.load( "(kicad_pcb (version 20230121))" ) != nullptr );
    EXPECT( s.load( std::string( 100000, '(' ) ) != nullptr );

    // Every way to cut a good file must give a reason, never a crash.
    const std::string whole = sheet( part( "100 100 0" ) + wire( "100 90", "100 96.19" ) );
    EXPECT( s.load( whole ) == nullptr );
    bool all = true;
    for ( size_t size = 0; size < whole.size() - 1; ++size ) all = all && s.load( whole.substr( 0, size ) ) != nullptr;
    EXPECT( all );

    // Every list is found at its own place, and nothing between them.
    Tree tree;
    EXPECT( tree.parse( "(a (b 1) \"(c)\" (d (e 2) f))" ) == nullptr );
    EXPECT( tree.list_at( 3 ).name() == "b" && tree.list_at( 15 ).name() == "d" && tree.list_at( 18 ).name() == "e" );
    for ( const size_t place : { 1, 4, 9, 10, 11, 16, 24, 26, 99 } ) EXPECT( !tree.list_at( place ) );
    EXPECT( !Tree().list_at( 0 ) );

    // Damaged bytes may load or not, as long as the app survives.
    for ( size_t i = 0; i < whole.size(); ++i )
        for ( const char byte : { '(', ')', '"', '\0', '9', '\xff' } ) {
            std::string damaged = whole;
            damaged[i] = byte;
            if ( !s.load( std::move( damaged ) ) ) {
                tidy_texts( s );
                check( s );
            }
        }

    // A part without a library drawing stays visible as missing.
    EXPECT( s.load( "(kicad_sch (version 20230121) (symbol (lib_id \"X:Y\") (at 1 2 0) (unit 1)))" ) == nullptr );
    EXPECT( !s.not_shown.empty() );
    EXPECT( s.load( sheet( "(hologram (at 1 2))" ) ) == nullptr );
    EXPECT( s.not_shown.count( "hologram" ) == 1 );

    // Content that looks like a keyword is still content.
    EXPECT( s.load( sheet( "(text \"hide\" (at 1 2 0)) (label \"hide\" (at 1 9 0))" ) ) == nullptr );
    EXPECT( s.texts.size() == 2 );
    EXPECT( s.load( sheet( "(text \"Gr\u00f6\u00dfe \u00c4 \u4e2d\" (at 1 2 0))" ) ) == nullptr );
    EXPECT( s.texts.size() == 1 && s.texts[0].value == "Grosse A ?" && s.lost_letters == 1 );

    // One lost line does not decide the size of the picture.
    EXPECT( s.load( sheet( wire( "10 10", "20 10" ) + wire( "9000000 1", "9000001 1" ) ) ) == nullptr );
    EXPECT( s.extent.x1 < 300 && s.outside == 1 );

    EXPECT( s.load( sheet( "", "20990101" ) ) == nullptr && s.newer_format );
    EXPECT( s.load( sheet( "" ) ) == nullptr && !s.newer_format );
}

void test_places() {
    // Library y points up and sheet y points down. Pin 1 is the upper one.
    struct Case { const char* at; const char* mirror; float x, y; };
    const Case cases[] = {
        { "100 100 0", "", 100, 96.19f },
        { "100 100 90", "", 96.19f, 100 },
        { "100 100 180", "", 100, 103.81f },
        { "100 100 270", "", 103.81f, 100 },
        { "100 100 0", "(mirror x)", 100, 103.81f },
        { "100 100 0", "(mirror y)", 100, 96.19f },
        { "100 100 90", "(mirror y)", 103.81f, 100 },
        { "100 100 90", "(mirror x)", 96.19f, 100 },
    };

    for ( const auto& c : cases ) {
        Schematic s;
        EXPECT( s.load( sheet( part( c.at, c.mirror ) ) ) == nullptr );
        EXPECT( s.symbols.size() == 1 && s.symbols[0].pins.size() == 2 );
        if ( s.symbols.size() != 1 || s.symbols[0].pins.empty() ) continue;
        EXPECT( near( s.symbols[0].pins[0].end, c.x, c.y ) );
        EXPECT( s.symbols[0].reference == "R1" && s.symbols[0].value == "10k" );
    }
}

void test_repeated_sheet() {
    // KiCad 6 keeps the names of a repeated sheet in the first sheet.
    const std::string id = "22222222-0000-0000-0000-000000000000";
    Schematic root, sub;
    EXPECT( root.load( sheet( "(symbol_instances (path \"/a/" + id + "\" (reference \"R7\") (unit 1))"
                              " (path \"/b/" + id + "\" (reference \"R207\") (unit 1)))" ) ) == nullptr );
    EXPECT( sub.load( sheet( part( "100 100 0" ) ), "/root/a", &root.uses ) == nullptr );
    EXPECT( sub.symbols[0].reference == "R7" );
    EXPECT( sub.load( sheet( part( "100 100 0" ) ), "/root/b", &root.uses ) == nullptr );
    EXPECT( sub.symbols[0].reference == "R207" );

    // A table left behind in the sheet itself does not count.
    EXPECT( sub.load( sheet( part( "100 100 0" ) + "(symbol_instances (path \"/" + id +
                          "\" (reference \"R1\") (unit 1)))" ), "/root/b", &root.uses ) == nullptr );
    EXPECT( sub.symbols[0].reference == "R207" );

    // KiCad 6 in another language translates the names of the sheet properties.
    EXPECT( root.load( sheet( "(sheet (at 5 5) (size 9 9) (uuid 3) (property \"Nom feuille\" \"Sub\" (id 0) (at 1 1 0))"
                              " (property \"Fichier de feuille\" \"sub.kicad_sch\" (id 1) (at 1 9 0)))" ) ) == nullptr );
    EXPECT( root.sheets.size() == 1 && root.sheets[0].name == "Sub" && root.sheets[0].file == "sub.kicad_sch" );

    // KiCad 7 and later keep them with the part.
    const std::string uses = "(instances (project \"p\" (path \"/root/a\" (reference \"R8\") (unit 1))"
                             " (path \"/root/b\" (reference \"R208\") (unit 1))))";
    EXPECT( sub.load( sheet( part( "100 100 0", uses.c_str() ) ), "/root/b" ) == nullptr );
    EXPECT( sub.symbols[0].reference == "R208" );
}

// The tip of the arrow is the only place where two slanted lines meet.
Point tip( const Schematic& s ) {
    for ( const auto& a : s.lines )
        for ( const auto& b : s.lines )
            if ( &a != &b && a.role == Role::Label && b.role == Role::Label && !near( a.a.x, a.b.x ) &&
                !near( a.a.y, a.b.y ) && !near( b.a.x, b.b.x ) && !near( b.a.y, b.b.y ) && near( a.b, b.a.x, b.a.y ) )
                return a.b;
    return {};
}

void test_arrows() {
    Schematic s;
    const auto edge = []( const char* shape ) {
        return sheet( std::string( "(sheet (at 50 50) (size 40 40) (uuid 3) (pin \"A\" " ) + shape +
            " (at 50 60 180) (effects (font (size 2 2)) (justify left))))" );
    };
    EXPECT( s.load( edge( "input" ) ) == nullptr );
    EXPECT( near( tip( s ), 52, 60 ) ); // Points into the sheet.
    EXPECT( s.load( edge( "output" ) ) == nullptr );
    EXPECT( near( tip( s ), 50, 60 ) );

    // Inside the sheet an input label points at its wire.
    EXPECT( s.load( sheet( "(hierarchical_label \"A\" (shape input) (at 50 60 0) (effects (font (size 2 2)) (justify left)))" ) ) == nullptr );
    EXPECT( near( tip( s ), 50, 60 ) );
}

void test_layout() {
    // A neat resistor in a line gives no findings.
    const std::string neat = part( "100 100 0" ) + wire( "100 90", "100 96.19" ) + wire( "100 103.81", "100 110" );
    Schematic s;
    EXPECT( s.load( sheet( neat ) ) == nullptr );
    EXPECT( check( s ).findings.empty() );

    EXPECT( found( wire( "10 10", "30 10" ) + wire( "20 10", "40 10" ), Problem::LinesOverlap ) == 1 );
    EXPECT( found( wire( "10 10", "20 10" ) + wire( "20 10", "40 10" ), Problem::LinesOverlap ) == 0 );
    EXPECT( found( wire( "10 10", "30 10" ) + wire( "20 0", "20 20" ), Problem::LinesOverlap ) == 0 );
    EXPECT( found( part( "100 100 0" ) + wire( "90 100", "110 100" ), Problem::LineThroughPart ) == 1 );
    EXPECT( found( part( "100 100 0" ) + part( "100.5 101 0" ), Problem::PartsOverlap ) == 1 );
    EXPECT( found( part( "100 100 0" ) + wire( "100 96.19", "100 99" ), Problem::WrongTakeOff ) == 1 );
    EXPECT( found( part( "100 100 0" ) + wire( "100 90", "100 95.8" ), Problem::NearMiss ) == 1 );

    // Two notes on top of each other cannot move, so they are reported.
    EXPECT( found( "(text \"ABCD\" (at 10 10 0)) (text \"EFGH\" (at 11 10 0))", Problem::TextClash ) == 1 );
    EXPECT( found( "(text \"ABCD\" (at 10 10 0)) (text \"EFGH\" (at 30 10 0))", Problem::TextClash ) == 0 );

    EXPECT( found( part( "100 100 0" ) + "(text \"AB\" (at 101 100 0))", Problem::TextClash ) == 1 );

    // The name stands on a line: it moves, and then stands free.
    EXPECT( s.load( sheet( part( "100 100 0" ) + wire( "105 90", "105 120" ) ) ) == nullptr );
    const auto tidy = tidy_texts( s );
    EXPECT( tidy.moved > 0 && tidy.unsolved == 0 );
    for ( const auto& text : s.texts ) {
        const Box box = text.box();
        EXPECT( box.x1 < 105 || box.x0 > 105 );
        EXPECT( std::hypot( text.moved.x, text.moved.y ) <= MAX_TEXT_SHIFT + 0.001f );
    }

    // A tidy drawing stays exactly as its maker left it.
    EXPECT( s.load( sheet( neat ) ) == nullptr );
    EXPECT( tidy_texts( s ).moved == 0 );
}


} // namespace

void give( const std::vector<ProjectFile>& files ) {
    koper_host::clear_files();
    for ( const auto& file : files ) koper_host::add_file( file.name, file.content );
}

std::string text_of( const Project& project, const std::string& name ) {
    std::string content;
    project.read( name, content );
    return content;
}

std::string replaced( std::string text, const std::string& from, const std::string& to ) {
    for ( size_t at = 0; ( at = text.find( from, at ) ) != std::string::npos; at += to.size() )
        text.replace( at, from.size(), to );
    return text;
}

namespace {

// Changes one part the way the app does it.
std::string change( Project& project, const Place& first, const Place& here, int index, Field field, const std::string& text ) {
    Schematic top, sheet;
    top.load( text_of( project, first.file ), first.path );
    sheet.load( text_of( project, here.file ), here.path, here.path == first.path ? nullptr : &top.uses );
    if ( size_t( index ) >= sheet.symbols.size() ) return "no such part";
    return project.change( first, here, sheet.symbols[size_t( index )], index, field, text );
}

const std::string ROOT = "/11111111-0000-0000-0000-000000000000";

void test_change() {
    const std::string other = replaced( replaced( part( "120 100 0" ), "\"R1\"", "\"R2\"" ), "22222222", "33333333" );
    const std::string odd = "  (hologram \t(at 1 2)\r\n)  ; (note \"R1\" \"10k\") ";
    const std::string whole = sheet( part( "100 100 0" ) + odd + other + "(sheet_instances (path \"/\" (page \"1\")))" );
    const Place first{ "a.kicad_sch", ROOT };
    Project project;
    give( { { first.file, whole } } );

    // Only the value itself changes; every other byte stays.
    EXPECT( change( project, first, first, 0, Field::Value, "22k" ).empty() );
    const size_t at = whole.find( "\"Value\" \"10k\"" );
    EXPECT( text_of( project, first.file ) == std::string( whole ).replace( at, 13, "\"Value\" \"22k\"" ) );
    EXPECT( project.changed( first.file ) && project.unsaved().size() == 1 && project.remark().empty() );
    EXPECT( change( project, first, first, 0, Field::Name, "R7" ).empty() );
    EXPECT( project.undo() == "R7 is called R1 again" );
    EXPECT( project.undo() == "R1 is 10k again" );
    EXPECT( project.undo().empty() && text_of( project, first.file ) == whole );
    EXPECT( project.unsaved().empty() );

    // Signs that mean something in the file stay content.
    for ( const char* text : { "a\"b", "c\\", "\\\"", ")(", "10k 1%", "~", "${X}", "\\n" } ) {
        EXPECT( change( project, first, first, 0, Field::Value, text ).empty() );
        Schematic s;
        EXPECT( s.load( text_of( project, first.file ) ) == nullptr && s.symbols[0].stored_value == text );
        EXPECT( s.symbols.size() == 2 && s.symbols[1].stored_value == "10k" );
    }
    while ( !project.undo().empty() ) {}
    EXPECT( text_of( project, first.file ) == whole );

    // What is not allowed gives a reason and changes nothing.
    for ( const char* name : { "", "R", "7", "R 7", "7R", "R2", "R\"3", "R(3", "Rx" } )
        EXPECT( !change( project, first, first, 0, Field::Name, name ).empty() );
    EXPECT( !change( project, first, first, 0, Field::Value, "" ).empty() );
    EXPECT( !change( project, first, first, 9, Field::Value, "1" ).empty() );
    EXPECT( project.unsaved().empty() && !project.can_undo() );
    EXPECT( change( project, first, first, 0, Field::Name, "R?" ).empty() );
    project.undo();

    // Saving in the middle: Undo afterwards is a change again.
    EXPECT( change( project, first, first, 0, Field::Value, "1M" ).empty() );
    const auto stored = project.unsaved();
    EXPECT( change( project, first, first, 0, Field::Value, "2M" ).empty() );
    project.saved( stored );
    EXPECT( project.changed( first.file ) );
    project.undo();
    EXPECT( !project.changed( first.file ) );
    project.undo();
    EXPECT( project.changed( first.file ) && text_of( project, first.file ) == whole );
}

// Two gates of one chip, a sheet that is used twice, and the older table.
void test_change_together() {
    const std::string gates = replaced( LIBRARY, "R_1_1", "R_2_1" );
    const auto two_units = [&]( const std::string& content ) { return replaced( sheet( content ), LIBRARY, gates ); };
    const std::string second = replaced( replaced( part( "120 100 0" ), "(unit 1)", "(unit 2)" ), "22222222", "33333333" );
    const Place first{ "a.kicad_sch", ROOT };
    Project project;

    give( { { first.file, two_units( part( "100 100 0" ) + second + "(sheet_instances)" ) } } );
    EXPECT( change( project, first, first, 1, Field::Name, "R9" ).empty() );
    EXPECT( text_of( project, first.file ).find( "\"Reference\" \"R1\"" ) == std::string::npos );
    EXPECT( change( project, first, first, 0, Field::Value, "5" ).empty() );
    EXPECT( text_of( project, first.file ).find( "\"Value\" \"10k\"" ) == std::string::npos );

    // With one unit the same name twice is a mistake, and renaming one repairs it.
    project.clear();
    give( { { first.file, sheet( part( "100 100 0" ) + second + "(sheet_instances)" ) } } );
    EXPECT( change( project, first, first, 1, Field::Name, "R9" ).empty() );
    EXPECT( text_of( project, first.file ).find( "\"Reference\" \"R1\"" ) != std::string::npos );

    const auto twice = []( const char* extra ) {
        const auto one = []( const char* id ) {
            return std::string( "(sheet (at 50 50) (size 9 9) (uuid " ) + id + ") (property \"Sheetfile\" \"sub.kicad_sch\" (at 1 1 0)))";
        };
        return sheet( one( "aa" ) + one( "bb" ) + "(sheet_instances)" + extra );
    };
    const std::string uses = "(instances (project \"p\" (path \"" + ROOT + "/aa\" (reference \"R1\") (unit 1))"
                             " (path \"" + ROOT + "/bb\" (reference \"R201\") (unit 1))))";
    const Place a{ "sub.kicad_sch", ROOT + "/aa" }, b{ "sub.kicad_sch", ROOT + "/bb" };
    const std::string sub = sheet( part( "100 100 0", uses.c_str() ) );

    // A name belongs to one use, a value to all of them, and the app says so.
    project.clear();
    give( { { first.file, twice( "" ) }, { "sub.kicad_sch", sub } } );
    EXPECT( change( project, first, b, 0, Field::Name, "R202" ).empty() );
    EXPECT( text_of( project, "sub.kicad_sch" ) == replaced( sub, "\"R201\"", "\"R202\"" ) );
    EXPECT( change( project, first, b, 0, Field::Name, "R1" ) == "R1 is already in use" );
    EXPECT( change( project, first, a, 0, Field::Name, "R3" ).empty() );
    EXPECT( text_of( project, "sub.kicad_sch" ).find( "\"R1\"" ) == std::string::npos );
    EXPECT( change( project, first, a, 0, Field::Value, "1k" ).empty() );
    EXPECT( project.remark().find( "R202" ) != std::string::npos );
    EXPECT( project.unsaved().size() == 1 );

    // The same sheet opened by itself cannot reach the rest of the project.
    const Place alone{ "sub.kicad_sch", ROOT };
    project.clear();
    EXPECT( change( project, alone, alone, 0, Field::Name, "R5" ) == NOT_MAIN );
    EXPECT( change( project, alone, alone, 0, Field::Value, "5" ) == NOT_MAIN );
    EXPECT( project.unsaved().empty() );

    // Also when it was a project of its own before; alone it only warns.
    const std::string former = sheet( part( "100 100 0", ( "(instances (project \"big\" (path \"/aa/bb\" (reference \"R8\") (unit 1)))"
        " (project \"small\" (path \"" + ROOT + "\" (reference \"R1\") (unit 1))))" ).c_str() ) + "(sheet_instances)" );
    give( { { "sub.kicad_sch", former }, { first.file, twice( "" ) } } );
    EXPECT( change( project, alone, alone, 0, Field::Name, "R5" ) == "This sheet is part of a.kicad_sch, open that one" );
    EXPECT( change( project, alone, alone, 0, Field::Value, "5" ) == "This sheet is part of a.kicad_sch, open that one" );
    EXPECT( project.closed( first.file ).empty() );
    give( { { "sub.kicad_sch", former } } );
    EXPECT( change( project, alone, alone, 0, Field::Name, "R5" ).empty() );
    EXPECT( project.remark() == "Project big keeps its own name for this part" );
    EXPECT( text_of( project, "sub.kicad_sch" ).find( "\"R8\"" ) != std::string::npos );
    project.clear();

    // A place that KiCad did not store yet: no guess, also not for another use.
    give( { { first.file, twice( "" ) }, { "sub.kicad_sch", sheet( part( "100 100 0" ) ) } } );
    EXPECT( change( project, first, b, 0, Field::Name, "R5" ).find( "save it in KiCad" ) != std::string::npos );

    // A chip with one unit in a repeated sheet and one in the main sheet for
    // each use: the value of all of them goes together.
    const auto gate = [&]( const char* name ) { return replaced( replaced( second, "\"R1\"", std::string( "\"" ) + name + "\"" ), LIBRARY, gates ); };
    project.clear();
    give( { { first.file, replaced( twice( ( gate( "R1" ) + gate( "R201" ) + gate( "R7" ) ).c_str() ), LIBRARY, gates ) },
        { "sub.kicad_sch", replaced( sub, LIBRARY, gates ) } } );
    EXPECT( change( project, first, a, 0, Field::Value, "1k" ).empty() );
    Schematic top;
    EXPECT( !top.load( text_of( project, first.file ), first.path ) && top.symbols.size() == 3 );
    EXPECT( top.symbols[0].stored_value == "1k" && top.symbols[1].stored_value == "1k" && top.symbols[2].stored_value == "10k" );
    EXPECT( project.remark().find( "R201" ) != std::string::npos );
    EXPECT( change( project, first, a, 0, Field::Name, "R3" ).empty() );
    EXPECT( !top.load( text_of( project, first.file ), first.path ) );
    EXPECT( top.symbols[0].stored_reference == "R3" && top.symbols[1].stored_reference == "R201" );

    // KiCad 6: the names, and a copy of the values, are in the first sheet.
    const std::string id = "22222222-0000-0000-0000-000000000000";
    const auto entry = [&]( const char* use, const char* name ) {
        return std::string( "(path \"/" ) + use + "/" + id + "\" (reference \"" + name + "\") (unit 1) (value \"10k\") (footprint \"\"))";
    };
    const std::string table = "(symbol_instances " + entry( "aa", "R1" ) + entry( "bb", "R201" ) + ")";
    const std::string old_sub = sheet( part( "100 100 0" ) );
    project.clear();
    give( { { first.file, twice( table.c_str() ) }, { "sub.kicad_sch", old_sub } } );
    EXPECT( change( project, first, b, 0, Field::Name, "R202" ).empty() );
    EXPECT( text_of( project, "sub.kicad_sch" ) == old_sub );
    EXPECT( text_of( project, first.file ) == replaced( twice( table.c_str() ), "R201", "R202" ) );
    EXPECT( change( project, first, a, 0, Field::Value, "1k" ).empty() );
    EXPECT( text_of( project, first.file ).find( "10k" ) == std::string::npos );
    EXPECT( project.unsaved().size() == 2 );
    project.undo();
    project.undo();
    EXPECT( project.unsaved().empty() );
    EXPECT( change( project, alone, alone, 0, Field::Value, "5" ) == NOT_MAIN );

    // A sheet inside itself, directly or through another one, never ends.
    project.clear();
    std::string many;
    for ( int i = 0; i < 5000; ++i ) many += part( "100 100 0" );
    give( { { "sub.kicad_sch", twice( many.c_str() ) } } );
    EXPECT( change( project, alone, alone, 0, Field::Value, "5" ).find( "contains itself" ) != std::string::npos );
    give( { { first.file, twice( "" ) }, { "sub.kicad_sch", replaced( twice( many.c_str() ), "sub.kicad_sch", first.file ) } } );
    EXPECT( change( project, alone, alone, 0, Field::Value, "5" ).find( "part of" ) != std::string::npos );

    // A few files can still make a very large project.
    std::vector<ProjectFile> tower;
    for ( int i = 0; i < 6; ++i )
        tower.push_back( { std::to_string( i ), replaced( twice( many.c_str() ), "sub.kicad_sch", std::to_string( i + 1 ) ) } );
    give( tower );
    const Place base{ "0", ROOT };
    EXPECT( change( project, base, base, 0, Field::Value, "5" ).find( "too large" ) != std::string::npos );
    EXPECT( project.unsaved().empty() );
}

// Changes and restores parts of a real project: its main sheet and the sheets
// in that. A second look at the files, token by token, must find only the new
// texts. Any other sheet must refuse.
void change_and_restore( const std::filesystem::path& file, const std::string& content ) {
    const std::string name = file.filename().string();
    koper_host::clear_files();
    for ( const auto& entry : std::filesystem::recursive_directory_iterator( file.parent_path() ) )
        if ( entry.path().extension() == ".kicad_sch" ) {
            std::ifstream in( entry.path(), std::ios::binary );
            koper_host::add_file( entry.path().filename().string(), std::string( std::istreambuf_iterator<char>( in ), {} ) );
        }
    koper_host::add_file( name, content );

    Schematic top;
    if ( top.load( content ) ) return;
    Project project;
    const Place first{ name, "/" + top.uuid };
    std::vector<Place> places{ first };
    for ( const auto& sheet : top.sheets ) places.push_back( { base_name( sheet.file ), first.path + "/" + sheet.uuid } );

    size_t changes = 0;
    for ( const auto& here : places ) {
        Schematic s;
        std::string text;
        if ( !project.read( here.file, text ) || s.load( text, here.path, here.path == first.path ? nullptr : &top.uses ) ) continue;
        const size_t step = std::max<size_t>( 1, s.symbols.size() / 6 );
        for ( size_t i = 0; i < s.symbols.size(); i += step ) {
            if ( s.symbols[i].power ) continue;
            const auto error = project.change( first, here, s.symbols[i], int( i ), Field::Value, "Test 1" );
            const auto closed = project.closed( name );
            if ( !closed.empty() ) {
                expect( error == closed, ( name + ": " + error ).c_str(), __LINE__ );
                return;
            }
            expect( error.empty(), ( name + " in " + here.file + ": " + error ).c_str(), __LINE__ );
            project.change( first, here, s.symbols[i], int( i ), Field::Name, "TEST" + std::to_string( ++changes ) );
        }
    }
    if ( !changes ) return;

    size_t different = 0;
    bool only_new = true;
    const std::function<void( Node, Node )> compare = [&]( Node a, Node b ) {
        for ( ; a && b; a = a.next(), b = b.next() ) {
            if ( a.list() ) compare( a.first(), b.first() );
            else if ( a.text() != b.text() ) {
                ++different;
                only_new = only_new && b.quoted() && ( b.text() == "Test 1" || b.text().substr( 0, 4 ) == "TEST" );
            }
        }
        only_new = only_new && !a && !b;
    };
    for ( const auto& changed : project.unsaved() ) {
        Tree old_tree, new_tree;
        std::string old;
        read_project_file( changed.name, old );
        old_tree.parse( old );
        new_tree.parse( changed.content );
        compare( old_tree.root(), new_tree.root() );
    }
    expect( only_new && different, ( name + ": other texts changed" ).c_str(), __LINE__ );

    while ( !project.undo().empty() ) {}
    expect( project.unsaved().empty(), ( name + ": undo" ).c_str(), __LINE__ );
}


uint32_t now = 0;

void run( uint32_t duration ) {
    for ( const uint32_t end = now + duration; now < end; ) {
        now += 16;
        koper_host::wake();
        koper_host::step( now );
    }
}

void tap( int x, int y ) {
    koper_host::touch( x, y, true );
    run( 48 );
    koper_host::touch( x, y, false );
    run( 400 );
}

uint32_t picture() {
    uint32_t sum = 2166136261u;
    for ( int i = 0; i < 1280 * 720; ++i ) sum = ( sum ^ koper_host::pixels()[i] ) * 16777619u;
    return sum;
}

bool says( const char* words ) {
    if ( situation().find( words ) != std::string::npos ) return true;
    std::printf( "The screen says: %s\n", situation().c_str() );
    return false;
}

bool silent( const char* words ) { return situation().find( words ) == std::string::npos; }

// The buttons beside a wide screen: Open, minus, Fit, plus, Check, Draw, Board. While
// drawing: Part, Line, Label, minus, plus, Done. Those of a board are in board_screen.cpp.
void press( int index ) {
    const auto now = situation();
    const int total = now.find( ", board" ) != std::string::npos ? 8 : now.find( ", drawing: " ) != std::string::npos ? 6 : 7;
    const int step = ( 720 - 72 - 18 ) / total;
    tap( 1212, 80 + index * step + ( step - 10 ) / 2 );
}

int open_all( const char* folder ) {
    int files = 0;
    constexpr size_t LARGEST = 16 * 1024 * 1024; // What the app takes.
    for ( const auto& entry : std::filesystem::recursive_directory_iterator( folder ) ) {
        const bool board = entry.path().extension() == ".kicad_pcb";
        if ( ( entry.path().extension() != ".kicad_sch" && !board ) || entry.file_size() > LARGEST ) continue;

        std::ifstream in( entry.path(), std::ios::binary );
        const std::string name = entry.path().filename().string();
        koper_host::clear_files();
        koper_host::add_file( "empty.txt", "" );
        koper_host::publish_files();
        run( 32 );
        const uint32_t before = picture();

        koper_host::clear_files();
        const std::string content( std::istreambuf_iterator<char>( in ), {} );
        koper_host::add_file( name, content );
        koper_host::publish_files();
        run( 32 );
        const uint32_t opened = picture();
        expect( opened != before && says( ( name + ", " ).c_str() ) && situation().find( "message" ) == std::string::npos,
            name.c_str(), __LINE__ );

        for ( int i = 0; i < 4; ++i ) {
            pinch( 2.0f, 500, 380 );
            run( 48 );
        }
        press( 4 );
        press( 2 );
        if ( board ) {
            // Turn it around, and touch it at some places.
            press( 5 );
            for ( int y = 150; y < 700; y += 130 )
                for ( int x = 60; x < 820; x += 190 ) tap( x, y );
            expect( says( "from the back" ), name.c_str(), __LINE__ );
            ++files;
            continue;
        }
        change_and_restore( entry.path(), content );
        ++files;
    }
    return files;
}

void type( const char* text, int erase = 0 ) {
    while ( erase-- > 0 ) koper_host::key( TextKeyErase );
    while ( *text ) koper_host::key( uint8_t( *text++ ) );
    run( 100 );
}

// The route of a person who changes a part, on a wide screen.
void test_app_change() {
    constexpr int VALUE = 810, NAME = 1010, CARD_ROW = 650, HEADER_ROW = 30, UNDO = 1080, SAVE = 1206;
    std::vector<ProjectFile> files;
    const std::string content = sheet( part( "100 100 0" ) + "(sheet_instances)" );
    koper_host::clear_files();
    koper_host::add_file( "one.kicad_sch", content );
    koper_host::publish_files();
    run( 400 );
    press( 2 );
    run( 800 );
    const uint32_t start = picture();
    EXPECT( !unsaved() );

    // A tap on the letters chooses the part as well.
    tap( 620, 445 );
    EXPECT( says( "chosen R1 10k" ) );
    tap( 620, 445 );
    tap( 528, 396 );
    EXPECT( says( "chosen R1 10k" ) );
    run( 800 );
    tap( VALUE, CARD_ROW );
    EXPECT( says( "typing a value" ) && koper_host::editing() );
    type( "", 3 );
    type( "4k7" );
    koper_host::key( TextKeyCancel );
    run( 200 );
    EXPECT( says( "chosen R1 10k" ) && !unsaved() );

    // The keys on the screen: 1 2 3, then the 5, then Enter.
    koper_host::has_keyboard( false );
    tap( VALUE, CARD_ROW );
    tap( 96, 660 );
    tap( 576, 332 );
    tap( 1240, 600 );
    EXPECT( says( "chosen R1 10k5" ) && says( "not saved" ) && unsaved() );

    tap( NAME, CARD_ROW );
    type( "wrong name", 2 );
    koper_host::key( TextKeySubmit );
    run( 200 );
    EXPECT( says( "Name not changed: A name starts with a letter" ) );
    tap( 300, 300 );
    tap( NAME, CARD_ROW );
    type( "R12", 2 );
    koper_host::key( TextKeySubmit );
    run( 200 );
    EXPECT( says( "chosen R12 10k5" ) );

    // Leaving with changes asks first, and Stay here keeps everything.
    tap( 60, HEADER_ROW );
    EXPECT( says( "question: Save your changes?" ) );
    tap( 640, 503 );
    EXPECT( says( "R12 10k5, not saved" ) && situation().find( "question" ) == std::string::npos );

    // A save that fails keeps the changes, one that works ends them.
    tap( SAVE, HEADER_ROW );
    EXPECT( says( "saving" ) && koper_host::take_save( files ) );
    EXPECT( files.size() == 1 && files[0].name == "one.kicad_sch" );
    EXPECT( files[0].content == replaced( replaced( content, "\"R1\"", "\"R12\"" ), "10k", "10k5" ) );
    koper_host::finish_save( false, "The disk is full" );
    run( 200 );
    EXPECT( says( "Not saved: The disk is full" ) && unsaved() );
    tap( SAVE, HEADER_ROW );
    EXPECT( koper_host::take_save( files ) && !koper_host::take_save( files ) );
    koper_host::finish_save( true, "On the disk" );
    run( 200 );
    EXPECT( says( "Saved: one.kicad_sch" ) && !unsaved() );

    // The place of Save is empty now. A second tap there does nothing.
    tap( SAVE, HEADER_ROW );
    EXPECT( !koper_host::take_save( files ) && !unsaved() );

    // Undo works after saving too.
    tap( UNDO, HEADER_ROW );
    EXPECT( says( "Undone: R12 is called R1 again" ) && unsaved() );
    tap( UNDO, HEADER_ROW );
    EXPECT( says( "Undone: R1 is 10k again" ) );

    // One tap too many on Undo, where the button is gone, must not save.
    EXPECT( unsaved() );
    tap( UNDO, HEADER_ROW );
    EXPECT( unsaved() && !koper_host::take_save( files ) && situation().find( "saving" ) == std::string::npos );
    tap( SAVE, HEADER_ROW );
    EXPECT( koper_host::take_save( files ) && files[0].content == content );
    koper_host::finish_save( true, "" );
    run( 200 );

    // Leave without saving, and the next time the file is as it was.
    tap( 300, 300 );
    if ( situation().find( "chosen" ) == std::string::npos ) tap( 528, 396 );
    tap( VALUE, CARD_ROW );
    type( "9" );
    koper_host::key( TextKeySubmit );
    run( 200 );
    EXPECT( unsaved() );
    tap( 60, HEADER_ROW );
    tap( 640, 419 );
    EXPECT( says( "Start" ) && !unsaved() );
    koper_host::publish_files();
    run( 400 );
    press( 2 );
    run( 800 );
    EXPECT( picture() == start );
}

// What a host does at a bad moment: new files, or the end of the program.
void test_app_interrupted() {
    const std::string content = sheet( part( "100 100 0" ) + "(sheet_instances)" );
    const auto open = [&]( const char* name, const std::string& text ) {
        koper_host::clear_files();
        koper_host::add_file( name, text );
        koper_host::publish_files();
        run( 400 );
        press( 2 );
        run( 800 );
    };
    const auto choose = [] {
        tap( 528, 396 );
        run( 800 );
    };

    // New files while the user types: the text goes, the files open.
    for ( const bool keyboard : { true, false } ) {
        koper_host::has_keyboard( keyboard );
        open( "one.kicad_sch", content );
        choose();
        tap( 810, 650 );
        EXPECT( says( "typing a value" ) );
        open( "empty.kicad_sch", sheet( "" ) );
        EXPECT( says( "empty.kicad_sch, 0 parts" ) && !koper_host::editing() && !unsaved() );
    }

    // Enter and new files at the same moment.
    open( "one.kicad_sch", content );
    choose();
    tap( 810, 650 );
    type( "9" );
    koper_host::key( TextKeySubmit );
    koper_host::clear_files();
    koper_host::add_file( "empty.kicad_sch", sheet( "" ) );
    koper_host::publish_files();
    run( 400 );
    EXPECT( says( "empty.kicad_sch, 0 parts" ) && !unsaved() );

    // A sheet of a larger project says so before the user types.
    open( "sub.kicad_sch", sheet( part( "100 100 0" ) ) );
    choose();
    tap( 810, 650 );
    EXPECT( says( "message: Not possible from here: This sheet is part of a project" ) && !koper_host::editing() );
    tap( 300, 300 );

    // Closing with changes asks. Stay here stays, also after a later save.
    open( "one.kicad_sch", content );
    choose();
    tap( 810, 650 );
    type( "9" );
    koper_host::key( TextKeySubmit );
    run( 200 );
    EXPECT( unsaved() );
    refuse_files();
    run( 100 );
    EXPECT( says( "message: Save your changes first" ) );
    tap( 300, 300 );
    ask_to_close();
    run( 100 );
    EXPECT( says( "question: Save your changes?" ) && !may_close() );
    tap( 640, 503 );
    EXPECT( says( "not saved" ) && !may_close() );
    ask_to_close();
    run( 100 );
    tap( 640, 335 );
    std::vector<ProjectFile> files;
    EXPECT( koper_host::take_save( files ) );
    koper_host::finish_save( true, "" );
    run( 200 );
    EXPECT( says( "Saved: one.kicad_sch" ) && !may_close() );
    tap( 1080, 30 );
    EXPECT( unsaved() );
    ask_to_close();
    run( 100 );
    tap( 640, 419 );
    EXPECT( may_close() );
}

void drag( int x, int y, int to_x, int to_y ) {
    koper_host::touch( x, y, true );
    run( 48 );
    for ( int i = 1; i <= 6; ++i ) {
        koper_host::touch( x + ( to_x - x ) * i / 6, y + ( to_y - y ) * i / 6, true );
        run( 32 );
    }
    koper_host::touch( to_x, to_y, false );
    run( 400 );
}

// Draws with a finger, from nothing to a saved file, on a wide screen.
void test_app_draw() {
    enum { PART, LINE, LABEL, MINUS, PLUS, DONE };
    constexpr int DRAW = 5, FIRST_ROW = 118, HEADER_ROW = 30, UNDO = 1080, SAVE = 1206, CARD_ROW = 650;
    std::vector<ProjectFile> files;
    koper_host::clear_files();
    koper_host::publish_files();
    run( 100 );
    tap( 572, 390 );
    while ( situation() != "Start" && situation().find( "Start," ) != 0 ) tap( 60, HEADER_ROW );

    tap( 640, 439 );
    EXPECT( says( "typing a name" ) );
    type( "lamp/x", 7 );
    koper_host::key( TextKeySubmit );
    run( 200 );
    EXPECT( says( "A name of a file cannot have" ) );
    tap( 640, 300 );
    tap( 640, 439 );
    type( "lamp", 7 );
    koper_host::key( TextKeySubmit );
    run( 200 );
    EXPECT( says( "lamp.kicad_sch, 0 parts, drawing: Tap Part to choose" ) );

    // A part from the list, a second one, and a line between them.
    press( PART );
    EXPECT( says( "Choose a part, 3" ) );
    tap( 300, FIRST_ROW );
    EXPECT( says( "Tap where it goes: Resistor" ) );
    tap( 572, 250 );
    EXPECT( says( "1 part, chosen R1 1k, drawing: Tap to choose" ) );
    press( PART );
    tap( 300, FIRST_ROW );
    tap( 772, 350 );
    EXPECT( says( "2 parts, chosen R2 1k" ) );
    press( LINE );
    tap( 200, 200 );
    EXPECT( says( "Start on a pin" ) );
    tap( 572, 296 );
    EXPECT( says( "Tap the next pin" ) );
    tap( 772, 304 );
    EXPECT( says( "Tap the pin or line where it starts" ) );

    // A corner on an empty place, and on from there.
    tap( 572, 204 );
    tap( 400, 200 );
    EXPECT( says( "Tap the next pin" ) );
    tap( 400, 450 );
    koper_host::key( TextKeyCancel );
    press( LINE );
    EXPECT( says( "drag a part" ) );

    // The part takes its lines along. A short drag counts too.
    const uint32_t before = picture();
    drag( 772, 350, 850, 420 );
    EXPECT( says( "chosen R2" ) && picture() != before );
    drag( 850, 420, 850, 440 );
    EXPECT( says( "chosen R2" ) && silent( "message" ) );
    tap( 60, 600 );

    // A name on a line, and another name.
    press( LABEL );
    tap( 400, 330 );
    type( "OUT" );
    koper_host::key( TextKeySubmit );
    run( 200 );
    EXPECT( says( "drag a part" ) );

    // A line is chosen and deleted; Undo brings it back.
    tap( 400, 400 );
    EXPECT( says( "chosen line" ) );
    const uint32_t line = picture();
    tap( 1064, CARD_ROW );
    EXPECT( picture() != line && silent( "chosen line" ) );
    tap( UNDO, HEADER_ROW );
    EXPECT( says( "message: Undone" ) );

    tap( UNDO - 122, HEADER_ROW );
    EXPECT( says( "message: Done again" ) );
    tap( UNDO, HEADER_ROW );

    // Turn and delete a part.
    tap( 572, 250 );
    EXPECT( says( "chosen R1" ) );
    tap( 504, CARD_ROW );
    EXPECT( says( "chosen R1" ) );
    tap( UNDO, HEADER_ROW );
    tap( 60, 300 );

    // After a part comes back, no other part is suddenly the chosen one.
    tap( 572, 250 );
    EXPECT( says( "chosen R1" ) );
    tap( 728, CARD_ROW );
    EXPECT( says( "1 part" ) );
    tap( 850, 440 );
    EXPECT( says( "1 part, chosen R2" ) );
    press( DONE );
    tap( UNDO, HEADER_ROW );
    EXPECT( says( "2 parts" ) && silent( "chosen" ) );
    press( DRAW );

    press( DONE );
    EXPECT( says( "2 parts" ) && silent( "drawing" ) );
    press( DRAW );
    EXPECT( says( "drawing" ) );
    tap( 60, HEADER_ROW );
    EXPECT( silent( "drawing" ) );

    tap( SAVE, HEADER_ROW );
    EXPECT( koper_host::take_save( files ) );
    EXPECT( files.size() == 1 && files[0].name == "lamp.kicad_sch" );
    Schematic s;
    EXPECT( s.load( files[0].content ) == nullptr && s.symbols.size() == 2 && s.labels.size() == 1 && s.wires.size() > 2 );
    koper_host::finish_save( true, "in a test" );
    run( 200 );
    EXPECT( !unsaved() );
    tap( 572, 390 );
}

// Check, its list, and the way to each finding.
void test_app_check() {
    // One pin of the resistor is free, and the other ends on nothing.
    koper_host::clear_files();
    koper_host::add_file( "one.kicad_sch", sheet( part( "100 100 0" ) + wire( "100 96.19", "100 80" ) + "(sheet_instances)" ) );
    koper_host::publish_files();
    run( 400 );
    press( 4 );
    EXPECT( says( "Check found: " ) );
    const std::string list = situation();
    tap( 300, 118 );
    EXPECT( says( "one.kicad_sch, 1 part, " ) && silent( "Check found" ) );
    const std::string first = situation();
    press( 4 );
    EXPECT( situation() != first );
    tap( 60, 30 );
    EXPECT( situation() == list );
    // After the last finding Check brings the list back.
    tap( 300, 118 );
    int steps = 0;
    while ( silent( "Check found" ) && ++steps < 20 ) press( 4 );
    EXPECT( steps > 0 && steps < 20 );
    tap( 1206, 30 );
    EXPECT( says( "one.kicad_sch, 1 part" ) && silent( "Check found" ) );

    // A sheet of a larger project is not checked in full, and says so.
    koper_host::clear_files();
    koper_host::add_file( "one.kicad_sch", sheet( part( "100 100 0" ) + "(hierarchical_label \"A\" (at 100 96.19 0) (uuid 9))" ) );
    koper_host::publish_files();
    run( 400 );
    press( 4 );
    tap( 300, 118 );
    EXPECT( says( "Note: Not everything was checked" ) );

    // With its main sheet among the files the check begins there by itself.
    koper_host::clear_files();
    koper_host::add_file( "a_sub.kicad_sch", sheet( part( "100 100 0" ) + "(hierarchical_label \"A\" (at 100 96.19 0) (uuid 9))" ) );
    koper_host::add_file( "main.kicad_sch", sheet( "(sheet (at 50 50) (size 20 20) (uuid 77) (property \"Sheetname\" \"S\" (at 0 0 0)) (property \"Sheetfile\" \"a_sub.kicad_sch\" (at 0 0 0)))(sheet_instances)" ) );
    koper_host::publish_files();
    run( 400 );
    tap( 300, 118 );
    EXPECT( says( "a_sub.kicad_sch" ) );
    press( 4 );
    EXPECT( says( "Check found: " ) );
    tap( 300, 118 );
    EXPECT( silent( "Not everything was checked" ) );
    for ( int i = 0; i < 5 && silent( "main.kicad_sch, " ); ++i ) tap( silent( "Check found" ) ? 60 : 1206, 30 );
    EXPECT( says( "main.kicad_sch, " ) );
}

// The example board on a wide screen: layers, both sides, and choices.
void test_app_board() {
    koper_host::clear_files();
    koper_host::publish_files();
    run( 400 );
    tap( 640, 400 ); // Puts the message about the empty choice away.
    for ( int i = 0; i < 5 && silent( "Start" ); ++i ) tap( silent( "Check found" ) && silent( "Choose a" ) ? 60 : 1206, 30 );
    tap( 640, 607 );
    EXPECT( says( "Example: blinking lights, board of 56 x 42 mm, 11 parts, from the front, 4 of 7 layers on" ) );
    const uint32_t start = picture();

    // The first layer off and on again.
    tap( 950, 146 );
    EXPECT( says( "3 of 7 layers on" ) && picture() != start );
    tap( 950, 146 );
    EXPECT( picture() == start );

    // A tap in the middle of the resistor R1, which is no copper of its own.
    tap( 200, 268 );
    EXPECT( says( "chosen Name R1; Value 330;" ) );
    tap( 200, 268 );
    EXPECT( silent( "chosen" ) && picture() == start );

    press( 5 );
    EXPECT( says( "from the back, 4 of 7" ) && picture() != start );
    press( 5 );
    EXPECT( picture() == start );
    press( 3 );
    EXPECT( picture() != start );
    press( 2 );
    run( 800 );
    EXPECT( picture() == start );

    // Without the panel the board gets the room, and a card tells the choice.
    press( 4 );
    run( 400 );
    EXPECT( picture() != start );
    press( 2 );
    run( 800 );
    tap( 640, 30 );
    EXPECT( says( "information" ) );
    tap( 640, 30 );
    press( 4 );
    press( 2 );
    run( 800 );
    EXPECT( picture() == start );
    tap( 60, 30 );
    EXPECT( says( "Start" ) );

    // A board that cannot be read never leaves the one before it on the screen: a change
    // would go to the wrong file.
    std::vector<ProjectFile> single{ { "blinking-lights.kicad_pcb", example_file( "x.kicad_pcb" ) } };
    give( single );
    koper_host::publish_files();
    run( 400 );
    EXPECT( says( "blinking-lights.kicad_pcb, board of" ) );
    single[0].content.resize( single[0].content.size() - 3 );
    give( single );
    koper_host::publish_files();
    run( 400 );
    EXPECT( says( "Start, message: blinking-lights.kicad_pcb: File is cut off" ) );
    tap( 300, 500 );

    // The example is ours, and saving it never lands on a file of the user.
    std::string own = example_file( "x.kicad_sch" );
    own.replace( own.find( "\"330\"" ), 5, "\"999\"" );
    give( { { "example-lights.kicad_sch", own }, { "other.kicad_sch", sheet( "" ) } } );
    koper_host::look_for_files( []( const std::string& name ) { return name == "example-lights-2.kicad_pcb"; } );
    koper_host::publish_files();
    run( 400 );
    tap( 1206, 30 );
    EXPECT( says( "Start" ) );
    tap( 640, 607 );
    EXPECT( says( "Example: blinking lights, board of 56 x 42 mm" ) );
    press( 6 );
    EXPECT( says( "nothing wrong" ) );
    tap( 60, 30 );
    tap( 640, 523 );
    EXPECT( says( "Example: blinking lights, 11 parts" ) );
    tap( 451, 247 );
    tap( 813, 652 );
    type( "4k7", 3 );
    koper_host::key( TextKeySubmit );
    run( 200 );
    tap( 1206, 30 );
    run( 200 );
    EXPECT( koper_host::take_save( single ) && single.size() == 1 && single[0].name == "example-lights-3.kicad_sch" );
    koper_host::finish_save( true, "" );
    run( 200 );
    tap( 60, 30 );
    koper_host::look_for_files( nullptr );

    // A board that the host has, but that was not opened, is not made again.
    koper_host::look_for_files( []( const std::string& name ) { return name == "lights.kicad_pcb"; } );
    give( { { "lights.kicad_sch", example_file( "lights.kicad_sch" ) } } );
    koper_host::publish_files();
    run( 400 );
    press( 6 );
    EXPECT( says( "There is a board already" ) && !unsaved() );
    koper_host::look_for_files( nullptr );
    koper_host::clear_files();
    koper_host::publish_files();
    run( 400 );
    tap( 300, 500 );

    // A board and a sheet together give a list; a broken board its reason.
    std::vector<ProjectFile> files{ { "a.kicad_pcb", "(kicad_pcb (version 20240108)" }, { "b.kicad_sch", sheet( "" ) }, { "c.kicad_pcb", example_file( "c.kicad_pcb" ) } };
    give( files );
    koper_host::publish_files();
    run( 400 );
    EXPECT( says( "Choose a sheet or board, 3 files" ) );
    tap( 300, 118 );
    EXPECT( says( "message: a.kicad_pcb: File is cut off" ) );
    tap( 300, 500 );
    tap( 300, 262 );
    EXPECT( says( "c.kicad_pcb, board of 56 x 42 mm" ) );
    tap( 60, 30 );
    EXPECT( says( "Choose a sheet or board, 3 files" ) );
}

// From a schematic to a board: make it, drag, draw, go to the other side, check, save.
void test_app_board_draw() {
    enum { TRACK, SIDE, LAYERS, CHECK, MINUS, PLUS, FIT, DONE };
    constexpr int BOARD = 6, HEADER_ROW = 30, UNDO = 1080, SAVE = 1206;
    std::vector<ProjectFile> files;
    koper_host::clear_files();
    koper_host::add_file( "lights.kicad_sch", example_file( "lights.kicad_sch" ) );
    koper_host::publish_files();
    run( 400 );
    press( BOARD );
    run( 800 );
    EXPECT( says( "lights.kicad_pcb, board of 36 x 40 mm, 11 parts" ) && says( "drawing on the Front: 16 connections open" ) && says( "message: A new board with every part" ) && unsaved() );
    tap( 300, 650 ); // Puts the message away.
    EXPECT( silent( "message" ) );
    press( LAYERS );
    press( FIT );
    run( 800 );

    // Every place on the screen comes from the board, so this test survives another layout.
    const std::string sheet_text = example_file( "lights.kicad_sch" );
    Schematic top;
    top.load( sheet_text );
    std::string remark;
    const auto desk = std::make_shared<Desk>();
    desk->open( make_board( netlist_of( Project(), { "lights.kicad_sch", "/" + top.uuid } ), remark ), {} );
    const auto& board = desk->board();
    const float scale = std::min( ( 1144 - 0.0f ) / ( board.size.width() + 4 ), ( 720 - 132 - 128.0f ) / ( board.size.height() + 4 ) );
    const auto touch = [&]( Point p, bool pull = false, Point to = {} ) {
        const auto x = [&]( float v ) { return int( 572 + ( v - board.size.center().x ) * scale ); };
        const auto y = [&]( float v ) { return int( 362 + ( v - board.size.center().y ) * scale ); };
        if ( pull ) drag( x( p.x ), y( p.y ), x( to.x ), y( to.y ) );
        else tap( x( p.x ), y( p.y ) );
    };
    const auto pad = [&]( const char* part, const char* number ) {
        for ( const auto& p : board.pads )
            if ( board.parts[size_t( p.part )].reference == part && p.number == number ) return p.at;
        return Point{};
    };

    // One track from pad to pad.
    press( TRACK );
    EXPECT( says( "tap the pad or track where it starts" ) );
    touch( pad( "R1", "1" ) );
    EXPECT( says( "tap the next pad" ) );
    touch( pad( "R2", "1" ) );
    EXPECT( says( "tap the pad or track where it starts" ) && silent( "message" ) );
    // Not to another net.
    touch( pad( "R1", "2" ) );
    touch( pad( "R2", "2" ) );
    EXPECT( says( "message: Not to here" ) );
    // A corner on an empty place, then through the board and on at the back.
    const Point corner{ pad( "R1", "2" ).x + 2, pad( "R1", "2" ).y + 4 };
    touch( corner );
    EXPECT( says( "drawing on the Front: tap the next pad" ) && silent( "message" ) );
    press( SIDE );
    EXPECT( says( "drawing on the Back: tap the next pad" ) && silent( "message" ) );
    touch( pad( "D1", "2" ) );
    EXPECT( says( "drawing on the Back: tap the pad or track where it starts" ) && silent( "message" ) );

    // The hand: a track, and a part that takes its tracks along.
    press( TRACK );
    EXPECT( says( "14 connections open" ) );
    touch( { pad( "R1", "1" ).x, pad( "R1", "1" ).y + 3 } );
    EXPECT( says( "chosen track" ) );
    const Point r1 = [&] {
        for ( const auto& p : board.parts )
            if ( p.reference == "R1" ) return p.box.center();
        return Point{};
    }();
    touch( r1, true, { r1.x, r1.y - 1.5f } );
    EXPECT( says( "chosen Name R1" ) && silent( "message" ) );
    tap( UNDO, HEADER_ROW );
    EXPECT( says( "Undone: R1 is back where it was" ) );

    press( CHECK );
    EXPECT( says( "Check found: 0 errors, 0 warnings, 14 open" ) );
    tap( 300, 118 );
    EXPECT( says( "Open: Not connected yet, " ) );
    press( CHECK );
    tap( 60, HEADER_ROW );
    EXPECT( says( "Check found" ) );
    tap( SAVE, HEADER_ROW );
    EXPECT( silent( "Check found" ) );

    // All steps back give the first board.
    for ( int i = 0; i < 20 && silent( "16 connections open" ); ++i ) tap( UNDO, HEADER_ROW );
    tap( 1000, 650 );
    press( FIT );
    run( 800 );
    tap( 1000, 400 );
    EXPECT( says( "16 connections open" ) );

    // All at once, seen by Check, and gone with one Undo.
    tap( 1068, 102 );
    EXPECT( says( "Drawing, " ) && says( ", busy" ) );
    for ( int i = 0; i < 100 && says( ", busy" ); ++i ) run( 100 );
    EXPECT( says( "message: All 16 connections drawn" ) );
    press( CHECK );
    EXPECT( says( "nothing wrong" ) );
    tap( 1000, 400 );
    tap( UNDO, HEADER_ROW );
    EXPECT( says( "message: Undone: The tracks that were drawn at once are gone" ) && says( "16 connections open" ) );
    // Stopped at once, it keeps what is there.
    tap( 1068, 102 );
    tap( 1068, 102 );
    EXPECT( silent( ", busy" ) && ( says( "drawn" ) || says( "Nothing drawn" ) ) );
    for ( int i = 0; i < 2 && silent( "16 connections open" ); ++i ) tap( UNDO, HEADER_ROW );
    tap( 1000, 400 );

    tap( SAVE, HEADER_ROW );
    EXPECT( koper_host::take_save( files ) && files.size() == 1 && files[0].name == "lights.kicad_pcb" );
    koper_host::finish_save( true, "" );
    run( 200 );
    EXPECT( says( "message: Saved: lights.kicad_pcb" ) && !unsaved() );

    // Back: the tools, the board, the sheet. A change there comes back as an offer.
    tap( 60, HEADER_ROW );
    EXPECT( silent( "drawing" ) );
    tap( 60, HEADER_ROW );
    EXPECT( says( "lights.kicad_sch, 11 parts" ) );
    press( BOARD );
    EXPECT( silent( "question" ) && silent( "message" ) );
    tap( 640, HEADER_ROW );
    EXPECT( says( "information" ) );
    tap( 60, HEADER_ROW );
}

void test_app( const char* folder ) {
    EXPECT( koper_host::start( 1280, 720 ) );
    run( 6000 );
    const uint32_t welcome = picture();
    tap( 640, 523 );
    const uint32_t example = picture();
    EXPECT( example != welcome );

    // A part answers a tap, and a second tap puts its card away.
    pinch( 1.0f, 640, 360 );
    tap( 451, 247 );
    const uint32_t card = picture();
    EXPECT( card != example );
    EXPECT( says( "11 parts, chosen R1" ) );
    tap( 451, 247 );
    EXPECT( picture() == example );

    press( 3 );
    EXPECT( picture() != example );
    press( 2 );
    run( 800 );
    EXPECT( picture() == example );

    // A touch that became a pinch presses nothing.
    koper_host::touch( 451, 247, true );
    run( 48 );
    koper_host::cancel_touch();
    run( 400 );
    EXPECT( picture() == example );
    tap( 451, 247 );
    EXPECT( picture() == card );
    tap( 451, 247 );

    // A sheet inside a sheet opens with a tap, and Back returns.
    koper_host::clear_files();
    koper_host::add_file( "sub.kicad_sch", sheet( part( "100 100 0" ) ) );
    koper_host::add_file( "main.kicad_sch",
        sheet( "(sheet (at 50 50) (size 60 40) (uuid 3) (property \"Sheetname\" \"Sub\" (at 50 49 0))"
               " (property \"Sheetfile\" \"sub.kicad_sch\" (at 50 91 0)))" ) );
    koper_host::publish_files();
    run( 400 );
    tap( 300, 118 ); // First row: main.kicad_sch.
    const uint32_t main = picture();
    tap( 572, 390 );
    const uint32_t sub = picture();
    EXPECT( sub != main );
    tap( 60, 30 );
    EXPECT( picture() == main );

    // On the main sheet Back goes to the list, and from there to the start.
    tap( 60, 30 );
    EXPECT( says( "Choose a sheet or board, 2 files" ) );
    tap( 1206, 30 );
    EXPECT( says( "Start" ) );
    EXPECT( picture() == welcome );

    // The example did not come from the list, so Back skips it.
    tap( 640, 523 );
    EXPECT( says( "11 parts" ) );
    tap( 60, 30 );
    EXPECT( says( "Start" ) );
    koper_host::publish_files();
    run( 400 );
    tap( 300, 118 );
    EXPECT( picture() == main );

    // Back after the main sheet went away: a message, and the sheet stays.
    tap( 572, 390 );
    EXPECT( says( "sub.kicad_sch" ) );
    koper_host::clear_files();
    koper_host::add_file( "photo.png", "x" );
    koper_host::publish_files();
    run( 100 );
    EXPECT( says( "Start, message: Choose a file" ) ); // The files of the sheet that was open are gone.
    tap( 572, 390 );

    // A broken file in a list gives its reason and leaves the list.
    koper_host::clear_files();
    koper_host::add_file( "a.kicad_sch", "(kicad_sch (version" );
    koper_host::add_file( "b.kicad_sch", sheet( "" ) );
    koper_host::publish_files();
    run( 400 );
    const uint32_t list = picture();
    tap( 300, 118 );
    EXPECT( says( "Choose a sheet or board, 2 files, message: a.kicad_sch: File is cut off" ) );
    EXPECT( picture() != list );
    tap( 300, 400 );
    EXPECT( picture() == list );

    // A tap between two frames still counts.
    koper_host::touch( 300, 190, true );
    koper_host::touch( 300, 190, false );
    run( 400 );
    EXPECT( says( "b.kicad_sch, 0 parts" ) );

    // A missing sheet says so and leaves the main sheet open.
    koper_host::clear_files();
    koper_host::add_file( "main.kicad_sch",
        sheet( "(sheet (at 50 50) (size 60 40) (uuid 3) (property \"Sheetname\" \"Sub\" (at 50 49 0))"
               " (property \"Sheetfile\" \"sub.kicad_sch\" (at 50 91 0)))" ) );
    koper_host::publish_files();
    run( 400 );
    tap( 572, 390 );
    EXPECT( picture() != main );
    tap( 572, 390 );
    EXPECT( picture() == main );

    test_app_change();
    test_app_interrupted();
    test_app_draw();
    test_app_check();
    test_app_board();
    test_app_board_draw();

    if ( !folder ) return;
    const int files = open_all( folder );
    EXPECT( files > 0 );
    std::printf( "Opened in the app: %d files\n", files );
}

// Changes many parts of one project and writes the files, so that KiCad can
// judge them. Prints each change for the script.
void write_project( const Project& project, const std::filesystem::path& out ) {
    for ( const auto& file : project.unsaved() )
        for ( const auto& entry : std::filesystem::recursive_directory_iterator( out ) )
            if ( entry.path().filename() == file.name ) std::ofstream( entry.path(), std::ios::binary ) << file.content;
}

// Moves, turns and mirrors every part. The nets must stay as they are, so a
// part that lands on something else goes back.
void move_project( Project& project, const Place& first, const Place& here ) {
    uint32_t dice = 12345;
    const auto roll = [&]( int sides ) { return int( ( dice = dice * 1103515245u + 12345u ) >> 16 ) % sides; };
    const auto open = [&]( Schematic& s ) {
        Schematic top;
        if ( top.load( text_of( project, first.file ), first.path ) ) return false;
        return s.load( text_of( project, here.file ), here.path, here.path == first.path ? nullptr : &top.uses ) == nullptr;
    };
    Schematic s;
    if ( !open( s ) ) return;
    const size_t parts = s.symbols.size();
    for ( size_t i = 0; i < parts; ++i )
        for ( int turn = 0; turn < 3; ++turn ) {
            if ( !open( s ) ) return;
            const auto before = Circuit( s ).nets();
            const Knot by{ ( roll( 13 ) - 6 ) * GRID, ( roll( 13 ) - 6 ) * GRID };
            const auto error = turn == 1 ? project.turn_part( first, here, int( i ), Project::Turn::Left )
                : turn == 2 ? project.turn_part( first, here, int( i ), Project::Turn::Mirror ) : project.move_part( first, here, int( i ), by );
            const char* words[] = { "move", "turn", "mirror" };
            if ( !error.empty() ) {
                std::printf( "refused\t%s\t%s\t%s\n", words[turn], s.symbols[i].reference.c_str(), error.c_str() );
                continue;
            }
            Schematic next;
            int broken = 1, joined = 1;
            if ( open( next ) ) Circuit::compare( before, Circuit( next ).nets(), broken, joined );
            if ( broken || joined ) project.undo();
            std::printf( "%s\t%s\t%s\t\n", broken || joined ? "landed" : "done", words[turn], s.symbols[i].reference.c_str() );
        }
}

// Puts a resistor and a capacitor on a free place, with a line between them.
bool add_parts( Project& project, const Place& first, const Place& here, std::pair<int, int>& added ) {
    for ( int y = 20; y < 180; y += 9 )
        for ( int x = 20; x < 220; x += 11 ) {
            size_t steps = 0;
            const auto good = [&]( const std::string& error ) { return error.empty() && ++steps; };
            if ( good( project.place_part( first, here, "RIZZISTA:R", { x * GRID, y * GRID }, added.first ) ) &&
                good( project.place_part( first, here, "RIZZISTA:C", { x * GRID, ( y + 10 ) * GRID }, added.second ) ) ) {
                Schematic s;
                if ( s.load( text_of( project, here.file ), here.path ) ) return false;
                const auto& r = s.symbols[size_t( added.first )];
                const auto& c = s.symbols[size_t( added.second )];
                const Circuit circuit( s );
                const auto nets = circuit.nets();
                int others = 0; // Whatever a pin landed on.
                for ( size_t i = 0; i < nets.size(); ++i )
                    for ( size_t k = 0; k < nets.size(); ++k ) {
                        const int a = circuit.terminals[i].symbol, b = circuit.terminals[k].symbol;
                        others += i != k && ( a == added.first || a == added.second ) && a != b && nets[i] == nets[k];
                    }
                if ( !others && good( project.draw_line( first, here, knot( r.pins[1].end ), knot( c.pins[0].end ) ) ) ) return true;
            }
            while ( steps-- ) project.undo();
        }
    return false;
}

int change_project( const std::filesystem::path& folder, const std::string& first_name, const std::filesystem::path& out, bool move, bool add ) {
    koper_host::clear_files();
    for ( const auto& entry : std::filesystem::recursive_directory_iterator( folder ) )
        if ( entry.path().extension() == ".kicad_sch" ) {
            std::ifstream in( entry.path(), std::ios::binary );
            koper_host::add_file( entry.path().filename().string(), std::string( std::istreambuf_iterator<char>( in ), {} ) );
        }

    Project project;
    Schematic top;
    if ( top.load( text_of( project, first_name ) ) ) return 1;
    const Place first{ first_name, "/" + top.uuid };
    int number = 0;
    std::set<std::string> moved;
    std::map<std::string, std::pair<int, int>> added;

    const std::function<void( const Place& )> walk = [&]( const Place& here ) {
        if ( move && moved.insert( here.file ).second ) move_project( project, first, here );
        Schematic s;
        if ( s.load( text_of( project, here.file ), here.path, here.path == first.path ? nullptr : &top.uses ) ) return;
        if ( add && !added.count( here.file ) && !add_parts( project, first, here, added[here.file] ) ) std::printf( "no place in %s\n", here.file.c_str() );
        for ( size_t i = 0; i < s.symbols.size() && !move && !add; ++i ) {
            // A change of another unit can have renamed this one.
            Schematic latest;
            top.load( text_of( project, first.file ), first.path );
            latest.load( text_of( project, here.file ), here.path, here.path == first.path ? nullptr : &top.uses );
            const auto part = latest.symbols[i];
            if ( part.power || part.stored_reference.empty() || part.stored_reference[0] == '#' ) continue;
            const int turn = number++;
            if ( turn % 3 == 2 ) continue;
            const Field field = turn % 3 ? Field::Name : Field::Value;
            // KiCad reads the letters of a name in a simulation, so they stay.
            const auto letters = part.stored_reference.substr( 0, part.stored_reference.find_first_of( "0123456789?" ) );
            const std::string text = field == Field::Name ? letters + std::to_string( 90000 + turn ) : "New \"" + std::to_string( turn ) + "\"";
            const auto error = project.change( first, here, part, int( i ), field, text );
            std::printf( "%s\t%s\t%s\t%s\n", field == Field::Name ? "name" : "value", part.stored_reference.c_str(), text.c_str(), error.c_str() );
        }
        for ( const auto& sheet : s.sheets ) walk( { base_name( sheet.file ), here.path + "/" + sheet.uuid } );
    };
    walk( first );

    // Which names the new parts have in each use of their sheet.
    const std::function<void( const Place& )> list = [&]( const Place& here ) {
        Schematic s;
        top.load( text_of( project, first.file ), first.path );
        if ( s.load( text_of( project, here.file ), here.path, here.path == first.path ? nullptr : &top.uses ) ) return;
        const auto [r, c] = added[here.file];
        std::printf( "added\t%s\t%s\t\n", s.symbols[size_t( r )].reference.c_str(), s.symbols[size_t( c )].reference.c_str() );
        for ( const auto& sheet : s.sheets ) list( { base_name( sheet.file ), here.path + "/" + sheet.uuid } );
    };
    if ( add ) list( first );

    write_project( project, out );
    return 0;
}

// A board of a project, for kicad_make_test.py.
int make_project_board( const std::filesystem::path& folder, const std::string& first, const std::filesystem::path& out ) {
    koper_host::clear_files();
    for ( const auto& entry : std::filesystem::recursive_directory_iterator( folder ) )
        if ( entry.path().extension() == ".kicad_sch" ) {
            std::ifstream in( entry.path(), std::ios::binary );
            koper_host::add_file( entry.path().filename().string(), std::string( std::istreambuf_iterator<char>( in ), {} ) );
        }
    return make_board_of( first, out );
}

// The electrical check of a project, for kicad_erc_test.py.
int check_project( const std::filesystem::path& folder, const std::string& first_name ) {
    koper_host::clear_files();
    for ( const auto& entry : std::filesystem::recursive_directory_iterator( folder ) )
        if ( entry.path().extension() == ".kicad_sch" ) {
            std::ifstream in( entry.path(), std::ios::binary );
            koper_host::add_file( entry.path().filename().string(), std::string( std::istreambuf_iterator<char>( in ), {} ) );
        }

    Project project;
    Schematic top;
    if ( top.load( text_of( project, first_name ) ) ) return 1;
    const auto result = electrical_check( project, { first_name, "/" + top.uuid } );
    if ( !result.problem.empty() ) std::printf( "problem\t%s\n", result.problem.c_str() );
    for ( const auto& f : result.faults )
        std::printf( "fault\t%d\t%s\t%s\t%s\t%s\t%.4f\t%.4f\t%s\n", int( f.rule ), describe( f.rule ), f.error ? "error" : "warning",
            f.sheet.file.c_str(), f.sheet.path.c_str(), double( f.at.x ), double( f.at.y ), f.detail.c_str() );
    for ( const auto& net : result.nets ) {
        std::printf( "name\t%s\n", net.name.c_str() );
        std::printf( "net" );
        for ( const auto& end : net.ends ) std::printf( "\t%s\t%s", end.part.c_str(), end.pin.c_str() );
        std::printf( "\n" );
        for ( const auto& [place, at] : net.places ) std::printf( "place\t%s\t%.4f\t%.4f\n", place.file.c_str(), double( at.x ), double( at.y ) );
    }
    return 0;
}

} // namespace


// Studio is run in a separate process: the real PocketOS host starts only once.
static int test_studio( bool portrait = false ) {
    const int w=portrait?720:1280, h=portrait?1280:720;
    const int theme_x=portrait?648:1220, theme_y=portrait?156:100;
    const int board_x=portrait?216:980, board_y=portrait?156:100;
    const int model_x=portrait?504:1110, model_y=portrait?156:100;
    enable_studio( true );
    EXPECT( koper_host::start( w, h ) );
    // The browser may receive a touch before the welcome screen is visible.
    // Do not call wake() on every frame here: the actual host must finish boot.
    for ( ; now < 1000; now += 16 ) koper_host::step( now );
    koper_host::touch( w/2, h/2+163, true );
    const auto down = now + 96;
    for ( ; now < down; now += 16 ) koper_host::step( now );
    koper_host::touch( w/2, h/2+163, false );
    for ( ; now < 6000; now += 16 ) koper_host::step( now );
    EXPECT( koper_host::frames() > 200 );
    EXPECT( says( "Start" ) );
    auto snapshot = [=]( const char* name ) {
        if ( !std::getenv( "RIZZISTA_SCREENSHOTS" ) ) return;
        std::ofstream out( std::string( std::getenv( "RIZZISTA_SCREENSHOTS" ) ) + "/" + (portrait?"portrait-":"") + name + ".ppm", std::ios::binary );
        out << "P6\n" << w << " " << h << "\n255\n";
        for ( int i = 0; i < 1280 * 720; ++i ) {
            const uint16_t p = koper_host::pixels()[i];
            const char rgb[] = { char( ( p >> 11 ) * 255 / 31 ), char( ( ( p >> 5 ) & 63 ) * 255 / 63 ), char( ( p & 31 ) * 255 / 31 ) };
            out.write( rgb, 3 );
        }
    };
    tap( w/2, h/2+163 );
    EXPECT( says( "555 Blinker" ) );
    snapshot( "schema-light" );
    const auto light = picture();
    tap( theme_x, theme_y );
    EXPECT( picture() != light );
    snapshot( "schema-dark" );
    tap( theme_x, theme_y );
    EXPECT( picture() == light );
    // Board from the current schematic, then open the live board's FENIX view.
    tap( board_x, board_y );
    EXPECT( says( ", board" ) );
    const std::string board = situation();
    snapshot( "pcb-light" );
    const auto pcb_light = picture();
    tap( theme_x, theme_y );
    EXPECT( picture() != pcb_light );
    snapshot( "pcb-dark" );
    tap( theme_x, theme_y );
    tap( model_x, model_y );
    EXPECT( says( "FENIX 3D" ) );
    snapshot( "fenix-light" );
    const auto model = picture();
    EXPECT( !unsaved() );
    pan( 80, 14 );
    run( 400 );
    EXPECT( picture() != model );
    // Top and bottom views, then each independent appearance control.
    tap(w/4,100);
    const auto top_view=picture();
    tap(w*5/12,100);
    EXPECT(picture()!=top_view);
    tap(w*7/12,100);
    if(!portrait){
        const auto iso=picture();
        tap(w-130,132+341+20);
        EXPECT(picture()!=iso);
        tap(w-130,132+341+2*45+20);
        EXPECT(picture()==iso);
    }
    for(int i=0;i<4;i++){
        const auto shown=picture();
        const int x=portrait?(w/4*i+w/8):(w-130);
        const int y=portrait?(h-62):(132+70+i*56+24);
        tap(x,y);
        EXPECT(picture()!=shown);
        tap(x,y);
        EXPECT(picture()==shown);
    }
    tap( w-60, 35 );
    snapshot( "fenix-dark" );
    tap( 60, 35 );
    EXPECT( silent( "FENIX 3D" ) );
    EXPECT( situation() == board );
    EXPECT( !unsaved() );

    Board data;
    EXPECT( !data.load( KOPER_EXAMPLE_STUDIO_BOARD ) );
    Pcb3D viewer;
    EXPECT( viewer.open( data ) );
    EXPECT( viewer.triangles() > 1000 );
    EXPECT( viewer.detailed_models() == int(data.parts.size()) );
    const auto n = data.tracks.size();
    std::vector<uint16_t> pixels( 640 * 480 ), rotated( 640 * 480 );
    EXPECT( viewer.render( 640, 480, 0xffff, pixels.data() ) );
    EXPECT( std::count_if( pixels.begin(), pixels.end(), []( uint16_t p ) { return (p>>11)>12 && ((p>>5)&63)<16 && (p&31)<10; } ) > 1000 );
    viewer.rotate( 75, 35 );
    EXPECT( viewer.render( 640, 480, 0xffff, rotated.data() ) );
    EXPECT( pixels != rotated );
    EXPECT( data.tracks.size() == n );

    // Fit centres the real PCB in either orientation, without clipping it.
    const auto fit_test=[&](int width,int height,uint16_t ground){
        viewer.reset();
        std::vector<uint16_t> image(size_t(width)*height);
        EXPECT(viewer.render(width,height,ground,image.data()));
        int lx=width,hx=-1,ly=height,hy=-1;
        for(int y=0;y<height;y++)for(int x=0;x<width;x++){
            const uint16_t p=image[size_t(y)*width+x];
            if((p>>11)>12&&((p>>5)&63)<16&&(p&31)<10){
                lx=std::min(lx,x);hx=std::max(hx,x);ly=std::min(ly,y);hy=std::max(hy,y);
            }
        }
        EXPECT(lx>width/40&&hx<width-width/40);
        EXPECT(ly>height/40&&hy<height-height/40);
        EXPECT(hx-lx>width/2||hy-ly>height/2);
    };
    fit_test(860,480,0xffff);
    fit_test(480,860,0x0000);
    EXPECT(viewer.triangles()<=120000);
    std::printf( "RIZZISTA Studio FAST: %d checks, %d failed\n", checks, failures );
    return failures ? 1 : 0;
}

int main( int argc, char** argv ) {
    std::setvbuf( stdout, nullptr, _IOLBF, 0 );
    const std::string mode = argc > 1 ? argv[1] : "";
    if ( mode == "--studio" ) return test_studio();
    if ( mode == "--studio-portrait" ) return test_studio( true );
    if ( argc == 5 && ( mode == "--change" || mode == "--move" || mode == "--add" ) )
        return change_project( argv[2], argv[3], argv[4], mode == "--move", mode == "--add" );
    if ( argc == 4 && mode == "--check" ) return check_project( argv[2], argv[3] );
    if ( argc == 3 && mode == "--board-box" ) return write_board_box( argv[2] );
    if ( ( argc == 3 || argc == 4 ) && mode == "--check-board" ) return check_board( argv[2], argc == 4 ? argv[3] : nullptr );
    if ( argc == 5 && mode == "--make-board" ) return make_project_board( argv[2], argv[3], argv[4] );
    if ( ( argc == 6 || argc == 7 ) && mode == "--auto-board" ) return auto_board( argv[2], argv[3], float( std::atof( argv[4] ) ), argv[5], argc == 7 ? std::atoi( argv[6] ) : 0 );
    if ( argc == 7 && mode == "--edit-board" ) return edit_board( argv[2], argv[3], unsigned( std::atoi( argv[4] ) ), std::atoi( argv[5] ), argv[6] ) || failures;
    if ( argc == 9 && mode == "--board" )
        return write_board( argv[2], float( std::atof( argv[3] ) ), float( std::atof( argv[4] ) ), float( std::atof( argv[5] ) ), std::atoi( argv[6] ), std::atoi( argv[7] ), argv[8] );
    if ( argc == 4 && mode == "--draw" ) return write_drawings( argv[2], std::atoi( argv[3] ) ) || failures;

    test_errors();
    test_places();
    test_repeated_sheet();
    test_arrows();
    test_layout();
    test_change();
    test_change_together();
    test_drawing();
    test_electrical();
    test_board();
    test_board_edit();
    test_make_board();
    test_app( argc > 1 ? argv[1] : nullptr );

    std::printf( "RIZZISTA tests: %d checks, %d failed\n", checks, failures );
    return failures ? 1 : 0;
}
