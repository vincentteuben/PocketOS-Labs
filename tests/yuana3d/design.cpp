//
//  PocketOS Labs - draws the graphic contract, src/apps/yuana3d/design.svg
//  Screens, a real start of a run, and the promises before and after. Vectors only.
//

// Includes
#include "../../src/apps/yuana3d/game.h"
#include "../../src/apps/yuana3d/levels.h"
#include "cards.h"
#include "runner.h"
#include "walk_cards.h"
#include "view_cards.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

using namespace yuana3d;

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

void box( int x, int y, int w, int h, int round, const char* colour ) {
    svg( "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"%d\" fill=\"%s\"/>\n", x, y, w, h, round, colour );
}

// A drawing of 40 by 40, at any size.
void use( const char* name, int x, int y, int size ) {
    svg( "<use href=\"#%s\" transform=\"translate(%d %d) scale(%d.%03d)\"/>\n", name, x, y, size / 40, size % 40 * 25 );
}

const char* name_of( char letter ) {
    switch ( letter ) {
    case '@': return "run";
    case 'j': return "jump";
    case 'd': return "duck";
    case 'x': return "hurt";
    case 'o': return "over";
    case 'k': return "crab";
    case 'r': return "rock";
    case 'l': return "log";
    case 'n': return "net";
    case 'm': return "mango";
    default: return nullptr;
    }
}

