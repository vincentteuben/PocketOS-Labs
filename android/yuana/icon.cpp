#include "apps/yuana/art.h"
#include <cstdio>
// Writes the portrait as width, height and RGBA.
int main() {
    static yuana::Art art; yuana::paint_figures( art, 1.5f );
    const auto& s = art.portrait;
    std::printf( "%d %d\n", s.w, s.h );
    for ( uint32_t p : s.pixels ) {
        const int a = p >> 24;
        for ( int shift : { 0, 8, 16 } ) std::putchar( a ? int( p >> shift & 255 ) * 255 / a : 0 );
        std::putchar( a );
    }
}
