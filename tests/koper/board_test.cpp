//
//  PocketOS Labs - RIZZISTA - tests for boards
//

// Includes
#include "test.h"

#include "../../src/apps/koper/board.h"
#include "../../src/apps/koper/copper.h"
#include "../../src/apps/koper/ink.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace pocketos::koper;

namespace {

std::string content_of( const std::filesystem::path& path ) {
    std::ifstream in( path, std::ios::binary );
    return std::string( std::istreambuf_iterator<char>( in ), {} );
}

const std::string LAYERS = "(layers (0 \"F.Cu\" signal) (1 \"In1.Cu\" signal) (31 \"B.Cu\" signal \"Below\") (37 \"F.SilkS\" user) (44 \"Edge.Cuts\" user))";
const std::string EDGE = "(gr_rect (start 0 0) (end 40 20) (layer \"Edge.Cuts\") (width 0.1))";

std::string board_of( const std::string& content, const std::string& version = "20240108" ) {
    return "(kicad_pcb (version " + version + ") (general (thickness 1.6)) " + LAYERS + "(net 0 \"\") (net 1 \"GND\") (net 2 \"+5V\")" + EDGE + content + ")";
}

bool near( float a, float b ) { return std::fabs( a - b ) < 0.02f; }

// How many pixels the mask covers.
float covered( const Ink& ink ) {
    double sum = 0;
    for ( const uint8_t m : ink.mask() ) sum += m;
    return float( sum / 255 );
}

void test_ink() {
    Ink ink;
    ink.resize( 100, 100 );
    ink.stroke( { 50, 50 }, { 50, 50 }, 40 );
    EXPECT( std::fabs( covered( ink ) - 1256.6f ) < 6 );
    ink.stroke( { 50, 50 }, { 50, 50 }, 40 ); // Twice the same covers no more.
    EXPECT( std::fabs( covered( ink ) - 1256.6f ) < 6 );
    ink.clear();
    EXPECT( covered( ink ) == 0 );

    const auto square = [&]( float x0, float y0, float x1, float y1 ) {
        for ( const Point p : { Point{ x0, y0 }, Point{ x1, y0 }, Point{ x1, y1 }, Point{ x0, y1 } } ) ink.corner( p );
        ink.close_loop();
    };
    ink.begin_area();
    square( 10.25f, 10.5f, 30.75f, 40 );
    ink.end_area();
    EXPECT( std::fabs( covered( ink ) - 20.5f * 29.5f ) < 1 );

    // A hole, in whatever direction its outline goes; and a part outside the picture.
    for ( const bool turned : { false, true } ) {
        ink.clear();
        ink.begin_area();
        square( -50, 20, 60, 80 );
        if ( turned ) square( 40, 60, 20, 40 );
        else square( 20, 40, 40, 60 );
        ink.end_area( true );
        EXPECT( std::fabs( covered( ink ) - ( 60 * 60 - 20 * 20 ) ) < 1 );
    }

    // Far and strange places draw nothing and break nothing.
    ink.clear();
    ink.stroke( { 1e8f, 1e8f }, { 2e8f, 1e8f }, 5 );
    ink.begin_area();
    square( 1e7f, -1e7f, 2e7f, 1e7f );
    ink.end_area();
    ink.text( "far", { 1e7f, 0 }, 10, 30, 0.3f, false, 1 );
    EXPECT( covered( ink ) == 0 );
    ink.text( "R1", { 50, 50 }, 20, 30, 0, false, 1 );
    EXPECT( covered( ink ) > 50 );
}

} // namespace