void symbols() {
    svg( "<defs>\n<style>text{font-family:PocketOS-SemiBold,Helvetica,Arial,sans-serif;font-weight:600;fill:#f3f8f4}"
        ".title{font-size:44px;fill:#ffcf4a}.head{font-size:28px}.name{font-size:19px}.small{font-size:15px;fill:#b5cdd0}"
        ".mid{font-size:15px;text-anchor:middle}.big{font-size:30px;text-anchor:middle}.nr{font-size:15px;fill:#12303a;text-anchor:middle}</style>\n" );
    // Yuana from the side, running to the right.
    svg( "<g id=\"body\"><path d=\"M13 26Q3 27 1 18Q7 23 14 20z\" fill=\"#2f8f3c\"/><path d=\"M12 17l-5-2l5-3l-3-4l6 1l0-6l5 5z\" fill=\"#ff7a2e\"/>"
        "<ellipse cx=\"17\" cy=\"23\" rx=\"7\" ry=\"8\" fill=\"#3fae4d\"/><ellipse cx=\"20\" cy=\"24\" rx=\"4\" ry=\"6\" fill=\"#d9d29a\"/>"
        "<ellipse cx=\"24\" cy=\"12\" rx=\"10\" ry=\"8\" fill=\"#3fae4d\"/><ellipse cx=\"32\" cy=\"14\" rx=\"5\" ry=\"4\" fill=\"#7fd05a\"/>"
        "<circle cx=\"25\" cy=\"8\" r=\"4.5\" fill=\"#fff\"/><circle cx=\"26.500\" cy=\"8\" r=\"2.200\" fill=\"#111\"/><circle cx=\"16\" cy=\"7\" r=\"3.500\" fill=\"#ec3f7a\"/></g>\n" );
    svg( "<g id=\"run\"><path d=\"M14 29L9 37h5l5-7zM19 29l5 8h6v-3h-4l-3-6z\" fill=\"#2f8f3c\"/><use href=\"#body\"/></g>\n" );
    svg( "<g id=\"jump\"><path d=\"M13 28l-7 4l2 3l9-4zM20 28l8 2l0 4l-9-2z\" fill=\"#2f8f3c\"/><use href=\"#body\" transform=\"rotate(-10 20 20)\"/></g>\n" );
    svg( "<g id=\"duck\"><use href=\"#body\" transform=\"translate(0 21) scale(1 .5)\"/><path d=\"M8 35h24v3H8z\" fill=\"#2f8f3c\"/></g>\n" );
    svg( "<g id=\"hurt\"><path d=\"M20 0l4 8l9-4l-3 9l10 4l-9 5l5 9l-10-2l-3 11l-6-9l-9 6l1-10l-9-2l7-7l-6-8l10 1z\" fill=\"#ff5a4a\"/><use href=\"#run\" transform=\"translate(4 4) scale(.8)\"/></g>\n" );
    svg( "<g id=\"over\"><use href=\"#body\" transform=\"translate(0 38) rotate(-90) scale(.9)\" opacity=\".9\"/><path d=\"M30 6l2 4l4 1l-3 3l1 4l-4-2l-4 2l1-4l-3-3l4-1z\" fill=\"#ffcf4a\"/></g>\n" );
    svg( "<g id=\"crab\"><path d=\"M7 30l-4 7M13 32l-3 6M33 30l4 7M27 32l3 6M9 24L5 17M31 24l4-7\" stroke=\"#a8240f\" stroke-width=\"3\" fill=\"none\"/><ellipse cx=\"20\" cy=\"27\" rx=\"13\" ry=\"8\" fill=\"#e2401c\"/>"
        "<circle cx=\"5\" cy=\"14\" r=\"4.500\" fill=\"#ff6a3a\"/><circle cx=\"35\" cy=\"14\" r=\"4.500\" fill=\"#ff6a3a\"/><circle cx=\"15\" cy=\"17\" r=\"3.500\" fill=\"#fff\"/><circle cx=\"25\" cy=\"17\" r=\"3.500\" fill=\"#fff\"/><circle cx=\"15\" cy=\"17\" r=\"1.600\" fill=\"#111\"/><circle cx=\"25\" cy=\"17\" r=\"1.600\" fill=\"#111\"/></g>\n" );
    svg( "<g id=\"rock\"><path d=\"M5 40L2 20L9 3L27 0L37 12L38 40z\" fill=\"#7d7988\"/><path d=\"M9 3L27 0L24 14L12 17z\" fill=\"#a5a1b0\"/><path d=\"M24 14L37 12L38 40H26z\" fill=\"#5c5868\"/></g>\n" );
    svg( "<g id=\"log\"><circle cx=\"20\" cy=\"26\" r=\"13\" fill=\"#8a5a2e\"/><circle cx=\"20\" cy=\"26\" r=\"9.500\" fill=\"#d9a866\"/><circle cx=\"20\" cy=\"26\" r=\"5\" fill=\"none\" stroke=\"#a8743a\" stroke-width=\"2\"/></g>\n" );
    svg( "<g id=\"net\"><path d=\"M8 0h24v38H8z\" fill=\"#ffffff\" opacity=\".18\"/><path d=\"M8 38L32 14M8 24L32 0M8 14L22 0M18 38L32 26M8 0L32 24M8 14L32 38M8 28L18 38M20 0L32 12\" stroke=\"#fff\" stroke-width=\"2\" fill=\"none\"/><path d=\"M6 0h28v4H6z\" fill=\"#ff5a4a\"/></g>\n" );
    svg( "<g id=\"mango\"><path d=\"M20 8Q34 10 32 24Q28 36 17 33Q6 28 10 17Q14 9 20 8z\" fill=\"#ffb52e\"/><path d=\"M20 8Q34 10 32 24Q28 12 20 8z\" fill=\"#ff7a2e\"/><path d=\"M20 9Q22 1 31 3Q28 10 20 9z\" fill=\"#4fb04a\"/></g>\n" );
    svg( "<g id=\"heart\"><path d=\"M20 36L5 20Q1 8 11 6Q17 6 20 12Q23 6 29 6Q39 8 35 20z\" fill=\"#ff4f6d\"/></g>\n" );
    svg( "<g id=\"lost\"><path d=\"M20 36L5 20Q1 8 11 6Q17 6 20 12Q23 6 29 6Q39 8 35 20z\" fill=\"#3d5a64\"/></g>\n" );
    // What stands in the levels.
    svg( "<g id=\"palm\"><path d=\"M18 40q4-14 1-24h4q3 12 0 24z\" fill=\"#8a5a2e\"/><path d=\"M21 15Q10 6 2 14Q12 11 21 17Q8 16 6 26Q14 18 21 17Q34 16 36 26Q32 12 21 15Q32 6 39 13Q30 3 21 14Q20 4 11 3Q18 7 21 15z\" fill=\"#2f8f3c\"/></g>\n" );
    svg( "<g id=\"cactus\"><path d=\"M16 40V6q4-6 8 0V40zM6 14h4v9h7v5H6zM34 11h-4v12h-7v5h11z\" fill=\"#3f9a58\"/><circle cx=\"20\" cy=\"3\" r=\"3\" fill=\"#ec3f7a\"/></g>\n" );
    svg( "<g id=\"divi\"><path d=\"M22 40l2-14l-9-9l3-2l11 10l-2 15z\" fill=\"#8a5a2e\"/><ellipse cx=\"14\" cy=\"14\" rx=\"13\" ry=\"6\" fill=\"#3f9a48\"/></g>\n" );
    svg( "<g id=\"bush\"><circle cx=\"14\" cy=\"28\" r=\"10\" fill=\"#2f8f3c\"/><circle cx=\"27\" cy=\"29\" r=\"9\" fill=\"#4fae4f\"/></g>\n" );
    svg( "<g id=\"parasol\"><path d=\"M19 14h2v26h-2z\" fill=\"#a87b4f\"/><path d=\"M2 18Q20-6 38 18z\" fill=\"#ef4b4b\"/><path d=\"M13 18Q20-10 27 18z\" fill=\"#fff\"/></g>\n" );
    svg( "<g id=\"tower\"><path d=\"M12 40L15 12h10l3 28z\" fill=\"#faf6ea\"/><path d=\"M13.500 26h13l.8 7H12.700zM14.700 15h10.600l.5 5H14.200z\" fill=\"#e2574b\"/><path d=\"M15 5h10v7H15z\" fill=\"#fff6a0\"/><path d=\"M13 5L20 0L27 5z\" fill=\"#e2574b\"/><path d=\"M17 33h6v7h-6z\" fill=\"#3f7f92\"/></g>\n" );
    svg( "<g id=\"liana\"><circle cx=\"20\" cy=\"20\" r=\"17\" fill=\"none\" stroke=\"#fff\" stroke-width=\"3\" stroke-dasharray=\"6 5\"/><path d=\"M20 4q-7 8 0 16t0 16\" stroke=\"#4fae4f\" stroke-width=\"5\" fill=\"none\"/></g>\n" );
    svg( "<g id=\"hang\"><path d=\"M22 12L20-6h4l2 18z\" fill=\"#2f8f3c\"/><use href=\"#jump\"/></g>\n" );
    // Yuana as the camera sees her.
    svg( "<g id=\"back\"><path d=\"M13 28v10h5v-8zM27 28v10h-5v-8zM11 20l-4 8l3 1l4-6zM29 20l4 8l-3 1l-4-6z\" fill=\"#2f8f3c\"/><ellipse cx=\"20\" cy=\"24\" rx=\"8\" ry=\"8\" fill=\"#3fae4d\"/><ellipse cx=\"20\" cy=\"11\" rx=\"10\" ry=\"8\" fill=\"#3fae4d\"/>"
        "<circle cx=\"10\" cy=\"8\" r=\"3.500\" fill=\"#fff\"/><circle cx=\"30\" cy=\"7\" r=\"3.500\" fill=\"#ec3f7a\"/><path d=\"M20 0l3 7h-6zM20 7l3 7h-6zM20 14l3 7h-6zM20 21l2 6h-4z\" fill=\"#ff7a2e\"/></g>\n" );
    // The beach behind every screen, 560 by 315.
    svg( "<g id=\"beach\"><rect width=\"560\" height=\"130\" fill=\"#58b7f2\"/><circle cx=\"446\" cy=\"34\" r=\"20\" fill=\"#fff0a8\"/><path d=\"M0 130h560v185H0z\" fill=\"#f3d793\"/><path d=\"M0 130h250L0 260z\" fill=\"#35c9cf\"/><path d=\"M250 130h8L0 272v-12z\" fill=\"#fff\"/><path d=\"M400 130h160v90z\" fill=\"#7fb54a\"/><path d=\"M262 130h36l150 185H112z\" fill=\"#dcbd80\"/>"
        "<path d=\"M424 150l6 0l8-60l-6-1z\" fill=\"#8a5a2e\"/><path d=\"M436 90q-26-14-36 6q18-8 36-4q-8-22-26-22q18 4 26 20q8-20 28-18q-20 4-26 20q22-4 34 12q-6-22-36-16z\" fill=\"#2f8f3c\"/></g>\n</defs>\n" );
}

