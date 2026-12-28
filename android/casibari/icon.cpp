#include "apps/casibari/art.h"
#include <cstdio>
// Writes the hero as width, height and RGBA.
int main() {
    static casibari::Art art; art.make();
    const auto& s = art.hero;
    std::printf( "%d %d\n", s.size, s.size );
    for ( size_t i = 0; i < s.color.size(); ++i ) {
        const int p = s.color[i];
        for ( int v : { ( p >> 11 ) * 255 / 31, ( p >> 5 & 63 ) * 255 / 63, ( p & 31 ) * 255 / 31, int( s.alpha[i] ) } ) std::putchar( v );
    }
}
