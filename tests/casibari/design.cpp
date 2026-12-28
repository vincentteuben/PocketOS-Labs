//
//  PocketOS Labs - draws the graphic contract, src/apps/casibari/design.svg
//  Screens, promises before and after, and a proven walk. Vectors only.
//

// Includes
#include "../../src/apps/casibari/levels.h"
#include "../../src/apps/casibari/rules.h"
#include "cards.h"
#include "solutions.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace casibari;

namespace {

std::FILE* out = nullptr;

__attribute__( ( format( printf, 1, 2 ) ) ) void svg( const char* format, ... ) {
    va_list args;
    va_start( args, format );
    std::vfprintf( out, format, args );
    va_end( args );
}

void words( int x, int y, const char* style, const char* text ) {
    svg( "<text x=\"%d\" y=\"%d\" class=\"%s\">%s</text>\n", x, y, style, text );
}

const char* name_of( char letter ) {
    switch ( letter ) {
    case '.': return "bush";
    case 'O': return "rock";
    case '*': return "gold";
    case '#': return "brick";
    case '%': return "steel";
    case 'X': return "exit";
    case 'E': return "exit-open";
    case '@': return "hero";
    case 'c': return "crab";
    case 'w': return "glow";
    case 'b': return "barrel";
    case 'd': return "dynamite";
    case 'B': return "bomb";
    case '!': return "fire";
    case '8': case '6': case '2': case '4': return "compass";
    case 'g': return "boots";
    case 'k': return "key";
    case 'D': return "door";
    case '<': case '>': case '^': case 'v': return "gate";
    default: return nullptr;
    }
}

void tile( char letter, int x, int y, int size ) {
    const char* name = name_of( letter );
    if ( !name ) return;
    const int turn = letter == '>' || letter == '6' ? 90 : letter == 'v' || letter == '2' ? 180 : letter == '<' || letter == '4' ? 270 : 0;
    svg( "<use href=\"#%s\" transform=\"translate(%d %d) scale(%.3f)", name, x, y, double( size ) / 40 );
    if ( turn ) svg( " rotate(%d 20 20)", turn );
    svg( "\"/>\n" );
}

void field( const char* const* rows, int count, int x, int y, int size ) {
    svg( "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"#271a1c\"/>\n", x, y, int( std::strlen( rows[0] ) ) * size, count * size );
    for ( int j = 0; j < count; ++j )
        for ( int i = 0; rows[j][i]; ++i ) tile( rows[j][i], x + i * size, y + j * size, size );
}

void symbols() {
    svg( "<defs>\n<style>text{font-family:PocketOS-SemiBold;font-weight:600;fill:#f6ece4}"
        ".title{font-size:44px;fill:#ff6a3a}.head{font-size:28px}.name{font-size:19px}.small{font-size:15px;fill:#c9b8b0}"
        ".mid{font-size:15px;text-anchor:middle}.big{font-size:30px;text-anchor:middle}.nr{font-size:18px;fill:#241417;text-anchor:middle}</style>\n" );
    svg( "<g id=\"bush\"><rect width=\"40\" height=\"40\" fill=\"#1f7a2e\"/><path d=\"M4 14q8-12 16 0q-8 6-16 0M20 8q9-8 16 3q-9 6-16-3M8 32q4-12 14-8q-2 11-14 8M24 30q4-12 13-7q-3 11-13 7\" fill=\"#5fc544\"/></g>\n" );
    svg( "<g id=\"rock\"><circle cx=\"20\" cy=\"20\" r=\"18\" fill=\"#978777\"/><circle cx=\"15\" cy=\"14\" r=\"9\" fill=\"#c9bba9\"/><path d=\"M6 25q9-8 15-2t14-4\" fill=\"none\" stroke=\"#54483f\" stroke-width=\"2\"/></g>\n" );
    svg( "<g id=\"gold\"><path d=\"M9 13L20 6L32 12L34 25L23 34L9 29Z\" fill=\"#c97a12\"/><path d=\"M9 13L20 6L32 12L21 19Z\" fill=\"#ffd84f\"/><path d=\"M9 13L21 19L23 34L9 29Z\" fill=\"#f0ac26\"/></g>\n" );
    svg( "<g id=\"brick\"><rect width=\"40\" height=\"40\" fill=\"#3d2b28\"/><path d=\"M1 1h24v18H1zM27 1h12v18H27zM1 21h10v18H1zM13 21h26v18H13z\" fill=\"#cf8a5a\"/></g>\n" );
    svg( "<g id=\"steel\"><rect width=\"40\" height=\"40\" fill=\"#262838\"/><rect x=\"2\" y=\"2\" width=\"36\" height=\"36\" fill=\"#5a5d78\"/><rect x=\"6\" y=\"6\" width=\"32\" height=\"32\" fill=\"#434660\"/></g>\n" );
    svg( "<g id=\"exit\"><rect width=\"40\" height=\"40\" fill=\"#9b7f83\"/><path d=\"M7 40V18a13 13 0 0 1 26 0V40z\" fill=\"#6d4224\"/><path d=\"M7 20h26v3H7zM7 32h26v3H7z\" fill=\"#8a8da0\"/><circle cx=\"28\" cy=\"28\" r=\"2.5\" fill=\"#ffd84f\"/></g>\n" );
    svg( "<g id=\"exit-open\"><rect width=\"40\" height=\"40\" fill=\"#9b7f83\"/><path d=\"M7 40V18a13 13 0 0 1 26 0V40z\" fill=\"#ffc43a\"/><path d=\"M13 40V20a7 7 0 0 1 14 0V40z\" fill=\"#fff3b0\"/></g>\n" );
    svg( "<g id=\"hero\"><path d=\"M10 7L6 13L12 14zM4 15L2 23L9 20zM17 2L16 9L22 8zM4 28L6 35L11 29z\" fill=\"#ffb23a\"/><circle cx=\"21\" cy=\"21\" r=\"15\" fill=\"#e8361f\"/><path d=\"M20 23L35 17a15 15 0 0 1-3 14z\" fill=\"#45070f\"/><circle cx=\"23\" cy=\"13\" r=\"5\" fill=\"#fff\"/><circle cx=\"25\" cy=\"13\" r=\"2.5\" fill=\"#111\"/><path d=\"M11 36h8v3h-8zM23 36h8v3h-8z\" fill=\"#b8541a\"/></g>\n" );
    svg( "<g id=\"crab\"><path d=\"M4 26L10 24M4 33L11 29M36 26L30 24M36 33L29 29M9 20L6 12M31 20L34 12\" stroke=\"#1c4c9c\" stroke-width=\"3\" fill=\"none\"/><ellipse cx=\"20\" cy=\"25\" rx=\"13\" ry=\"9\" fill=\"#3f8cf0\"/><circle cx=\"6\" cy=\"10\" r=\"5\" fill=\"#7db4ff\"/><circle cx=\"34\" cy=\"10\" r=\"5\" fill=\"#7db4ff\"/><circle cx=\"16\" cy=\"13\" r=\"3.5\" fill=\"#fff\"/><circle cx=\"24\" cy=\"13\" r=\"3.5\" fill=\"#fff\"/><circle cx=\"16\" cy=\"13\" r=\"1.6\" fill=\"#111\"/><circle cx=\"24\" cy=\"13\" r=\"1.6\" fill=\"#111\"/></g>\n" );
    svg( "<g id=\"glow\"><circle cx=\"20\" cy=\"20\" r=\"17\" fill=\"#59d9ff\" opacity=\".25\"/><path d=\"M20 3L23 17L37 20L23 23L20 37L17 23L3 20L17 17Z\" fill=\"#d9fbff\"/></g>\n" );
    svg( "<g id=\"barrel\"><path d=\"M8 4h24q5 16 0 32H8Q3 20 8 4z\" fill=\"#a5622d\"/><path d=\"M6 8h28v4H6zM6 28h28v4H6z\" fill=\"#8d92a3\"/><rect x=\"5\" y=\"14\" width=\"30\" height=\"12\" fill=\"#d62e1c\"/><path d=\"M20 14q7 7 0 12q-7-5 0-12\" fill=\"#ffd84f\"/></g>\n" );
    svg( "<g id=\"dynamite\"><path d=\"M20 12Q22 4 30 5\" stroke=\"#ddd0b8\" stroke-width=\"2\" fill=\"none\"/><path d=\"M7 12h8v24H7zM16 12h8v24h-8zM25 12h8v24h-8z\" fill=\"#df2b20\"/><rect x=\"6\" y=\"20\" width=\"28\" height=\"6\" fill=\"#241f2c\"/></g>\n" );
    svg( "<g id=\"bomb\"><use href=\"#dynamite\"/><path d=\"M30 0L32 4L37 5L32 7L30 11L28 7L24 5L28 4Z\" fill=\"#ffe066\"/></g>\n" );
    svg( "<g id=\"gate\"><rect width=\"40\" height=\"40\" fill=\"#5a5d78\"/><rect x=\"6\" width=\"28\" height=\"40\" fill=\"#13212c\"/><path d=\"M10 16L20 8L30 16M10 27L20 19L30 27M10 38L20 30L30 38\" stroke=\"#5dffdc\" stroke-width=\"4\" fill=\"none\"/></g>\n" );
    svg( "<g id=\"compass\"><circle cx=\"20\" cy=\"20\" r=\"18\" fill=\"#e0a93a\"/><circle cx=\"20\" cy=\"20\" r=\"14.5\" fill=\"#7a45c8\"/><path d=\"M20 9L30 20H23V30H17V20H10Z\" fill=\"#fffad2\"/></g>\n" );
    svg( "<g id=\"boots\"><path d=\"M5 6h9v15l6 3v6H5zM23 6h9v15l6 3v6H23z\" fill=\"#a84d24\"/><path d=\"M5 6h9v4H5zM23 6h9v4h-9z\" fill=\"#edb85c\"/><path d=\"M4 30h17v5H4zM22 30h17v5H22z\" fill=\"#98a0b8\"/></g>\n" );
    svg( "<g id=\"key\"><circle cx=\"13\" cy=\"13\" r=\"6.5\" fill=\"none\" stroke=\"#7ff0e2\" stroke-width=\"4\"/><path d=\"M18 18L34 34M28 28L23 33M33 33L28 38\" stroke=\"#7ff0e2\" stroke-width=\"4\"/></g>\n" );
    svg( "<g id=\"door\"><rect width=\"40\" height=\"40\" fill=\"#4a4d66\"/><rect x=\"5\" y=\"5\" width=\"30\" height=\"30\" fill=\"#1f8a94\"/><circle cx=\"20\" cy=\"20\" r=\"8\" fill=\"#dcf2f2\"/><path d=\"M20 14a3 3 0 0 1 1.500 5.500L23 26H17l1.500-6.500A3 3 0 0 1 20 14\" fill=\"#0c161a\"/></g>\n" );
    svg( "<g id=\"fire\"><path d=\"M20 1L25 10L36 6L33 17L40 23L30 27L31 38L20 32L9 38L10 27L0 23L7 17L4 6L15 10Z\" fill=\"#ff8a1f\"/><circle cx=\"20\" cy=\"21\" r=\"9\" fill=\"#fff3b0\"/></g>\n</defs>\n" );
}

void cards( int left, int top ) {
    constexpr int WIDE = 560, HIGH = 200;

    for ( int n = 0; n < casibari_cards::CARD_COUNT; ++n ) {
        const auto& card = casibari_cards::CARDS[n];
        const int x = left + n % 3 * ( WIDE + 20 ), y = top + n / 3 * ( HIGH + 20 );
        svg( "<g id=\"belofte-%s-%d\">\n<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"14\" fill=\"#33232a\"/>\n", card.promise, n + 1, x, y, WIDE, HIGH );
        svg( "<circle cx=\"%d\" cy=\"%d\" r=\"15\" fill=\"#ffd84f\"/>\n<text x=\"%d\" y=\"%d\" class=\"nr\">%s</text>\n", x + 28, y + 27, x + 28, y + 33, card.promise );
        words( x + 54, y + 34, "name", card.title );

        for ( int f = 0; f < 3 && card.frames[f].walk; ++f ) {
            const auto& frame = card.frames[f];
            int rows = 0;
            while ( rows < 5 && frame.rows[rows] ) ++rows;
            const int cols = int( std::strlen( frame.rows[0] ) ), size = cols > 5 ? 21 : 26;
            const int fx = x + 16 + f * 180, fy = y + 54;
            field( frame.rows, rows, fx, fy, size );
            words( fx, y + HIGH - 14, "small", frame.caption );
            if ( f ) svg( "<path d=\"M%d %dl8 7l-8 7z\" fill=\"#ffd84f\"/>\n", fx - 15, fy + rows * size / 2 - 7 );
        }

        svg( "</g>\n" );
    }
}

void screen( int x, int y, const char* id, const char* title ) {
    svg( "<g id=\"%s\">\n", id );
    words( x, y - 12, "name", title );
    svg( "<rect x=\"%d\" y=\"%d\" width=\"560\" height=\"315\" rx=\"4\" fill=\"#271a1c\"/>\n", x, y );
}

// The first field behind the bar and the panels; a panel dims it.
void scene( int x, int y, double light ) {
    svg( "<g opacity=\"%.2f\">\n", light );
    field( LEVELS[0].field, LEVELS[0].rows, x + 16, y + 22, 22 );
    svg( "</g>\n" );
}

void bar( int x, int y ) {
    svg( "<rect x=\"%d\" y=\"%d\" width=\"560\" height=\"20\" fill=\"#1b1a2c\"/>\n", x, y );
    words( x + 8, y + 15, "small", "veld" );
    tile( '*', x + 176, y - 1, 21 );
    words( x + 200, y + 15, "small", "goud / nodig" );
    words( x + 334, y + 15, "small", "tijd" );
    svg( "<rect x=\"%d\" y=\"%d\" width=\"74\" height=\"17\" rx=\"4\" fill=\"#38415c\"/><rect x=\"%d\" y=\"%d\" width=\"60\" height=\"17\" rx=\"4\" fill=\"#38415c\"/>\n", x + 418, y + 1, x + 496, y + 1 );
    svg( "<text x=\"%d\" y=\"%d\" class=\"mid\">Opnieuw</text><text x=\"%d\" y=\"%d\" class=\"mid\">Velden</text>\n", x + 455, y + 15, x + 526, y + 15 );
}

void panel( int x, int y, const char* head, const char* color, const char* line, const char* next ) {
    svg( "<rect x=\"%d\" y=\"%d\" width=\"300\" height=\"120\" rx=\"12\" fill=\"#1b1a2c\"/>\n", x + 130, y + 100 );
    svg( "<text x=\"%d\" y=\"%d\" class=\"big\" style=\"fill:%s\">%s</text>\n", x + 280, y + 138, color, head );
    svg( "<text x=\"%d\" y=\"%d\" class=\"mid\">%s</text><text x=\"%d\" y=\"%d\" class=\"mid\">%s</text>\n", x + 280, y + 168, line, x + 280, y + 200, next );
}

} // namespace

int main( int argc, char** argv ) {
    if ( argc < 2 || !( out = std::fopen( argv[1], "w" ) ) ) return 1;

    svg( "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1780\" height=\"2720\" viewBox=\"0 0 1780 2720\">\n" );
    svg( "<title>CASIBARI, het grafische contract</title>\n<desc>Gemaakt door tests/casibari/design.cpp. Elke tekening bij een belofte wordt door tests/casibari_test.cpp met de echte spelregels nagespeeld.</desc>\n" );
    symbols();
    svg( "<rect width=\"1780\" height=\"2720\" fill=\"#1b1116\"/>\n" );
    tile( '@', 30, 22, 70 );
    words( 112, 62, "title", "CASIBARI" );
    words( 112, 90, "small", "Het grafische contract. Eet het groen, pak het goud, pas op voor de keien. PocketOS Labs, spelletje, 1280 bij 720." );

    words( 30, 146, "head", "De schermen" );
    const auto& first = LEVELS[0];

    screen( 30, 192, "scherm-menu", "Velden kiezen: pijltjes en Enter, of tikken" );
    svg( "<text x=\"56\" y=\"244\" class=\"title\" style=\"font-size:32px\">CASIBARI</text>\n" );
    tile( '@', 54, 286, 100 ); tile( 'O', 158, 292, 72 ); tile( '*', 172, 366, 46 );
    static constexpr const char* PAGES[5] = { "Casibari", "Kompas", "Laarzen", "Sleutels", "Alles" };
    for ( int n = 0; n < 5; ++n )
        svg( "<rect x=\"%d\" y=\"234\" width=\"62\" height=\"21\" rx=\"5\" fill=\"%s\"/><text x=\"%d\" y=\"249\" class=\"mid\" style=\"font-size:12px;fill:%s\">%s</text>\n",
            250 + n * 66, n ? "#38415c" : "#ffd84f", 281 + n * 66, n ? "#f6ece4" : "#241417", PAGES[n] );
    for ( int n = 0; n < 12; ++n ) {
        const int x = 250 + n % 3 * 110, y = 262 + n / 3 * 52;
        svg( "<rect x=\"%d\" y=\"%d\" width=\"102\" height=\"45\" rx=\"7\" fill=\"%s\"/><text x=\"%d\" y=\"%d\" class=\"name\">%d</text>\n", x, y, n ? "#1b1a2c" : "#4d466b", x + 10, y + 28, n + 1 );
    }
    svg( "</g>\n" );

    screen( 610, 192, "scherm-spel", "Spelen: pijltjes of slepen, R opnieuw. Bom alleen met dynamiet" );
    scene( 610, 192, 1 );
    bar( 610, 192 );
    svg( "<circle cx=\"1138\" cy=\"458\" r=\"26\" fill=\"#38415c\"/><text x=\"1138\" y=\"474\" class=\"mid\">Bom</text>\n" );
    tile( 'd', 1126, 434, 24 );
    svg( "<g id=\"belofte-20\"><circle cx=\"650\" cy=\"458\" r=\"26\" fill=\"#c67600\"/><text x=\"650\" y=\"474\" class=\"mid\">Hap</text>\n" );
    tile( '@', 638, 434, 24 );
    svg( "</g>\n" );
    svg( "</g>\n" );

    screen( 1190, 192, "scherm-gehaald", "Gehaald: Enter of tikken gaat verder" );
    scene( 1190, 192, .35 );
    bar( 1190, 192 );
    panel( 1190, 192, "Gelukt!", "#9bffa0", "tijd, en of het je beste is", "naar het volgende veld" );
    svg( "</g>\n" );

    screen( 30, 566, "scherm-af", "Af: Enter of tikken begint opnieuw" );
    scene( 30, 566, .35 );
    bar( 30, 566 );
    panel( 30, 566, "Au!", "#ff5a4a", "hoeveel goud je had", "nog een keer" );
    svg( "</g>\n" );

    screen( 610, 566, "scherm-melding", "Belofte 13: het spel zegt het als je niet meer kunt winnen" );
    scene( 610, 566, 1 );
    bar( 610, 566 );
    svg( "<rect x=\"690\" y=\"830\" width=\"400\" height=\"34\" rx=\"9\" fill=\"#1b1a2c\"/><text x=\"890\" y=\"852\" class=\"mid\" style=\"fill:#ffd84f\">Er is te weinig goud over. Tik op Opnieuw of druk op R.</text>\n</g>\n" );

    svg( "<g id=\"belofte-14\">\n" );
    words( 1190, 554, "name", "Belofte 14: elk veld kan. De route door veld 1" );
    field( first.field, first.rows, 1190, 566, 23 );
    Game game;
    game.load( first.field, first.rows, first.needed );
    svg( "<polyline fill=\"none\" stroke=\"#fff\" stroke-width=\"4\" stroke-linejoin=\"round\" points=\"" );
    for ( const char* p = CASIBARI_WALKS[0]; ; ++p ) {
        svg( "%d,%d ", 1190 + game.player_x() * 23 + 11, 566 + game.player_y() * 23 + 11 );
        if ( !*p ) break;
        const char* found = std::strchr( "-URDL", *p );
        Input in;
        if ( found ) in.dir = Dir( found - "-URDL" );
        game.tick( in );
    }
    svg( "\"/>\n</g>\n" );

    words( 30, 946, "head", "De beloften: voor en na" );
    words( 30, 972, "small", "Elke tekening is door de computer nagespeeld. Klopt het spel niet met de tekening, dan wordt de test rood." );
    cards( 30, 996 );

    words( 30, 2546, "head", "Verder" );
    words( 30, 2578, "small", "Zonder geluid of opslag speelt het spel gewoon door; dan worden alleen je beste tijden niet bewaard." );
    words( 30, 2602, "small", "Op een smal scherm staat: draai je telefoon. HOME en PULSE werken zoals overal in PocketOS." );
    words( 30, 2650, "small", "Belofte 20: houd Hap vast en veeg met je andere duim, dan eet je zonder te lopen. Een korte tik zet Hap vast." );
    words( 30, 2626, "small", "Licht en donker thema: het veld houdt zijn eigen kleuren, want gras en goud horen bij het spel." );
    svg( "</svg>\n" );
    std::fclose( out );
    return 0;
}