void hearts_of( int x, int y, int size, int count ) {
    for ( int i = 0; i < MAX_HEARTS; ++i ) use( i < count ? "heart" : "lost", x + i * ( size + 2 ), y, size );
}

void cards( int left, int top ) {
    constexpr int WIDE = 560, HIGH = 206, CELL = 26;

    for ( int n = 0; n < yuana3d_cards::CARD_COUNT; ++n ) {
        const auto& card = yuana3d_cards::CARDS[n];
        const int x = left + n % 3 * ( WIDE + 20 ), y = top + n / 3 * ( HIGH + 20 );
        svg( "<g id=\"belofte-%s-%d\">\n", card.promise, n + 1 );
        box( x, y, WIDE, HIGH, 14, "#1d4552" );
        svg( "<circle cx=\"%d\" cy=\"%d\" r=\"16\" fill=\"#ffcf4a\"/>\n", x + 28, y + 27 );
        words( x + 28, y + 32, "nr", card.promise );
        words( x + 54, y + 34, "name", card.title );
        const bool above = card.frames[0].rows[2];
        svg( "<text x=\"%d\" y=\"%d\" class=\"small\" text-anchor=\"end\">%s</text>\n", x + WIDE - 16, y + 33, above ? "van boven" : "van opzij" );

        for ( int f = 0; f < 3 && card.frames[f].moves; ++f ) {
            const auto& frame = card.frames[f];
            const int columns = int( std::strlen( frame.rows[0] ) ), rows = above ? 3 : 2;
            const int fx = x + 16 + f * 180, fy = y + 54;
            if ( above ) {
                box( fx, fy, columns * CELL, rows * CELL, 3, "#e6c98c" );
                for ( int i = 1; i < 3; ++i ) box( fx, fy + i * CELL - 1, columns * CELL, 2, 0, "#c9a767" );
            } else {
                box( fx, fy, columns * CELL, rows * CELL + 12, 3, "#58b7f2" );
                box( fx, fy + rows * CELL - 1, columns * CELL, 13, 3, "#f3d793" );
            }
            // First the track, then her, so that she is never behind it.
            for ( const bool her : { false, true } )
                for ( int row = 0; row < rows; ++row )
                    for ( int column = 0; column < columns; ++column ) {
                        const char letter = frame.rows[row][column];
                        if ( const char* name = name_of( letter ) )
                            if ( ( std::strchr( "@jdxo", letter ) != nullptr ) == her ) use( name, fx + column * CELL, fy + row * CELL, CELL );
                    }
            hearts_of( fx, fy + 88, 16, frame.hearts );
            use( "mango", fx + 62, fy + 87, 18 );
            svg( "<text x=\"%d\" y=\"%d\" class=\"small\">%d</text>\n", fx + 84, fy + 101, frame.mangoes );
            words( fx, y + HIGH - 14, "small", frame.caption );
            if ( f ) svg( "<path d=\"M%d %dl8 7l-8 7z\" fill=\"#ffcf4a\"/>\n", fx - 15, fy + rows * CELL / 2 - 7 );
        }
        svg( "</g>\n" );
    }
}

