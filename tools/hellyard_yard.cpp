//
//  PocketOS Labs - HELLYARD - writes where every piece of the yard lies, for tools/blender/yard.py
//

// Includes
#include "../src/apps/hellyard/arena.h"
#include "../src/apps/hellyard/canvas.h"
#include <cstdio>
#include <cstdlib>

int main( int count, char** given ) { // The number of the field.
    using namespace hellyard;
    const Arena& arena = field( count > 1 ? std::atoi( given[1] ) : 0 );
    const Air& air = air_of( arena.field );
    Canvas canvas;
    canvas.more( arena );
    const auto three = []( V3 v ) { std::printf( "[%.4f,%.4f,%.4f],", double( v.x ), double( v.y ), double( v.z ) ); };
    std::printf( "{\"field\":%d,\"sun\":[", arena.field ), three( air.to_sun ), three( air.sun );
    std::printf( "null],\"sky\":[" );
    for ( const V3& v : air.sky ) three( v );
    three( air.glow );
    std::printf( "null],\"wide\":%d,\"high\":%d,\"layout\":%u,\"pieces\":[", Canvas::WIDE, canvas.high(), canvas.layout() );
    const char* comma = "";
    for ( const Piece& p : canvas.pieces() ) {
        std::printf( "%s[", comma ), comma = ",\n";
        three( p.corner ), three( p.right ), three( p.up ), three( p.normal );
        std::printf( "%d,%d,%d,%d]", p.left, p.top, p.wide, p.high );
    }
    std::printf( "],\"solids\":[" ), comma = "";
    static constexpr const char* LOOKS[]{ "Floor", "Wall", "Deck", "Stair", "Red", "Blue", "Yellow", "Green", "Crate", "Block", "Machine", "Pillar", "Rail",
        "Stone", "Brick", "Hull", "Keel", "Cabin", "Plaster", "Tile", "Sign", "RedHouse", "BlueHouse", "YellowHouse", "GreenHouse" };
    for ( int i = 0; i < arena.solid_count; ++i ) {
        const Solid& s = arena.solids[i];
        std::printf( "%s[", comma ), comma = ",\n";
        three( metres( s.low ) ), three( metres( s.high ) );
        std::printf( "\"%s\"]", LOOKS[int( s.look )] );
    }
    std::printf( "],\"lamps\":[" ), comma = "";
    for ( const Lamp& l : air.lamps ) {
        std::printf( "%s[", comma ), comma = ",\n";
        three( l.at );
        std::printf( "[%.3f,%.3f,%.3f]]", double( l.light.x ), double( l.light.y ), double( l.light.z ) );
    }
    std::printf( "]}\n" );
}
