//
//  PocketOS Labs - Koper - tests
//
//     koper-test                 tests with small drawings made here
//     koper-test FOLDER          also opens every schematic below FOLDER in the
//                                app itself, zooms, and walks through the check
//

// Includes
#include "../../src/apps/koper/koper.h"
#include "../../src/apps/koper/layout.h"
#include "../../src/koper_host/host.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace pocketos::koper;

namespace {

int failures = 0;
int checks = 0;

void expect( bool good, const char* what, int line ) {
    ++checks;
    if ( good ) return;
    ++failures;
    std::printf( "FAIL line %d: %s\n", line, what );
}

#define EXPECT( condition ) expect( ( condition ), #condition, __LINE__ )

bool near( float a, float b ) { return std::fabs( a - b ) < 0.01f; }
bool near( Point p, float x, float y ) { return near( p.x, x ) && near( p.y, y ); }


// A resistor with its pins at 3.81 above and below the middle.
const std::string LIBRARY = R"((lib_symbols (symbol "T:R" (pin_numbers hide) (pin_names (offset 0))
  (property "Reference" "R" (at 0 0 0)) (property "Value" "R" (at 0 0 0))
  (symbol "R_0_1" (rectangle (start -1 -2.54) (end 1 2.54) (stroke (width 0)) (fill (type none))))
  (symbol "R_1_1"
    (pin passive line (at 0 3.81 270) (length 1.27) (name "~" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
    (pin passive line (at 0 -3.81 90) (length 1.27) (name "~" (effects (font (size 1.27 1.27)))) (number "2" (effects (font (size 1.27 1.27)))))))))";

std::string sheet( const std::string& content, const std::string& version = "20230121" ) {
    return "(kicad_sch (version " + version + ") (generator test) (uuid 11111111-0000-0000-0000-000000000000) (paper \"A4\")\n" +
        LIBRARY + content + ")";
}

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
    for ( const auto& finding : check( schematic ) ) number += finding.problem == problem;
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

void test_layout() {
    // A neat resistor in a line gives no findings.
    const std::string neat = part( "100 100 0" ) + wire( "100 90", "100 96.19" ) + wire( "100 103.81", "100 110" );
    Schematic s;
    EXPECT( s.load( sheet( neat ) ) == nullptr );
    EXPECT( check( s ).empty() );

    EXPECT( found( wire( "10 10", "30 10" ) + wire( "20 10", "40 10" ), Problem::LinesOverlap ) == 1 );
    EXPECT( found( wire( "10 10", "20 10" ) + wire( "20 10", "40 10" ), Problem::LinesOverlap ) == 0 );
    EXPECT( found( wire( "10 10", "30 10" ) + wire( "20 0", "20 20" ), Problem::LinesOverlap ) == 0 );
    EXPECT( found( part( "100 100 0" ) + wire( "90 100", "110 100" ), Problem::LineThroughPart ) == 1 );
    EXPECT( found( part( "100 100 0" ) + part( "100.5 101 0" ), Problem::PartsOverlap ) == 1 );
    EXPECT( found( part( "100 100 0" ) + wire( "100 96.19", "100 99" ), Problem::WrongTakeOff ) == 1 );
    EXPECT( found( part( "100 100 0" ) + wire( "100 90", "100 95.8" ), Problem::NearMiss ) == 1 );

    // The name stands on a line: it moves, and then stands free.
    EXPECT( s.load( sheet( part( "100 100 0" ) + wire( "105 90", "105 120" ) ) ) == nullptr );
    const auto tidy = tidy_texts( s );
    EXPECT( tidy.moved > 0 && tidy.unsolved == 0 );
    for ( const auto& text : s.texts ) {
        const Box box = text.box();
        EXPECT( box.x1 < 105 || box.x0 > 105 );
        EXPECT( std::hypot( text.moved.x, text.moved.y ) <= MAX_TEXT_SHIFT * 1.5f );
    }

    // A tidy drawing stays exactly as its maker left it.
    EXPECT( s.load( sheet( neat ) ) == nullptr );
    EXPECT( tidy_texts( s ).moved == 0 );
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

// The buttons beside a wide screen: Open, minus, Fit, plus, Check.
void press( int index ) { tap( 1212, 130 + index * 126 ); }

int open_all( const char* folder ) {
    int files = 0;
    for ( const auto& entry : std::filesystem::recursive_directory_iterator( folder ) ) {
        if ( entry.path().extension() != ".kicad_sch" ) continue;

        std::ifstream in( entry.path(), std::ios::binary );
        const std::string name = entry.path().filename().string();
        koper_host::clear_files();
        koper_host::add_file( "empty.txt", "" );
        koper_host::publish_files();
        run( 32 );
        const uint32_t before = picture();

        koper_host::clear_files();
        koper_host::add_file( name, std::string( std::istreambuf_iterator<char>( in ), {} ) );
        koper_host::publish_files();
        run( 32 );
        const uint32_t opened = picture();
        if ( opened == before ) std::printf( "FAIL %s: the picture did not change\n", name.c_str() );
        expect( opened != before, name.c_str(), __LINE__ );

        for ( int i = 0; i < 4; ++i ) {
            pinch( 2.0f, 500, 380 );
            run( 48 );
        }
        press( 4 );
        press( 2 );
        ++files;
    }
    return files;
}

void test_app( const char* folder ) {
    EXPECT( koper_host::start( 1280, 720 ) );
    run( 6000 );
    const uint32_t welcome = picture();
    tap( 640, 495 );
    const uint32_t example = picture();
    EXPECT( example != welcome );

    // A part answers a tap, and a second tap puts its card away.
    pinch( 1.0f, 640, 360 );
    tap( 451, 247 );
    const uint32_t card = picture();
    EXPECT( card != example );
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

    if ( !folder ) return;
    const int files = open_all( folder );
    EXPECT( files > 0 );
    std::printf( "Opened in the app: %d schematics\n", files );
}

} // namespace


int main( int argc, char** argv ) {
    test_errors();
    test_places();
    test_layout();
    test_app( argc > 1 ? argv[1] : nullptr );

    std::printf( "Koper tests: %d checks, %d failed\n", checks, failures );
    return failures ? 1 : 0;
}