// The start of a run with every mango, played by the test player.
void start_of_run( int x, int y ) {
    constexpr int SEED = 4, FROM = 28000, TO = 106000, WIDE = 1720, ROW = 40;
    const auto place = [&]( int32_t at ) { return x + int( int64_t( at - FROM ) * WIDE / ( TO - FROM ) ); };
    svg( "<g id=\"belofte-T4\">\n" );
    box( x, y, WIDE, ROW * 3, 6, "#e6c98c" );
    for ( int i = 1; i < 3; ++i ) box( x, y + i * ROW - 1, WIDE, 2, 0, "#c9a767" );

    Game game;
    game.start( SEED );
    const Runner runner{ 0, true };
    for ( const Thing& t : game.things ) {
        if ( t.kind == Kind::None || t.at < FROM || t.at > TO - 1500 ) continue;
        const bool wide = t.kind == Kind::Log || t.kind == Kind::Net;
        const int size = t.kind == Kind::Mango ? 20 : 38;
        for ( int lane = wide ? -1 : t.lane; lane <= ( wide ? 1 : t.lane ); ++lane )
            use( name_of( " mkrln"[int( t.kind )] ), place( t.at ) - size / 2, y + ( lane + 1 ) * ROW + ( ROW - size ) / 2, size );
    }
    std::string line, jumps, ducks;
    while ( game.way < TO - 700 ) {
        game.step( runner.look( game ) );
        if ( game.way < FROM || game.steps % 3 ) continue;
        const std::string spot = std::to_string( place( game.way ) ) + "," + std::to_string( y + ROW * 3 / 2 + game.x * ROW / LANE ) + " ";
        line += spot;
        const std::string dot = "M" + spot + "h.1";
        if ( game.in_air() ) jumps += dot;
        else if ( game.duck ) ducks += dot;
    }
    svg( "<polyline fill=\"none\" stroke=\"#fff\" stroke-width=\"4\" stroke-linejoin=\"round\" points=\"%s\"/>\n", line.c_str() );
    svg( "<path d=\"%s\" stroke=\"#1486d8\" stroke-width=\"8\" stroke-linecap=\"round\"/>\n", jumps.c_str() );
    svg( "<path d=\"%s\" stroke=\"#8b3fc0\" stroke-width=\"8\" stroke-linecap=\"round\"/>\n", ducks.c_str() );
    svg( "</g>\n" );
}

int height_of( char letter ) { return letter == '~' ? -1 : letter >= 'a' ? letter - 'a' + 10 : letter - '0'; }

const char* stands( char letter ) {
    switch ( letter ) {
    case 'Y': return "run";
    case 'F': return "tower";
    case 'C': return "parasol";
    case 'm': return "mango";
    case 'k': return "crab";
    case 'L': return "liana";
    case 'p': return "palm";
    case 'c': return "cactus";
    case 'd': return "divi";
    case 'r': return "rock";
    case 'b': return "bush";
    default: return nullptr;
    }
}

