//
//  PocketOS Labs - RIZZISTA - tests for boards
//

// Includes
#include "test.h"

#include "../../src/apps/koper/board.h"
#include "../../src/apps/koper/ink.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace pocketos::koper;

namespace {

std::string content_of( const std::filesystem::path& path ) {
    std::ifstream in( path, std::ios::binary );
    return std::string( std::istreambuf_iterator<char>( in ), {} );
}

} // namespace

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
