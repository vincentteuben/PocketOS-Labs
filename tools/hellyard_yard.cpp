//
//  PocketOS Labs - HELLYARD - writes where every piece of the yard lies, for tools/blender/yard.py
//

// Includes
#include "../src/apps/hellyard/arena.h"
#include "../src/apps/hellyard/canvas.h"
#include <cstdio>

int main() {
    using namespace hellyard;
    const Arena& arena = refinery();
    Canvas canvas;
    canvas.more( arena );
    const auto three = []( V3 v ) { std::printf( "[%.4f,%.4f,%.4f],", double( v.x ), double( v.y ), double( v.z ) ); };
    std::printf( "{\"wide\":%d,\"high\":%d,\"layout\":%u,\"pieces\":[", Canvas::WIDE, canvas.high(), canvas.layout() );
    const char* comma = "";
    for ( const Piece& p : canvas.pieces() ) {
        std::printf( "%s[", comma ), comma = ",\n";
        three( p.corner ), three( p.right ), three( p.up ), three( p.normal );
        std::printf( "%d,%d,%d,%d]", p.left, p.top, p.wide, p.high );
    }
    std::printf( "],\"solids\":[" ), comma = "";
    static constexpr const char* LOOKS[]{ "Floor", "Wall", "Deck", "Stair", "Red", "Blue", "Yellow", "Green", "Crate", "Block", "Machine", "Pillar", "Rail" };
    for ( int i = 0; i < arena.solid_count; ++i ) {
        const Solid& s = arena.solids[i];
        std::printf( "%s[", comma ), comma = ",\n";
        three( metres( s.low ) ), three( metres( s.high ) );
        std::printf( "\"%s\"]", LOOKS[int( s.look )] );
    }
    std::printf( "],\"lamps\":[" ), comma = "";
    for ( const Lamp& l : lamps() ) {
        std::printf( "%s[", comma ), comma = ",\n";
        three( l.at );
        std::printf( "[%.3f,%.3f,%.3f]]", double( l.light.x ), double( l.light.y ), double( l.light.z ) );
    }
    std::printf( "]}\n" );
}