// A level from above. Higher ground is lighter and has a dark edge towards the viewer.
void map( const Level& level, int x, int y ) {
    const int cell = 560 / level.columns;
    x += ( 560 - cell * level.columns ) / 2;
    svg( "<g id=\"level-%d\">\n", int( &level - LEVELS ) + 1 );
    box( x, y, cell * level.columns, cell * level.rows, 8, "#2fb8c4" );
    for ( int row = 0; row < level.rows; ++row )
        for ( int column = 0; column < level.columns; ++column ) {
            const int high = height_of( level.ground[row][column] );
            if ( high < 0 ) continue;
            const int below = row + 1 < level.rows ? height_of( level.ground[row + 1][column] ) : -1;
            char colour[32];
            std::snprintf( colour, sizeof( colour ), "#%02x%02x%02x", 222 + high * 2, 186 + high * 4, 120 + high * 8 );
            box( x + column * cell, y + row * cell, cell, cell, 0, colour );
            if ( below < high ) box( x + column * cell, y + ( row + 1 ) * cell - std::min( 7, 2 + ( high - below ) ), cell, std::min( 7, 2 + ( high - below ) ), 0, "#a8763a" );
        }
    if ( level.bends ) {
        std::string line;
        for ( int i = 0; i < level.bends; ++i ) line += std::to_string( x + level.slide[i].column * cell + cell / 2 ) + "," + std::to_string( y + level.slide[i].row * cell + cell / 2 ) + " ";
        svg( "<polyline fill=\"none\" stroke=\"#d93f24\" stroke-width=\"15\" stroke-linejoin=\"round\" stroke-linecap=\"round\" points=\"%s\"/>\n", line.c_str() );
        svg( "<polyline fill=\"none\" stroke=\"#ffd23f\" stroke-width=\"9\" stroke-linejoin=\"round\" stroke-linecap=\"round\" points=\"%s\"/>\n", line.c_str() );
    }
    for ( int row = 0; row < level.rows; ++row )
        for ( int column = 0; column < level.columns; ++column ) {
            const char letter = level.things[row][column];
            const char* name = stands( letter );
            if ( !name ) continue;
            const int size = letter == 'F' ? 44 : letter == 'Y' || letter == 'L' ? 32 : letter == 'm' ? 17 : 26;
            use( name, x + column * cell + ( cell - size ) / 2, y + row * cell + ( letter == 'L' || letter == 'm' ? ( cell - size ) / 2 : cell - size ), size );
        }
    svg( "</g>\n" );
}

const char* mood_of( char mood ) {
    switch ( mood ) {
    case 'j': return "jump";
    case 's': return "duck";
    case 'h': return "hang";
    case 'x': return "hurt";
    default: return "run";
    }
}

// The promises of the free levels. Two metres are `cell` pixels.
void walk_cards( int left, int top ) {
    constexpr int WIDE = 560, HIGH = 226, ROOM = 162, FLOOR = 96;
    for ( int n = 0; n < yuana3d_cards::WALK_CARD_COUNT; ++n ) {
        const auto& card = yuana3d_cards::WALK_CARDS[n];
        const int x = left + n % 3 * ( WIDE + 20 ), y = top + n / 3 * ( HIGH + 20 );
        const int columns = int( std::strlen( card.ground ) ), cell = ROOM / columns;
        svg( "<g id=\"belofte-%s-%d\">\n", card.promise, n + 1 );
        box( x, y, WIDE, HIGH, 14, "#1d4552" );
        svg( "<circle cx=\"%d\" cy=\"%d\" r=\"16\" fill=\"#ffcf4a\"/>\n", x + 28, y + 27 );
        words( x + 28, y + 32, "nr", card.promise );
        words( x + 54, y + 34, "name", card.title );
        svg( "<text x=\"%d\" y=\"%d\" class=\"small\" text-anchor=\"end\">%s</text>\n", x + WIDE - 16, y + 33, card.above ? "van boven" : "van opzij" );
        for ( int f = 0; f < 3 && card.frames[f].moves; ++f ) {
            const auto& frame = card.frames[f];
            const int fx = x + 16 + f * 180, fy = y + 50, her = columns > 8 ? 24 : 28;
            const auto across = [&]( int tenths ) { return fx + tenths * cell / 20; };
            const auto up = [&]( int tenths ) { return fy + FLOOR - 8 - tenths * cell / 20; };
            box( fx, fy, columns * cell, FLOOR + 10, 3, card.above ? "#e6c98c" : "#58b7f2" );
            for ( int i = 0; !card.above && i < columns; ++i ) {
                const int high = height_of( card.ground[i] );
                if ( high < 0 ) box( across( i * 20 ), up( -3 ), cell + 1, fy + FLOOR + 10 - up( -3 ), 0, "#1f8fb8" );
                else box( across( i * 20 ), up( high * 5 ), cell + 1, fy + FLOOR + 10 - up( high * 5 ), 0, "#f3d793" );
            }
            if ( card.slide[2] ) svg( "<path d=\"M%d %dL%d %d\" stroke=\"#d93f24\" stroke-width=\"6\" stroke-linecap=\"round\"/>\n", across( card.slide[0] * 20 + 10 ), up( card.slide[1] * 5 ) + 2, across( card.slide[2] * 20 + 10 ), up( card.slide[3] * 5 ) + 2 );
            bool gone = frame.mangoes > 0;
            for ( int i = 0; card.things[i]; ++i ) {
                const char letter = card.things[i];
                const int middle = across( i * 20 + 10 );
                if ( letter == 'm' && !gone ) use( "mango", middle - 9, up( 0 ) - 22, 18 );
                // The crab that she lands on is gone in the last picture.
                if ( letter == 'k' && !( f == 2 && frame.mood != 'x' ) ) use( "crab", middle - 12 - ( f && i == 2 ? 12 : 0 ), up( 0 ) - 23, 24 );
                if ( letter == 'F' ) use( "tower", middle - 30, up( 0 ) - 60, 60 );
                if ( letter == 'L' && frame.mood != 'h' ) svg( "<path d=\"M%d %dV%d\" stroke=\"#2f8f3c\" stroke-width=\"3\"/>\n", middle, fy, up( 34 ) );
                if ( letter == 'L' && frame.mood == 'h' ) svg( "<path d=\"M%d %dL%d %d\" stroke=\"#2f8f3c\" stroke-width=\"3\"/>\n", middle, fy, across( frame.x ) + 2, up( frame.y ) - her );
            }
            use( mood_of( frame.mood ), across( frame.x ) - her / 2, up( frame.y ) - ( card.above ? her / 2 + 20 : her - 2 ), her );
            hearts_of( fx, fy + 114, 16, frame.hearts );
            use( "mango", fx + 62, fy + 113, 18 );
            svg( "<text x=\"%d\" y=\"%d\" class=\"small\">%d%s</text>\n", fx + 84, fy + 127, frame.mangoes, card.needed == 2 ? " van 2" : card.needed ? " van 1" : "" );
            words( fx, y + HIGH - 14, "small", frame.caption );
            if ( f ) svg( "<path d=\"M%d %dl8 7l-8 7z\" fill=\"#ffcf4a\"/>\n", fx - 15, fy + 46 );
        }
        svg( "</g>\n" );
    }
}