void test_board() {
    test_ink();

    Board b;
    EXPECT( b.load( "" ) != nullptr );
    EXPECT( std::string( b.load( sheet( "" ) ) ) == "This is not a KiCad board" );
    EXPECT( std::string( b.load( board_of( "", "4" ) ) ).find( "very old KiCad" ) != std::string::npos );

    const std::string part = "(footprint \"Lib:Two\" (layer \"F.Cu\") (at 10 10 90) (property \"Reference\" \"R1\" (at 0 -2 90) (layer \"F.SilkS\") (effects (font (size 1 1))))"
        "(property \"Value\" \"10k\" (at 0 2 90) (layer \"F.SilkS\") (effects (font (size 1 1)) (hide yes)))"
        "(pad \"1\" smd rect (at -2 0 90) (size 1 2) (layers \"F.Cu\" \"F.Mask\") (net 1 \"GND\") (pinfunction \"A\"))"
        "(pad \"2\" thru_hole circle (at 2 0 90) (size 2 2) (drill 1) (layers \"*.Cu\") (net 2 \"+5V\")))";
    const std::string rest = "(segment (start 10 12) (end 30 12) (width 0.5) (layer \"F.Cu\") (net 1))"
        "(via (at 30 12) (size 1) (drill 0.5) (layers \"F.Cu\" \"B.Cu\") (net 1))"
        "(via blind (at 35 12) (size 1) (drill 0.5) (layers \"F.Cu\" \"In1.Cu\") (net 2))"
        "(zone (net 1) (layer \"B.Cu\") (min_thickness 0.2) (filled_polygon (layer \"B.Cu\") (pts (xy 1 1) (xy 39 1) (xy 39 5) (xy 1 5))))";
    EXPECT( b.load( board_of( part + rest ) ) == nullptr );
    EXPECT( near( b.size.width(), 40 ) && near( b.size.height(), 20 ) && b.outline.size() == 1 );
    EXPECT( b.copper == 3 && b.tracks.size() == 1 && b.vias.size() == 2 && b.placed == 1 && b.not_shown.empty() );
    EXPECT( b.layers[size_t( b.layer( "B.Cu" ) )].title == "Below" );
    EXPECT( b.parts.size() == 1 && b.parts[0].reference == "R1" && b.parts[0].value == "10k" && b.parts[0].pads == 2 );
    // A part turns to the left, so its first pad is below the middle.
    EXPECT( b.pads.size() == 2 && near( b.pads[0].at.x, 10 ) && near( b.pads[0].at.y, 12 ) && b.pads[0].function == "A" && b.nets[size_t( b.pads[0].net )] == "GND" );

    std::vector<bool> all( b.layers.size(), true ), front( b.layers.size(), false );
    front[size_t( b.layer( "F.Cu" ) )] = true;
    const int ground = b.pads[0].net;
    EXPECT( b.pad_at( { 10, 12 }, all, 0.1f ) == 0 && b.pad_at( { 10, 8 }, front, 0.1f ) == 1 && b.pad_at( { 20, 12 }, all, 0.1f ) == -1 );
    EXPECT( b.track_at( { 20, 12.2f }, front, 0.01f ) == ground && b.track_at( { 20, 13 }, front, 0.01f ) == NO_NET && b.track_at( { 20, 13 }, front, 1 ) == ground );
    EXPECT( b.area_at( { 20, 3 }, all ) == ground && b.area_at( { 20, 3 }, front ) == NO_NET );
    EXPECT( b.part_at( { 10, 10 }, false ) == 0 && b.part_at( { 30, 3 }, false ) == NO_OWNER );

    // KiCad 10 writes the name of a net where older ones have its number.
    EXPECT( b.load( board_of( "(segment (start 1 1) (end 5 1) (width 0.5) (layer \"F.Cu\") (net \"SDA\"))", "20260206" ) ) == nullptr );
    EXPECT( b.nets[size_t( b.track_at( { 3, 1 }, all, 0.1f ) )] == "SDA" && !b.newer_format );
    EXPECT( b.load( board_of( "", "20990101" ) ) == nullptr && b.newer_format );

    // What the picture leaves out is counted.
    EXPECT( b.load( board_of( "(image (at 5 5)) (zone (net 0) (layer \"F.Cu\") (keepout (tracks not_allowed)))" ) ) == nullptr && b.not_shown.size() == 2 );

    // Every way to cut a good file gives a reason, and damage never a crash.
    const std::string whole = board_of( part + rest );
    bool refused = true;
    for ( size_t size = 0; size < whole.size() - 1; size += 3 ) refused = refused && b.load( whole.substr( 0, size ) ) != nullptr;
    EXPECT( refused );
    uint32_t dice = 77;
    for ( int i = 0; i < 1500; ++i ) {
        auto damaged = whole;
        for ( int k = 0; k < 3; ++k ) {
            dice = dice * 1103515245u + 12345u;
            damaged[( dice >> 8 ) % damaged.size()] = "()\"09.-x \\e"[( dice >> 4 ) % 11];
        }
        if ( b.load( damaged ) ) continue;
        std::vector<bool> on( b.layers.size(), true );
        b.pad_at( { 10, 12 }, on, 1 ), b.track_at( { 10, 12 }, on, 1 ), b.area_at( { 10, 12 }, on ), b.part_at( { 10, 12 }, true );
    }
}

