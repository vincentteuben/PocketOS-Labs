//
//  PocketOS Labs - draws the graphic contract, src/apps/bomdia/design.svg
//  Heroes, weapons, the real arena, the screens, and the promises before and after.
//

// Includes
#include "../../src/apps/bomdia/arena.h"
#include "cards.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace bomdia;
using namespace bomdia_cards;

namespace {

std::FILE* out = nullptr;

__attribute__( ( format( printf, 1, 2 ) ) ) void svg( const char* format, ... ) {
    va_list args;
    va_start( args, format );
    std::vfprintf( out, format, args );
    va_end( args );
}

void words( int x, int y, const char* style, const char* text ) { svg( "<text x=\"%d\" y=\"%d\" class=\"%s\">%s</text>\n", x, y, style, text ); }
void box( int x, int y, int w, int h, int round, const char* colour ) { svg( "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"%d\" fill=\"%s\"/>\n", x, y, w, h, round, colour ); }
void use( const char* name, int x, int y, int hundredths, bool turned = false ) {
    if ( turned ) svg( "<use href=\"#%s\" transform=\"translate(%d %d) scale(-%d.%02d %d.%02d)\"/>\n", name, x, y, hundredths / 100, hundredths % 100, hundredths / 100, hundredths % 100 );
    else svg( "<use href=\"#%s\" transform=\"translate(%d %d) scale(%d.%02d)\"/>\n", name, x, y, hundredths / 100, hundredths % 100 );
}

void symbols() {
    svg( "<defs>\n<style>text{font-family:PocketOS-SemiBold,Helvetica,Arial,sans-serif;font-weight:600;fill:#fff3e2}"
        ".title{font-size:76px;fill:#ffb52e;font-weight:800}.head{font-size:30px;fill:#ffb52e}.name{font-size:20px}.small{font-size:15px;fill:#d9b9a8}"
        ".mid{font-size:15px;text-anchor:middle}.big{font-size:44px;text-anchor:middle;font-weight:800}.nr{font-size:14px;fill:#2a1420;text-anchor:middle}"
        ".quote{font-size:19px;font-style:italic;fill:#ffd98a}</style>\n" );
    svg( "<linearGradient id=\"dusk\" x1=\"0\" y1=\"0\" x2=\"0\" y2=\"1\"><stop offset=\"0\" stop-color=\"#2a1748\"/><stop offset=\".55\" stop-color=\"#b8405a\"/><stop offset=\"1\" stop-color=\"#ffa24a\"/></linearGradient>\n" );
    svg( "<radialGradient id=\"fire\"><stop offset=\"0\" stop-color=\"#fff\"/><stop offset=\".3\" stop-color=\"#ffe27a\"/><stop offset=\".65\" stop-color=\"#ff7a1e\"/><stop offset=\"1\" stop-color=\"#c22a10\" stop-opacity=\"0\"/></radialGradient>\n" );

    // The heroes stand on (0, 0) and are 200 high. They look to the right.
    static constexpr const char* HERO =
        "<g id=\"%s\"><path d=\"M-34-92L-30-8h-14v8h34l6-70l12 70h34v-8h-16l-4-84z\" fill=\"%s\"/><path d=\"M-32-50h26v10h-26zM8-50h24v10H8z\" fill=\"#17131c\"/>"
        "<path d=\"M-46 0v-14h38V0zM8 0v-14h36V0z\" fill=\"#17131c\"/><path d=\"M-48-158Q0-176 46-158L36-92h-72z\" fill=\"%s\"/><path d=\"M-34-150h64l-6 40h-52z\" fill=\"%s\"/>"
        "<path d=\"M-34-98h70v12h-70z\" fill=\"#17131c\"/><path d=\"M-6-98h14v12H-6z\" fill=\"#ffcf4a\"/>"
        "<path d=\"M-48-158q-20 6-20 30l10 30l18-6l-4-22zM46-158q18 6 18 28l-6 22l28 6l-2 16l-46-6l-4-20z\" fill=\"%s\"/>"
        "<path d=\"M-12-180h24v20h-24z\" fill=\"%s\"/><path d=\"M-22-214h42q6 24-2 38l-14 8h-18q-12-12-8-46z\" fill=\"%s\"/>%s</g>\n";
    svg( HERO, "kadushi", "#2f4a34", "#2a6fc4", "#ffd23f", "#9a5f3c", "#9a5f3c", "#9a5f3c",
        "<path d=\"M-8-202h34v10H-8z\" fill=\"#17131c\"/><path d=\"M-8-202l34 0-2 3h-32z\" fill=\"#5fd0ff\"/><path d=\"M-26-212l-8-14 12 4 0-18 10 14 8-16 6 16 12-10-2 14 10-2-8 12z\" fill=\"#3f9a48\"/><path d=\"M4-180h16v4H4z\" fill=\"#3a1a14\"/>" );
    svg( HERO, "dijk", "#3a4660", "#ff7a1e", "#f3efe6", "#f0c09a", "#f0c09a", "#f0c09a",
        "<path d=\"M-26-218h48v12h-48z\" fill=\"#e8c860\"/><path d=\"M-26-210q-6 24 2 34h6v-30z\" fill=\"#e8c860\"/><path d=\"M0-184q12-8 24 0l-2 14q-14 8-24 0z\" fill=\"#d8b04a\"/><path d=\"M4-179h16v3H4z\" fill=\"#7a3a24\"/><circle cx=\"12\" cy=\"-196\" r=\"3\" fill=\"#234\"/>" );
    // The weapons point to the right and are about 300 wide.
    svg( "<g id=\"hagelbui\"><path d=\"M0 34L70 14h40v22L74 44 20 74q-16-6-20-40z\" fill=\"#8a4a24\"/><path d=\"M12 40L74 22v6L16 50z\" fill=\"#b8703c\"/><path d=\"M84 10h70v26H84z\" fill=\"#5a5f6e\"/><path d=\"M84 10h70v7H84z\" fill=\"#8d94a6\"/>"
        "<path d=\"M150 6h150v11H150zM150 20h150v11H150z\" fill=\"#3a3e4c\"/><path d=\"M150 6h150v4H150zM150 20h150v4H150z\" fill=\"#7a8094\"/><path d=\"M160 31h80l-6 16h-70z\" fill=\"#8a4a24\"/><path d=\"M104 36q2 18 20 16v-6q-10 0-12-10z\" fill=\"#2a2d38\"/><path d=\"M292 0h8v6h-8z\" fill=\"#ffcf4a\"/></g>\n" );
    svg( "<g id=\"ratel\"><path d=\"M0 20h40v44H0z\" fill=\"#2c303c\"/><path d=\"M36 8h90v58H36z\" fill=\"#4c5264\"/><path d=\"M36 8h90v12H36z\" fill=\"#7e869c\"/><path d=\"M50 0h50v8H50z\" fill=\"#2c303c\"/><path d=\"M126 14h22v44h-22z\" fill=\"#ff9a2e\"/>"
        "<path d=\"M148 14h146v8H148zM148 26h146v8H148zM148 38h146v8H148zM148 50h146v8H148z\" fill=\"#5a6074\"/><path d=\"M148 14h146v3H148zM148 26h146v3H148zM148 38h146v3H148zM148 50h146v3H148z\" fill=\"#a4acc2\"/><path d=\"M200 10h10v52h-10zM282 8h18v56h-18z\" fill=\"#2c303c\"/>"
        "<path d=\"M60 66h50l8 40H52z\" fill=\"#5c7a3c\"/><path d=\"M58 78h54v5H57z\" fill=\"#ffcf4a\"/></g>\n" );
    svg( "<g id=\"vuurpijl\"><path d=\"M0 12h26v44H0z\" fill=\"#2c303c\"/><path d=\"M20 16h230v36H20z\" fill=\"#5c7a3c\"/><path d=\"M20 16h230v10H20z\" fill=\"#8fb060\"/><path d=\"M90 12h12v44H90zM196 12h12v44h-12z\" fill=\"#2c303c\"/><path d=\"M110 52h22l8 40h-22z\" fill=\"#2c303c\"/><path d=\"M112 0h50v12h-50z\" fill=\"#2c303c\"/><path d=\"M156 2h8v8h-8z\" fill=\"#ff4a3a\"/>"
        "<path d=\"M250 20l34 0 22 14-22 14h-34z\" fill=\"#e23a24\"/><path d=\"M250 20h10v28h-10z\" fill=\"#fff\"/></g>\n" );
    svg( "<g id=\"bliksem\"><path d=\"M0 20l50-8v44L6 66z\" fill=\"#2c303c\"/><path d=\"M46 6h90v54H46z\" fill=\"#3a3468\"/><path d=\"M46 6h90v10H46z\" fill=\"#7a6fd0\"/><path d=\"M136 10h160l10 10H136zM136 46h170l-10 10H136z\" fill=\"#4a4486\"/><path d=\"M136 24h160v18H136z\" fill=\"#5fe8ff\"/><path d=\"M136 30h160v6H136z\" fill=\"#fff\"/>"
        "<path d=\"M160 8h12v50h-12zM204 8h12v50h-12zM248 8h12v50h-12z\" fill=\"#2c303c\"/><path d=\"M70 60h26l6 34H78z\" fill=\"#2c303c\"/><circle cx=\"90\" cy=\"34\" r=\"12\" fill=\"#5fe8ff\"/><circle cx=\"90\" cy=\"34\" r=\"6\" fill=\"#fff\"/></g>\n" );
    svg( "<g id=\"dynamiet\"><path d=\"M0 20h90v16H0zM0 38h90v16H0zM6 4h90v16H6z\" fill=\"#d8301e\"/><path d=\"M0 20h90v4H0zM0 38h90v4H0zM6 4h90v4H6z\" fill=\"#ff6a4a\"/><path d=\"M26 2h14v54H26zM62 2h14v54H62z\" fill=\"#2c303c\"/><path d=\"M94 12q22-18 34 2\" stroke=\"#e8d8b0\" stroke-width=\"4\" fill=\"none\"/><circle cx=\"130\" cy=\"16\" r=\"14\" fill=\"url(#fire)\"/></g>\n" );
    svg( "<g id=\"vat\"><path d=\"M-15-44h30V0h-30z\" fill=\"#d8301e\"/><path d=\"M-17-46h34v5h-34zM-17-31h34v4h-34zM-17-16h34v4h-34zM-17-4h34v4h-34z\" fill=\"#8a1a12\"/><path d=\"M0-28l7 10h-14z\" fill=\"#ffcf4a\"/></g>\n" );
    svg( "<g id=\"boem\"><path d=\"M0-60l14 26 26-20-4 32 36-4-26 24 34 14-38 6 14 32-32-16-8 36-16-32-26 22 4-34-36 0 26-22-30-18 38-4-10-32 28 18z\" fill=\"#ff7a1e\"/><circle r=\"40\" fill=\"url(#fire)\"/></g>\n" );
    // The refinery behind the screens, 560 by 315.
    svg( "<g id=\"scene\"><path d=\"M0 0h560v315H0z\" fill=\"url(#dusk)\"/><path d=\"M30 170V70h16v100zM70 170V40h12v130zM420 170V58h14v112zM470 170v-60q30-20 60 0v60zM110 170v-44q34-16 68 0v44zM350 170v-30h50v30z\" fill=\"#2a1430\"/>"
        "<path d=\"M76 40q-12-16 2-34q-2 14 8 18q2 10-10 16zM427 58q-12-16 2-34q-2 14 8 18q2 10-10 16z\" fill=\"#ffcf4a\"/><path d=\"M0 170h560v145H0z\" fill=\"#4a3a44\"/><path d=\"M0 170h560L560 180H0zM120 315l110-145h6L150 315zM420 315L330 170h-6l66 145z\" fill=\"#3a2c38\"/>"
        "<path d=\"M0 130h120v84H0z\" fill=\"#b8322a\"/><path d=\"M10 130h5v84h-5zM30 130h5v84h-5zM50 130h5v84h-5zM70 130h5v84h-5zM90 130h5v84h-5z\" fill=\"#8a2220\"/><path d=\"M440 140h120v80H440z\" fill=\"#2a6fa4\"/><path d=\"M455 140h5v80h-5zM480 140h5v80h-5zM505 140h5v80h-5zM530 140h5v80h-5z\" fill=\"#1c4f7a\"/></g>\n</defs>\n" );
}

void number( int x, int y, const char* text ) {
    svg( "<circle cx=\"%d\" cy=\"%d\" r=\"17\" fill=\"#ffb52e\"/>\n", x, y );
    words( x, y + 5, "nr", text );
}

const char* colour_of( Look look ) {
    switch ( look ) {
    case Look::Red: return "#c23a2c";
    case Look::Blue: return "#2f74ac";
    case Look::Yellow: return "#d8a12e";
    case Look::Green: return "#4c8a4a";
    case Look::Crate: return "#a8743c";
    case Look::Block: return "#a8a2a4";
    case Look::Machine: return "#5c6478";
    case Look::Pillar: return "#4a4650";
    case Look::Deck: return "#8d8794";
    case Look::Stair: return "#77717e";
    case Look::Rail: return "#ffcf4a";
    case Look::Wall: return "#7a5a5c";
    default: return "#4a3a44";
    }
}

// The real arena from above, low things first.
void map( int left, int top, int size ) {
    const Arena& arena = refinery();
    const auto at = [&]( int32_t mm ) { return int( int64_t( mm + 23000 ) * size / 46000 ); };
    std::vector<Solid> all( arena.solids, arena.solids + arena.solid_count );
    std::stable_sort( all.begin(), all.end(), []( const Solid& a, const Solid& b ) { return a.high.y < b.high.y; } );
    svg( "<g id=\"arena\">\n" );
    for ( const Solid& s : all ) {
        // North is up: z goes up on the page.
        const int x = left + at( s.low.x ), y = top + size - at( s.high.z ), w = at( s.high.x ) - at( s.low.x ), h = at( s.high.z ) - at( s.low.z );
        if ( s.look != Look::Floor ) svg( "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"#1a0e18\" opacity=\".5\"/>\n", x + int( s.high.y / 900 ), y + int( s.high.y / 900 ), w, h );
        svg( "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"%s\"/>\n", x, y, w, h, colour_of( s.look ) );
    }
    const auto dot = [&]( const Spot& s, int r, const char* colour ) { svg( "<circle cx=\"%d\" cy=\"%d\" r=\"%d\" fill=\"%s\" stroke=\"#1a0e18\" stroke-width=\"2\"/>\n", left + at( s.x ), top + size - at( s.z ), r, colour ); };
    for ( int i = 0; i < arena.barrel_count; ++i ) dot( arena.barrels[i], 7, "#ff5a2e" );
    for ( int i = 0; i < arena.pad_count; ++i ) dot( arena.pads[i].at, 12, "#5fe8ff" );
    for ( int i = 0; i < arena.store_count; ++i ) {
        const Spot& s = arena.stores[i].at;
        dot( s, 11, "#fff3e2" );
        svg( "<text x=\"%d\" y=\"%d\" class=\"nr\" style=\"font-size:13px\">%c</text>\n", left + at( s.x ), top + size - at( s.z ) + 5, "+HKRBD"[int( arena.stores[i].kind )] );
    }
    for ( int i = 0; i < STARTS; ++i ) dot( arena.starts[i].at, 13, i % 2 ? "#ff7a1e" : "#2a8fe4" );
    svg( "</g>\n" );
}

void cards( int left, int top ) {
    constexpr int WIDE = 560, HIGH = 262;
    for ( int n = 0; n < CARD_COUNT; ++n ) {
        const Card& card = CARDS[n];
        const int x = left + n % 3 * ( WIDE + 20 ), y = top + n / 3 * ( HIGH + 20 );
        const int columns = int( std::strlen( card.rows[0] ) ), cell = 168 / columns, wide = columns * cell;
        svg( "<g id=\"belofte-%s-%d\">\n", card.promise, n + 1 );
        box( x, y, WIDE, HIGH, 14, "#3d2136" );
        number( x + 28, y + 28, card.promise );
        words( x + 56, y + 35, "name", card.title );
        for ( int f = 0; f < 3; ++f ) {
            const Moment& m = card.moments[f];
            const int fx = x + 16 + f * 180, fy = y + 60, floor = fy + 100;
            svg( "<svg x=\"%d\" y=\"%d\" width=\"168\" height=\"120\"><rect width=\"168\" height=\"120\" rx=\"4\" fill=\"url(#dusk)\"/><path d=\"M0 100h168v20H0z\" fill=\"#4a3a44\"/>\n", fx, fy );
            const int start = ( 168 - wide ) / 2;
            int ax = 0, bx = 0, barrels = 0, left_over = m.barrels, all = 0;
            for ( int c = 0; c < columns; ++c ) all += card.rows[2][c] == 'o';
            for ( int c = 0; c < columns; ++c ) {
                const int middle = start + c * cell + cell / 2;
                switch ( card.rows[2][c] ) {
                case 'A': ax = middle; break;
                case 'B': bx = middle; break;
                case '#': svg( "<path d=\"M%d 26h%dv74h-%dz\" fill=\"#8d8794\"/>\n", middle - cell / 2, cell, cell ); break;
                case 'o':
                    ++barrels;
                    if ( barrels > all - left_over ) use( "vat", middle, 100, 55 );
                    else use( "boem", middle, 84, 38 );
                    break;
                default: break;
                }
            }
            const bool a_out = !m.a, b_out = !m.b;
            const int hand = 100 - 30;
            // What flies through the air.
            if ( card.does == Does::Bolt && f == 1 ) svg( "<path d=\"M%d %dL168 %d\" stroke=\"#5fe8ff\" stroke-width=\"7\" opacity=\".6\"/><path d=\"M%d %dL168 %d\" stroke=\"#fff\" stroke-width=\"3\"/>\n", ax + 8, hand, hand + 8, ax + 8, hand, hand + 8 );
            if ( card.does == Does::Shotgun && f ) for ( int i = -2; i <= 2; ++i ) svg( "<path d=\"M%d %dL%d %d\" stroke=\"#ffe27a\" stroke-width=\"2\"/>\n", ax + 8, hand, bx - 4, hand + i * 5 );
            if ( card.does == Does::Minigun && f == 1 ) svg( "<path d=\"M%d %dL%d 84\" stroke=\"#ffe27a\" stroke-width=\"3\" stroke-dasharray=\"9 6\"/>\n", ax + 8, hand, ax + 60 );
            const bool rockets = card.does == Does::Rocket || card.does == Does::BothRocket;
            if ( rockets && f == 1 ) {
                svg( "<path d=\"M%d %dh%d\" stroke=\"#ff9a2e\" stroke-width=\"6\" opacity=\".7\"/><path d=\"M%d %dl12 4-12 4z\" fill=\"#e23a24\"/>\n", ax + 12, hand, 34, ax + 46, hand - 4 );
                if ( card.does == Does::BothRocket ) svg( "<path d=\"M%d %dh-%d\" stroke=\"#ff9a2e\" stroke-width=\"6\" opacity=\".7\"/><path d=\"M%d %dl-12 4 12 4z\" fill=\"#e23a24\"/>\n", bx - 12, hand + 10, 34, bx - 46, hand + 6 );
            }
            if ( card.does == Does::Dynamite && f == 1 ) use( "dynamiet", bx - 6, 82, 22 );
            if ( card.does == Does::Rocket && f == 2 && card.promise[1] == '6' ) use( "boem", start + 7 * cell - 12, hand, 42 );
            if ( card.does == Does::OwnFeet && f ) use( "boem", ax, 92, 45 );
            if ( ax && !a_out ) use( "kadushi", ax, 100, 26 );
            if ( bx && !b_out ) use( "dijk", bx, 100, 26, true );
            if ( a_out ) use( "boem", ax, 74, 52 );
            if ( bx && b_out ) use( "boem", bx, 74, 52 );
            svg( "</svg>\n" );
            // Health, as in the game.
            const auto bar = [&]( int bx0, int health, const char* colour ) {
                box( bx0, floor + 28, 78, 9, 4, "#1a0e18" );
                if ( health > 0 ) box( bx0, floor + 28, 78 * health / 100, 9, 4, colour );
            };
            bar( fx, m.a, "#2a8fe4" );
            if ( m.b >= 0 ) bar( fx + 90, m.b, "#ff7a1e" );
            svg( "<text x=\"%d\" y=\"%d\" class=\"small\">%d%s</text>\n", fx, floor + 55, m.a, m.a_points ? " en 1 punt" : "" );
            if ( m.b >= 0 ) svg( "<text x=\"%d\" y=\"%d\" class=\"small\" text-anchor=\"end\">%d%s</text>\n", fx + 168, floor + 55, m.b, m.b_points ? " en 1 punt" : "" );
            words( fx, floor + 80, "small", m.caption );
            if ( f ) svg( "<path d=\"M%d %dl8 7l-8 7z\" fill=\"#ffb52e\"/>\n", fx - 10, fy + 52 );
        }
        svg( "</g>\n" );
    }
}

void screen( int x, int y, const char* id, const char* title ) {
    svg( "<g id=\"%s\">\n", id );
    words( x, y - 12, "name", title );
    svg( "<use href=\"#scene\" transform=\"translate(%d %d)\"/>\n", x, y );
}

void button( int x, int y, int w, const char* text, bool main ) {
    box( x, y, w, 44, 10, main ? "#ffb52e" : "#5c3450" );
    svg( "<text x=\"%d\" y=\"%d\" class=\"mid\" style=\"font-size:18px;fill:%s\">%s</text>\n", x + w / 2, y + 29, main ? "#2a1420" : "#fff3e2", text );
}

} // namespace


int main( int argc, char** argv ) {
    if ( argc < 2 || !( out = std::fopen( argv[1], "wb" ) ) ) return 1;
    constexpr int HIGH = 3340;
    svg( "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1780\" height=\"%d\" viewBox=\"0 0 1780 %d\">\n", HIGH, HIGH );
    svg( "<title>BOM DIA, het grafische contract</title>\n<desc>Gemaakt door tests/bomdia/design.cpp. Elke tekening bij een belofte wordt door tests/bomdia/drawings_test.cpp met de echte spelregels nagespeeld.</desc>\n" );
    symbols();
    box( 0, 0, 1780, HIGH, 0, "#2a1428" );

    // The poster.
    svg( "<svg x=\"0\" y=\"0\" width=\"1780\" height=\"430\" viewBox=\"0 60 560 135\" preserveAspectRatio=\"xMidYMid slice\"><use href=\"#scene\"/></svg>\n" );
    use( "boem", 890, 225, 270 );
    use( "kadushi", 560, 418, 165 );
    use( "dijk", 1220, 418, 165, true );
    use( "ratel", 625, 338, 78 );
    use( "vuurpijl", 1155, 345, 78, true );
    svg( "<text x=\"890\" y=\"258\" class=\"title\" text-anchor=\"middle\" style=\"font-size:120px;stroke:#2a1428;stroke-width:14px;paint-order:stroke\">BOM DIA</text>\n" );
    svg( "<text x=\"890\" y=\"308\" class=\"mid\" style=\"font-size:26px;stroke:#2a1428;stroke-width:6px;paint-order:stroke\">Aruba tegen Nederland</text>\n" );
    words( 40, 60, "head", "Het grafische contract" );
    words( 30, 468, "small", "Een schietspel voor twee spelers via internet. Dit blad is getekend voordat het spel gebouwd werd. De computer speelt elke belofte na; klopt het spel niet, dan wordt de test rood." );

    words( 30, 524, "head", "De helden" );
    box( 30, 540, 560, 270, 14, "#3d2136" );
    use( "kadushi", 130, 792, 110 );
    words( 230, 588, "name", "Kadushi, van Aruba" );
    words( 230, 616, "small", "Stug als de cactus waar hij naar heet." );
    words( 230, 666, "quote", "\xe2\x80\x9e" "Bon dia. Of eigenlijk: BOM dia.\xe2\x80\x9d" );
    words( 230, 696, "quote", "\xe2\x80\x9e" "Warm h\xc3\xa8? Dat ben ik.\xe2\x80\x9d" );
    words( 230, 726, "quote", "\xe2\x80\x9e" "Ayo! En doe de deur dicht.\xe2\x80\x9d" );
    box( 610, 540, 560, 270, 14, "#3d2136" );
    use( "dijk", 710, 792, 110 );
    words( 810, 588, "name", "Dijk, uit Nederland" );
    words( 810, 616, "small", "Houdt alles tegen, behalve zijn mond." );
    words( 810, 666, "quote", "\xe2\x80\x9e" "Code rood, vriend.\xe2\x80\x9d" );
    words( 810, 696, "quote", "\xe2\x80\x9e" "Dat was de storm. Nu de vloed.\xe2\x80\x9d" );
    words( 810, 726, "quote", "\xe2\x80\x9e" "Doe normaal? Dit IS normaal.\xe2\x80\x9d" );
    box( 1190, 540, 560, 270, 14, "#3d2136" );
    words( 1214, 584, "name", "Zo win je" );
    static constexpr const char* WIN[6]{ "Wie het eerst 10 punten heeft, wint (R8).", "Is iemand af, dan staat hij na 2 seconden weer op (R6).", "Hij begint ver van de ander en is dan 1 seconde veilig.",
        "Je eigen ontploffing doet jou de helft (R5).", "Met een vuurpijl aan je voeten spring je hoger (W8).", "Voorraad ligt na 15 seconden weer klaar (R9)." };
    for ( int i = 0; i < 6; ++i ) words( 1214, 622 + i * 30, "small", WIN[i] );

    words( 30, 870, "head", "De wapens" );
    struct Arm { const char *drawing, *name, *one, *two, *rule; };
    static constexpr Arm ARMS[5]{ { "hagelbui", "Hagelbui", "10 korrels, raakt breed", "raakt nooit leeg", "W1" }, { "ratel", "Ratel", "15 kogels per seconde", "eerst 100, hoogstens 200", "W2" },
        { "vuurpijl", "Vuurpijl", "ontploft, tot 4,5 meter ver", "eerst 5, hoogstens 20", "W3" }, { "bliksem", "Bliksem", "dwars door alles heen", "eerst 3, hoogstens 10", "W4" },
        { "dynamiet", "Dynamiet", "stuitert, ontploft na 1,5 s", "eerst 2, hoogstens 5", "W5" } };
    for ( int i = 0; i < 5; ++i ) {
        const int x = 30 + i * 348;
        box( x, 886, 328, 216, 14, "#3d2136" );
        number( x + 28, 914, ARMS[i].rule );
        words( x + 56, 921, "name", ARMS[i].name );
        use( ARMS[i].drawing, x + ( i == 4 ? 96 : 24 ), 945, i == 4 ? 105 : 92 );
        words( x + 20, 1060, "small", ARMS[i].one );
        words( x + 20, 1082, "small", ARMS[i].two );
    }

    words( 30, 1160, "head", "De schermen" );
    screen( 30, 1206, "scherm-titel", "Begin" );
    svg( "<text x=\"310\" y=\"1290\" class=\"big\" style=\"font-size:74px;fill:#ffb52e\">BOM DIA</text>\n" );
    button( 160, 1330, 300, "Tegen de computer", true );
    button( 160, 1384, 300, "Tegen elkaar", false );
    svg( "<text x=\"310\" y=\"1462\" class=\"mid\">rustig, gewoon of pittig</text>\n</g>\n" );
    screen( 610, 1206, "scherm-spel", "Spelen: je ziet door zijn ogen, met je wapen in beeld" );
    use( "dijk", 900, 1420, 50, true );
    use( "boem", 1000, 1360, 90 );
    use( "vat", 820, 1420, 80 );
    svg( "<g transform=\"translate(1060 1462) rotate(-158) scale(.95 -.95)\"><use href=\"#vuurpijl\"/></g>\n" );
    svg( "<path d=\"M876 1363h10M894 1363h10M890 1349v10M890 1367v10\" stroke=\"#fff\" stroke-width=\"3\"/>\n" );
    box( 624, 1480, 130, 12, 5, "#1a0e18" );
    box( 624, 1480, 96, 12, 5, "#ff4f4a" );
    words( 624, 1472, "name", "73" );
    svg( "<text x=\"1156\" y=\"1504\" class=\"name\" text-anchor=\"end\">5 pijlen</text>\n<text x=\"890\" y=\"1244\" class=\"mid\" style=\"font-size:26px\">4 - 3</text>\n</g>\n" );
    screen( 1190, 1206, "scherm-samen", "Tegen elkaar: stuur je code, plak die van de ander" );
    box( 1250, 1236, 440, 256, 16, "#3d2136" );
    svg( "<text x=\"1470\" y=\"1280\" class=\"mid\" style=\"font-size:24px\">Nodig iemand uit</text>\n" );
    box( 1274, 1298, 392, 36, 8, "#1a0e18" );
    words( 1290, 1322, "small", "jouw code: BD1-7f3k..." );
    button( 1274, 1346, 392, "Kopieer en stuur via WhatsApp", true );
    box( 1274, 1402, 392, 36, 8, "#1a0e18" );
    words( 1290, 1426, "small", "plak hier de code van de ander" );
    svg( "<text x=\"1470\" y=\"1470\" class=\"mid\">verbinden, en dan vechten</text>\n</g>\n" );

    words( 30, 1586, "head", "De arena: een oude raffinaderij" );
    words( 30, 1614, "small", "De echte kaart, van boven. Een halve slag gedraaid is hij hetzelfde, dus niemand heeft de betere kant (A1)." );
    map( 30, 1636, 720 );
    box( 780, 1636, 970, 340, 14, "#3d2136" );
    words( 804, 1678, "name", "Op de kaart" );
    struct Sign { const char *colour, *text; };
    static constexpr Sign SIGNS[6]{ { "#2a8fe4", "Hier begint Kadushi. Oranje is Dijk. Je ziet elkaar nooit meteen (A3)." }, { "#ff5a2e", "Olievat: ontploft, en steekt de vaten ernaast aan (W7)." }, { "#5fe8ff", "Luchtstoot: gooit je omhoog, naar het dek of de hoge containers." },
        { "#fff3e2", "Voorraad: + pleister, H harnas, K kogels, R raketten, B bliksem, D dynamiet." }, { "#8d8794", "Het dek, 3 meter hoog, met twee trappen en twee bruggen." }, { "#ffcf4a", "Reling: half zo hoog als jij, dus je schiet eroverheen." } };
    for ( int i = 0; i < 6; ++i ) {
        svg( "<circle cx=\"818\" cy=\"%d\" r=\"10\" fill=\"%s\"/>\n", 1712 + i * 42, SIGNS[i].colour );
        words( 844, 1718 + i * 42, "small", SIGNS[i].text );
    }
    box( 780, 1996, 970, 360, 14, "#3d2136" );
    words( 804, 2038, "name", "Bediening" );
    words( 984, 2038, "small", "toetsen en muis" );
    words( 1264, 2038, "small", "vingers" );
    words( 1524, 2038, "small", "controller" );
    static constexpr const char* HANDS[7][4]{ { "Lopen", "W A S D of pijltjes", "linkerduim", "linkerstick" }, { "Kijken en richten", "muis", "vegen rechts", "rechterstick" }, { "Schieten", "linkermuisknop", "rode knop, vegen mag", "rechterschouder" },
        { "Springen", "spatie", "knop met pijl", "A" }, { "Dynamiet", "rechtermuisknop of G", "knop met lont", "linkerschouder" }, { "Ander wapen", "1 2 3 4 of het wiel", "tik op het wapen", "X en Y" }, { "Pauze of menu", "Escape of P", "knop rechtsboven", "Start" } };
    for ( int i = 0; i < 7; ++i ) {
        const int y = 2080 + i * 40;
        words( 804, y, "small", HANDS[i][0] );
        words( 984, y, "small", HANDS[i][1] );
        words( 1264, y, "small", HANDS[i][2] );
        words( 1524, y, "small", HANDS[i][3] );
        if ( i < 6 ) box( 804, y + 13, 922, 1, 0, "#5c3450" );
    }

    words( 30, 2420, "head", "De beloften: voor en na" );
    words( 30, 2448, "small", "Van opzij gezien. Onder elk plaatje staat hoe gezond ze zijn: blauw is Kadushi, oranje is Dijk." );
    cards( 30, 2470 );
    svg( "</svg>\n" );
    std::fclose( out );
    return 0;
}