// The camera, from above or from aside, with what it sees.
void view_cards( int left, int top ) {
    for ( int n = 0; n < yuana3d_cards::VIEW_CARD_COUNT; ++n ) {
        const auto& card = yuana3d_cards::VIEW_CARDS[n];
        const int x = left + n * 580, y = top;
        svg( "<g id=\"belofte-%s-camera-%d\">\n", card.promise, n + 1 );
        box( x, y, 560, 250, 14, "#1d4552" );
        svg( "<circle cx=\"%d\" cy=\"%d\" r=\"16\" fill=\"#ffcf4a\"/>\n", x + 28, y + 27 );
        words( x + 28, y + 32, "nr", card.promise );
        words( x + 54, y + 34, "name", card.title );
        svg( "<text x=\"%d\" y=\"%d\" class=\"small\" text-anchor=\"end\">%s</text>\n", x + 544, y + 33, card.above ? "van boven" : "van opzij" );
        for ( int f = 0; f < 3; ++f ) {
            const auto& frame = card.frames[f];
            const int fx = x + 16 + f * 180, fy = y + 50;
            box( fx, fy, 168, 160, 3, card.above ? "#e6c98c" : "#58b7f2" );
            if ( !card.above ) box( fx, fy + 130, 168, 30, 3, "#f3d793" );
            // The camera stands on a circle around her and looks at her.
            const double angle = frame.angle * 3.14159265 / 180, back = card.above ? 58 : 100;
            const double hx = card.above ? fx + 84 : fx + 130, hy = card.above ? fy + 84 : fy + 118;
            const double dx = card.above ? std::sin( angle ) : std::cos( angle ), dy = card.above ? -std::cos( angle ) : std::sin( angle );
            const double cx = hx - dx * back, cy = hy - dy * back;
            svg( "<path d=\"M%.0f %.0fL%.0f %.0fL%.0f %.0fz\" fill=\"#fff\" opacity=\".45\"/>\n", cx, cy, hx + dx * 16 - dy * 30, hy + dy * 16 + dx * 30, hx + dx * 16 + dy * 30, hy + dy * 16 - dx * 30 );
            svg( "<circle cx=\"%.0f\" cy=\"%.0f\" r=\"9\" fill=\"#12303a\" stroke=\"#fff\" stroke-width=\"3\"/>\n", cx, cy );
            use( "run", int( hx ) - 14, int( hy ) - 16, 28 );
            words( fx, y + 232, "small", frame.caption );
            if ( f ) svg( "<path d=\"M%d %dl8 7l-8 7z\" fill=\"#ffcf4a\"/>\n", fx - 11, fy + 72 );
        }
        svg( "</g>\n" );
    }
}

void screen( int x, int y, const char* id, const char* title ) {
    svg( "<g id=\"%s\">\n", id );
    words( x, y - 12, "name", title );
    svg( "<use href=\"#beach\" transform=\"translate(%d %d)\"/>\n", x, y );
}

void bar( int x, int y, int hearts ) {
    hearts_of( x + 12, y + 10, 26, hearts );
    use( "mango", x + 10, y + 38, 26 );
    words( x + 42, y + 58, "name", "mango's" );
    svg( "<text x=\"%d\" y=\"%d\" class=\"big\">meters</text>\n", x + 280, y + 36 );
}