// Every layer as a picture and all pads as text, for kicad_board_test.py.
// (scale) is pixels for a millimetre, (x) and (y) are the corner at the left top.
int write_board( const char* file, float x, float y, float scale, int width, int height, const std::filesystem::path& out ) {
    Board board;
    if ( const char* error = board.load( content_of( file ) ) ) {
        std::printf( "problem\t%s\n", error );
        return 1;
    }

    Ink ink;
    ink.resize( width, height );
    const auto place = [&]( Point p ) { return Point{ ( p.x - x ) * scale, ( p.y - y ) * scale }; };
    const auto put = [&]( const BoardLayer& layer ) {
        for ( const auto& f : layer.fills ) {
            ink.begin_area();
            for ( size_t i = 0; i < f.count; ++i ) ink.corner( place( board.points[f.begin + i] ) );
            ink.end_area();
        }
        for ( const auto& s : layer.strokes ) ink.stroke( place( s.a ), place( s.b ), std::max( s.width * scale, 3.0f ) );
        // The letters are our own, so they stay out of the layers that must be the same.
        if ( layer.kind == LayerKind::Copper || layer.kind == LayerKind::Edge || layer.name.find( "CrtYd" ) != std::string::npos ) return;
        for ( const auto& t : layer.texts ) ink.text( t.value, place( t.at ), t.height * scale, t.width * scale, t.angle, t.mirrored, 1 );
    };
    for ( const auto& layer : board.layers ) {
        if ( layer.empty() && layer.kind != LayerKind::Copper ) continue;
        ink.clear();
        put( layer );
        if ( layer.kind == LayerKind::Copper ) put( board.through );
        std::ofstream picture( out / ( layer.name + ".pgm" ), std::ios::binary );
        picture << "P5 " << width << " " << height << " 255\n";
        picture.write( reinterpret_cast<const char*>( ink.mask().data() ), long( ink.mask().size() ) );
    }

    std::printf( "size\t%.3f\t%.3f\t%zu\n", double( board.size.width() ), double( board.size.height() ), board.outline.size() );
    for ( const auto& [what, number] : board.not_shown ) std::printf( "missing\t%s\t%d\n", what.c_str(), number );
    for ( const auto& p : board.parts )
        std::printf( "part\t%s\t%s\t%.4f\t%.4f\t%.2f\t%s\t%d\n", p.reference.c_str(), p.value.c_str(), double( p.at.x ), double( p.at.y ), double( p.angle ), p.back ? "bottom" : "top", p.pads );
    for ( const auto& p : board.pads )
        std::printf( "pad\t%s\t%s\t%s\t%.4f\t%.4f\n", p.part == NO_OWNER ? "" : board.parts[size_t( p.part )].reference.c_str(), p.number.c_str(), board.nets[size_t( p.net )].c_str(), double( p.at.x ), double( p.at.y ) );
    for ( const auto& layer : board.layers )
        for ( const auto& t : layer.texts ) std::printf( "text\t%s\t%s\t%.4f\t%.4f\n", layer.name.c_str(), t.value.c_str(), double( t.height ), double( t.width ) );
    for ( const auto& h : board.holes ) std::printf( "hole\t%.4f\t%.4f\t%.4f\t%d\n", double( h.drill.a.x + h.drill.b.x ) / 2, double( h.drill.a.y + h.drill.b.y ) / 2, double( h.drill.width ), h.plated );
    return 0;
}

int write_board_box( const char* file ) {
    Board board;
    if ( board.load( content_of( file ) ) ) return 1;
    std::printf( "%.5f %.5f %.5f %.5f\n", double( board.size.x0 ), double( board.size.y0 ), double( board.size.width() ), double( board.size.height() ) );
    return 0;
}

// The check of a board, for kicad_drc_test.py. Everything is named by its place in the file.
int check_board( const char* file, const char* project ) {
    Board board;
    if ( const char* error = board.load( content_of( file ) ) ) {
        std::printf( "problem\t%s\n", error );
        return 1;
    }
    Rules rules;
    if ( project ) rules.load( content_of( project ) );
    rules.follow( board );
    const Copper copper( board, rules );
    const auto result = copper.check();
    std::printf( "result\t%d\t%d\t%d\t%d\n", result.errors, result.warnings, result.left_out, result.complete );
    for ( const auto& f : result.faults ) std::printf( "fault\t%d\t%zu\t%zu\t%.4f\t%.4f\t%s\n", int( f.rule ), f.one, f.other, double( f.at.x ), double( f.at.y ), f.detail.c_str() );
    return 0;
}