void panel( int x, int y, const char* head, const char* one, const char* two, const char* left, const char* right ) {
    box( x + 127, y + 57, 306, 206, 16, "#ffcf4a" );
    box( x + 130, y + 60, 300, 200, 14, "#173d4b" );
    svg( "<text x=\"%d\" y=\"%d\" class=\"big\">%s</text>\n", x + 280, y + 102, head );
    svg( "<text x=\"%d\" y=\"%d\" class=\"mid\">%s</text><text x=\"%d\" y=\"%d\" class=\"mid\">%s</text>\n", x + 280, y + 138, one, x + 280, y + 164, two );
    box( x + 146, y + 204, 126, 38, 9, "#3f7f92" );
    box( x + 288, y + 204, 126, 38, 9, "#ffcf4a" );
    svg( "<text x=\"%d\" y=\"%d\" class=\"mid\">%s</text><text x=\"%d\" y=\"%d\" class=\"mid\" style=\"fill:#3a2408\">%s</text>\n", x + 209, y + 228, left, x + 351, y + 228, right );
}

} // namespace


int main( int argc, char** argv ) {
    if ( argc < 2 || !( out = std::fopen( argv[1], "wb" ) ) ) return 1;
    constexpr int HIGH = 4168;

    svg( "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1780\" height=\"%d\" viewBox=\"0 0 1780 %d\">\n", HIGH, HIGH );
    svg( "<title>YUANA 3D, het grafische contract</title>\n<desc>Gemaakt door tests/yuana3d/design.cpp. Elke tekening bij een belofte wordt door tests/yuana3d/drawings_test.cpp met de echte spelregels nagespeeld.</desc>\n" );
    symbols();
    box( 0, 0, 1780, HIGH, 0, "#12303a" );
    use( "run", 30, 22, 72 );
    words( 112, 62, "title", "YUANA 3D" );
    words( 112, 90, "small", "Het grafische contract. Ren langs de kust, spring over krabben, duik onder netten en pak de mango's. PocketOS Labs, liggend en staand." );

    words( 30, 146, "head", "De schermen" );
    screen( 30, 192, "scherm-titel", "Begin: spatie, Enter of tikken" );
    svg( "<text x=\"310\" y=\"262\" class=\"big\" style=\"font-size:56px;fill:#ffcf4a\">YUANA 3D</text>\n" );
    use( "run", 260, 330, 110 );
    svg( "<text x=\"310\" y=\"484\" class=\"mid\">Druk op spatie of tik</text>\n" );
    box( 542, 202, 38, 38, 8, "#1d4a5a" );
    svg( "<path d=\"M550 217h6l8-8v24l-8-8h-6zM568 215v12M573 211v20\" fill=\"#fff\" stroke=\"#fff\" stroke-width=\"2\"/>\n" );
    svg( "</g>\n" );

    screen( 610, 192, "scherm-spel", "Spelen: vegen of pijltjes, tikken springt" );
    use( "crab", 872, 330, 34 );
    use( "back", 845, 376, 90 );
    bar( 610, 192, 3 );
    box( 1122, 202, 38, 38, 8, "#1d4a5a" );
    box( 1133, 211, 5, 20, 1, "#fff" );
    box( 1144, 211, 5, 20, 1, "#fff" );
    svg( "<g fill=\"none\" stroke=\"#fff\" stroke-width=\"5\" stroke-linecap=\"round\"><path d=\"M836 430h-50l12-10M786 430l12 10M944 430h50l-12-10M994 430l-12 10\"/></g>\n</g>\n" );

    screen( 1190, 192, "scherm-pauze", "Pauze: ook bij HOME, PULSE of een ander venster" );
    bar( 1190, 192, 2 );
    panel( 1190, 192, "Even pauze", "alle bewegingen staan hier", "het spel staat helemaal stil", "Stoppen", "Verder" );
    svg( "</g>\n" );

    screen( 30, 572, "scherm-af", "Af: het spel zegt eerlijk of bewaren lukte" );
    bar( 30, 572, 0 );
    panel( 30, 572, "Oei!", "hoe ver je kwam, en je record", "Bewaard, of: Bewaren lukte niet", "Stoppen", "Nog een keer" );
    svg( "</g>\n" );

    svg( "<g id=\"plekken\">\n" );
    words( 610, 560, "name", "Elke 400 meter een andere plek, daarna weer van voren af aan" );
    static constexpr const char* PLACES[4][4]{ { "Het strand", "#58b7f2", "#35c9cf", "#f3d793" }, { "De cunucu", "#6cc0e8", "#52c9b4", "#eeb876" },
        { "De zon gaat onder", "#8a4a9c", "#4fa38c", "#ffae78" }, { "Nacht bij de vuurtoren", "#0f1c4a", "#2352b0", "#857d74" } };
    for ( int i = 0; i < 4; ++i ) {
        const int x = 610 + i % 2 * 290, y = 572 + i / 2 * 162;
        box( x, y, 270, 60, 4, PLACES[i][1] );
        box( x, y + 60, 270, 93, 4, PLACES[i][3] );
        svg( "<path d=\"M%d %dh120l-120 60z\" fill=\"%s\"/>\n", x, y + 60, PLACES[i][2] );
        svg( "<circle cx=\"%d\" cy=\"%d\" r=\"%d\" fill=\"#fff0a8\"/>\n", x + 66, i == 2 ? y + 42 : y + 24, i == 2 ? 18 : 12 );
        use( "back", x + 118, y + 84, 44 );
        svg( "<text x=\"%d\" y=\"%d\" class=\"mid\">%s</text>\n", x + 178, y + 28, PLACES[i][0] );
    }
    svg( "</g>\n" );

    svg( "<g id=\"bediening\">\n" );
    words( 1190, 560, "name", "Bediening: vinger, toetsen of controller" );
    box( 1190, 572, 560, 315, 14, "#1d4552" );
    static constexpr const char* HANDS[5][3]{ { "Opzij", "veeg opzij", "pijltje links of rechts" }, { "Springen", "tik of veeg omhoog", "pijltje omhoog of spatie" },
        { "Duiken", "veeg omlaag", "pijltje omlaag" }, { "Pauze", "de knop rechtsboven", "Escape of P" }, { "Geluid", "de knop op begin en pauze", "M" } };
    for ( int i = 0; i < 5; ++i ) {
        const int y = 618 + i * 56;
        words( 1214, y, "name", HANDS[i][0] );
        words( 1324, y, "small", HANDS[i][1] );
        words( 1544, y, "small", HANDS[i][2] );
        if ( i < 4 ) box( 1214, y + 20, 512, 1, 0, "#3f6a78" );
    }
    svg( "</g>\n" );

    words( 30, 944, "head", "De levels: vrij rondlopen" );
    words( 30, 970, "small", "Van boven gezien. Hoe lichter het zand, hoe hoger. Rood met geel is de glijbaan, een groene sliert is een liaan. Bij de rode parasol ga je verder als je in het water valt." );
    int low = 0;
    for ( int i = 0; i < LEVEL_COUNT; ++i ) {
        const Level& level = LEVELS[i];
        const int x = 30 + i * 580;
        words( x, 1006, "name", ( std::to_string( i + 1 ) + ". " + level.name ).c_str() );
        words( x, 1028, "small", level.hint );
        svg( "<text x=\"%d\" y=\"1006\" class=\"small\" text-anchor=\"end\">open met %d mango's</text>\n", x + 560, level.needed );
        map( level, x, 1040 );
        low = std::max( low, 1040 + 560 / level.columns * level.rows );
    }

    int y = low + 58;
    words( 30, y, "head", "De beloften van de levels: voor en na" );
    words( 30, y + 26, "small", "Eerst getekend, daarna pas gebouwd. De computer speelt elke tekening na; klopt het spel niet, dan wordt de test rood." );
    walk_cards( 30, y + 48 );
    y += 48 + ( yuana3d_cards::WALK_CARD_COUNT + 2 ) / 3 * 246 + 48;

    words( 30, y, "head", "De camera" );
    words( 30, y + 26, "small", "Veeg rechts op het scherm, sleep met de muis, gebruik Q E R F of de rechterstick. Vooruit is steeds waar de camera kijkt." );
    view_cards( 30, y + 44 );
    y += 44 + 250 + 48;

    words( 30, y, "head", "4. De renbaan: ren naar de vuurtoren" );
    // The four places, up to the finish.
    static constexpr const char* NAMES[4]{ "Het strand", "De cunucu", "De zon gaat onder", "Nacht bij de vuurtoren" };
    static constexpr const char* TINTS[4]{ "#1f7fb0", "#a8682a", "#a34a68", "#35508f" };
    for ( int i = 0; i < 4; ++i ) {
        const int from = 1660 * i * 400 / ( FINISH / 1000 ), to = 1660 * std::min( FINISH / 1000, ( i + 1 ) * 400 ) / ( FINISH / 1000 );
        box( 30 + from, y + 26, to - from, 40, 0, TINTS[i] );
        words( 42 + from, y + 52, "small", NAMES[i] );
    }
    use( "tower", 1690, y + 6, 62 );
    svg( "<text x=\"1680\" y=\"%d\" class=\"small\" text-anchor=\"end\">R11: na %d meter gehaald, en dan mag je verder</text>\n", y + 12, FINISH / 1000 );
    y += 66;
    words( 30, y + 26, "small", "T4: eerst een krab, dan een kei, een boomstam en een net. T1 en T3: de witte lijn is echt gelopen, met elke mango en zonder een hart te verliezen. Blauw is springen, paars is duiken." );
    start_of_run( 30, y + 44 );
    cards( 30, y + 188 );
    y += 188 + ( yuana3d_cards::CARD_COUNT + 2 ) / 3 * 226;
    words( 640, y - 120, "small", "Wat je niet kunt tekenen, zoals geluid en bewaren, staat in doc/YUANA3D-CONTRACT.md." );
    svg( "</svg>\n" );
    std::fclose( out );
    return 0;
}
