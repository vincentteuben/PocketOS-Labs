//
//  PocketOS Labs - RIZZISTA - packages of parts
//

// Includes
#include "packages.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace pocketos::koper {

namespace {

constexpr float GAP = 0.25f;      // Room around a part.
constexpr float PRINT_GAP = 0.3f; // Between a printed line and a pad.

bool has( const std::string& text, const char* part ) { return text.find( part ) != text.npos; }

// The number behind a letter in a name such as R_Axial_L6.3mm_D2.5mm_P10.16mm.
float measure( const std::string& name, char letter, float otherwise ) {
    for ( size_t at = name.find( std::string( "_" ) + letter ); at != name.npos; at = name.find( std::string( "_" ) + letter, at + 1 ) ) {
        char* end = nullptr;
        const float value = std::strtof( name.c_str() + at + 2, &end );
        if ( end != name.c_str() + at + 2 && !std::strncmp( end, "mm", 2 ) && value > 0.2f && value < 100 ) return value;
    }
    return otherwise;
}

int whole( const std::string& name, const char* before ) {
    const size_t at = name.find( before );
    return at == name.npos ? 0 : std::atoi( name.c_str() + at + std::strlen( before ) );
}

class Maker {
public:
    Package p;

    void pad( const std::string& number, float x, float y, float size, float drill, bool square = false ) { p.pads.push_back( { number, { x, y }, size, size, drill, true, square } ); }
    void tall( const std::string& number, float x, float y, float w, float h, float drill, bool square = false ) { p.pads.push_back( { number, { x, y }, w, h, drill, true, square } ); }

    // The part itself; its outline is printed where no pad is.
    void box( float x0, float y0, float x1, float y1 ) {
        const Point c[] = { { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } };
        for ( int i = 0; i < 4; ++i ) line( c[i], c[( i + 1 ) % 4] );
        room.add( c[0] ), room.add( c[2] );
    }
    void round( float x, float y, float radius ) {
        p.body.push_back( { { x, y }, { x + radius, y }, true } );
        room.add( Point{ x - radius, y - radius } ), room.add( Point{ x + radius, y + radius } );
    }
    void line( Point a, Point b ) { p.body.push_back( { a, b } ); }
    void print( Point a, Point b ) { extra.push_back( { a, b } ); }

    Package done() {
        for ( const auto& pad : p.pads ) {
            room.add( Point{ pad.at.x - pad.width / 2, pad.at.y - pad.height / 2 } );
            room.add( Point{ pad.at.x + pad.width / 2, pad.at.y + pad.height / 2 } );
        }
        for ( const auto& l : extra ) room.add( l.a ), room.add( l.b );
        p.room = room.grown( GAP );
        // Whole hundredths, away from the part.
        p.room = { std::floor( p.room.x0 * 100 ) / 100, std::floor( p.room.y0 * 100 ) / 100, std::ceil( p.room.x1 * 100 ) / 100, std::ceil( p.room.y1 * 100 ) / 100 };
        for ( const auto* list : { &p.body, &extra } )
            for ( const auto& l : *list ) cut( l );
        return p;
    }

private:
    bool free( Point q ) const {
        return std::none_of( p.pads.begin(), p.pads.end(), [&]( const PackagePad& pad ) {
            return std::fabs( q.x - pad.at.x ) < pad.width / 2 + PRINT_GAP && std::fabs( q.y - pad.at.y ) < pad.height / 2 + PRINT_GAP;
        } );
    }

    // Leaves out what would be on a pad. A circle becomes short lines when it has to.
    void cut( const PackageLine& l ) {
        const float radius = std::hypot( l.b.x - l.a.x, l.b.y - l.a.y );
        const int steps = l.circle ? 72 : std::max( 1, int( radius / 0.1f ) );
        const auto at = [&]( int i ) {
            const float t = float( i ) / float( steps );
            if ( l.circle ) return Point{ l.a.x + radius * std::cos( t * 6.2831853f ), l.a.y + radius * std::sin( t * 6.2831853f ) };
            return Point{ l.a.x + t * ( l.b.x - l.a.x ), l.a.y + t * ( l.b.y - l.a.y ) };
        };
        bool all = true;
        for ( int i = 0; i <= steps; ++i ) all = all && free( at( i ) );
        if ( all ) return p.lines.push_back( l );
        int begin = -1;
        for ( int i = 0; i <= steps + 1; ++i ) {
            const bool good = i <= steps && free( at( i ) );
            if ( good && begin < 0 ) begin = i;
            if ( l.circle && good && i > begin ) p.lines.push_back( { at( i - 1 ), at( i ) } );
            if ( !l.circle && !good && begin >= 0 && i - 1 > begin ) p.lines.push_back( { at( begin ), at( i - 1 ) } );
            if ( !good ) begin = -1;
        }
    }

    Box room;
    std::vector<PackageLine> extra;
};

using Pins = std::vector<std::string>;

std::string pin( const Pins& pins, size_t i ) { return i < pins.size() ? pins[i] : std::to_string( i + 1 ); }

// Two wires and a body between them.
void axial( Maker& m, const Pins& pins, float pitch, float length, float width, bool diode ) {
    length = std::min( length, pitch - 2 );
    m.pad( pin( pins, 0 ), 0, 0, 1.6f, 0.8f, diode ), m.pad( pin( pins, 1 ), pitch, 0, 1.6f, 0.8f );
    const float x0 = ( pitch - length ) / 2, x1 = x0 + length;
    m.box( x0, -width / 2, x1, width / 2 );
    m.line( { 0, 0 }, { x0, 0 } ), m.line( { x1, 0 }, { pitch, 0 } );
    if ( diode ) m.print( { x0 + 0.7f, -width / 2 }, { x0 + 0.7f, width / 2 } ); // Its ring is at the cathode.
}

void disc( Maker& m, const Pins& pins, float pitch, float length, float width ) {
    m.pad( pin( pins, 0 ), 0, 0, 1.6f, 0.8f ), m.pad( pin( pins, 1 ), pitch, 0, 1.6f, 0.8f );
    m.box( ( pitch - length ) / 2, -width / 2, ( pitch + length ) / 2, width / 2 );
}

// Standing, with two wires below. (plus) prints that sign at the first pad.
void radial( Maker& m, const Pins& pins, float pitch, float diameter, bool plus, bool square ) {
    const float size = std::min( 1.8f, pitch - 0.5f );
    m.pad( pin( pins, 0 ), 0, 0, size, std::min( 0.9f, size - 0.6f ), square ), m.pad( pin( pins, 1 ), pitch, 0, size, std::min( 0.9f, size - 0.6f ) );
    m.round( pitch / 2, 0, diameter / 2 );
    if ( plus ) {
        const float x = pitch / 2 - diameter / 2 - 1, y = -diameter / 2 + 0.2f;
        m.print( { x - 0.5f, y }, { x + 0.5f, y } ), m.print( { x, y - 0.5f }, { x, y + 0.5f } );
    }
}

// Pads in one line, in a body from (up) above to (down) below them.
void row( Maker& m, const Pins& pins, size_t count, float pitch, float size, float drill, float side, float up, float down ) {
    for ( size_t i = 0; i < count; ++i ) m.pad( pin( pins, i ), float( i ) * pitch, 0, size, drill, !i );
    m.box( -side, -up, float( count - 1 ) * pitch + side, down );
}

// Two rows, as a chip has them. Pin 1 is at the left top.
void dual( Maker& m, const Pins& pins, size_t count, float pitch, float width, bool surface, float pad_width, float pad_height, float drill ) {
    const size_t half = ( count + 1 ) / 2;
    const float top = surface ? -float( half - 1 ) * pitch / 2 : 0, left = surface ? -width / 2 : 0;
    for ( size_t i = 0; i < count; ++i ) {
        const bool first = i < half;
        const float x = left + ( first ? 0 : width ), y = top + pitch * float( first ? i : 2 * half - 1 - i );
        m.tall( pin( pins, i ), x, y, pad_width, pad_height, drill, !i );
    }
    const float side = pad_width / 2 + ( surface ? 0.35f : 0.5f ), end = surface ? 0.7f : 1.3f;
    const float x0 = left + side, x1 = left + width - side, y0 = top - end, y1 = top + pitch * float( half - 1 ) + end;
    m.box( x0, y0, x1, y1 );
    // The mark at the side of pin 1.
    const float middle = ( x0 + x1 ) / 2, notch = std::min( 1.0f, ( x1 - x0 ) / 6 );
    m.line( { middle - notch, y0 }, { middle, y0 + notch } ), m.line( { middle, y0 + notch }, { middle + notch, y0 } );
}

void chip( Maker& m, const Pins& pins, float at, float width, float height, float length, float body, bool mark ) {
    m.p.surface = true;
    m.tall( pin( pins, 0 ), -at, 0, width, height, 0 ), m.tall( pin( pins, 1 ), at, 0, width, height, 0 );
    m.box( -length / 2, -body / 2, length / 2, body / 2 );
    if ( mark ) m.print( { -at - width / 2 - 0.35f, -height / 2 }, { -at - width / 2 - 0.35f, height / 2 } );
}

// What the name of a package in the libraries of KiCad says. False for one that is not known here.
bool by_name( Maker& m, const std::string& name, const Pins& pins ) {
    const size_t count = pins.size();
    const auto starts = [&]( const char* text ) { return name.rfind( text, 0 ) == 0; };
    const bool lying = has( name, "_Horizontal" );
    m.p.title = name;

    struct Chip {
        const char* size;
        float at, width, height, length, body;
    };
    constexpr Chip CHIPS[] = { { "_0402_1005Metric", 0.51f, 0.54f, 0.64f, 1.0f, 0.5f }, { "_0603_1608Metric", 0.825f, 0.8f, 0.95f, 1.6f, 0.8f },
        { "_0805_2012Metric", 0.95f, 1.0f, 1.45f, 2.0f, 1.25f }, { "_1206_3216Metric", 1.475f, 1.15f, 1.8f, 3.2f, 1.6f }, { "_1210_3225Metric", 1.475f, 1.15f, 2.7f, 3.2f, 2.5f } };
    for ( const auto& c : CHIPS )
        if ( has( name, c.size ) && count == 2 && ( starts( "R_" ) || starts( "C_" ) || starts( "L_" ) || starts( "D_" ) || starts( "LED_" ) || starts( "Fuse_" ) ) ) {
            chip( m, pins, c.at, c.width, c.height, c.length, c.body, starts( "D_" ) || starts( "LED_" ) );
            return true;
        }

    const float pitch = measure( name, 'P', 0 );
    if ( starts( "R_Axial" ) && lying && pitch > 5 && count == 2 ) return axial( m, pins, pitch, measure( name, 'L', 6.3f ), measure( name, 'D', 2.5f ), false ), true;
    if ( starts( "L_Axial" ) && lying && pitch > 5 && count == 2 ) return axial( m, pins, pitch, measure( name, 'L', 7 ), measure( name, 'D', 3 ), false ), true;
    if ( starts( "D_" ) && lying && pitch > 5 && count == 2 ) return axial( m, pins, pitch, has( name, "DO-35" ) ? 4 : has( name, "DO-201" ) ? 9.5f : 5.2f, has( name, "DO-35" ) ? 2 : has( name, "DO-201" ) ? 5.3f : 2.7f, true ), true;
    if ( ( starts( "C_Disc" ) || starts( "C_Rect" ) ) && pitch > 0 && count == 2 ) return disc( m, pins, pitch, measure( name, starts( "C_Rect" ) ? 'L' : 'D', pitch + 1 ), measure( name, 'W', 2.5f ) ), true;
    if ( starts( "CP_Radial" ) && pitch > 0 && count == 2 ) return radial( m, pins, pitch, measure( name, 'D', 5 ), true, true ), true;
    if ( ( starts( "C_Radial" ) || starts( "L_Radial" ) ) && pitch > 0 && count == 2 ) return radial( m, pins, pitch, measure( name, 'D', pitch + 2 ), false, false ), true;
    if ( starts( "LED_D" ) && count == 2 && measure( name, 'D', 0 ) > 0 ) return radial( m, pins, 2.54f, measure( name, 'D', 5 ) + 0.8f, false, true ), true;
    if ( starts( "TO-92" ) && count == 3 && ( has( name, "_Inline_Wide" ) || name == "TO-92_Inline" ) ) {
        const bool wide = has( name, "Wide" );
        const float step = wide ? 2.54f : 1.27f;
        for ( size_t i = 0; i < 3; ++i ) m.tall( pin( pins, i ), float( i ) * step, 0, wide ? 1.5f : 1.05f, 1.5f, wide ? 0.8f : 0.75f, !i );
        m.box( step - 2.6f, -2.5f, step + 2.6f, 1.75f );
        return true;
    }
    if ( starts( "TO-220-3_Vertical" ) && count == 3 ) return row( m, pins, 3, 2.54f, 1.9f, 1.1f, 2.6f, 3.2f, 1.5f ), true;
    if ( const int n = whole( name, "DIP-" ); starts( "DIP-" ) && n >= 4 && n <= 64 && n % 2 == 0 && count <= size_t( n ) ) {
        Pins all;
        for ( int i = 1; i <= n; ++i ) all.push_back( std::to_string( i ) );
        return dual( m, all, size_t( n ), 2.54f, measure( name, 'W', 7.62f ), false, 1.6f, 1.6f, 0.8f ), true;
    }
    if ( const int n = whole( name, "SOIC-" ); starts( "SOIC-" ) && has( name, "_3.9x" ) && has( name, "_P1.27mm" ) && !has( name, "EP" ) && n >= 6 && n <= 24 && n % 2 == 0 && count <= size_t( n ) ) {
        Pins all;
        for ( int i = 1; i <= n; ++i ) all.push_back( std::to_string( i ) );
        m.p.surface = true;
        return dual( m, all, size_t( n ), 1.27f, 4.95f, true, 1.95f, 0.6f, 0 ), true;
    }
    if ( const int n = whole( name, "_1x" ); n >= 1 && n <= 40 && count <= size_t( n ) ) {
        Pins all;
        for ( int i = 1; i <= n; ++i ) all.push_back( std::to_string( i ) );
        if ( ( starts( "PinHeader_1x" ) || starts( "PinSocket_1x" ) ) && has( name, "_P2.54mm_Vertical" ) ) {
            for ( int i = 0; i < n; ++i ) m.pad( all[size_t( i )], 0, float( i ) * 2.54f, 1.7f, 1, !i );
            m.box( -1.27f, -1.27f, 1.27f, float( n - 1 ) * 2.54f + 1.27f );
            return true;
        }
    }
    return false;
}

// The usual package of our own parts, and of what has as many pins.
void own( Maker& m, const std::string& part, const Pins& pins ) {
    const size_t count = pins.size();
    const auto is = [&]( std::initializer_list<const char*> names ) { return std::any_of( names.begin(), names.end(), [&]( const char* n ) { return part == n; } ); };
    const auto named = [&]( const char* name, const char* title ) { m.p.name = name, m.p.title = title; };

    if ( count == 2 ) {
        if ( is( { "D", "D_Zener", "1N4007", "1N4148", "D_Schottky" } ) ) return named( "Diode_P10.16mm", "Diode with wires, 10.16 mm between them" ), axial( m, pins, 10.16f, 5.2f, 2.7f, true );
        if ( is( { "C", "C_Small" } ) ) return named( "Capacitor_P5.08mm", "Small capacitor, 5.08 mm between its wires" ), disc( m, pins, 5.08f, 5.5f, 2.6f );
        if ( is( { "C_Polarized", "CP", "C_Polarized_Small" } ) ) return named( "Electrolytic_D6.3mm_P2.54mm", "Electrolytic capacitor of 6.3 mm, standing" ), radial( m, pins, 2.54f, 6.5f, true, true );
        if ( is( { "LED" } ) ) return named( "LED_5mm", "Light emitting diode of 5 mm; pad 1 is the cathode" ), radial( m, pins, 2.54f, 5.8f, false, true );
        if ( is( { "L", "L_Small", "L_Core_Ferrite" } ) ) return named( "Coil_D9mm_P5.08mm", "Standing coil of 9 mm" ), radial( m, pins, 5.08f, 9.2f, false, false );
        if ( is( { "Fuse", "Fuse_Small" } ) ) {
            named( "Fuse_5x20mm", "Holder for a fuse of 5 by 20 mm" );
            m.pad( pin( pins, 0 ), 0, 0, 2.6f, 1.3f ), m.pad( pin( pins, 1 ), 22.6f, 0, 2.6f, 1.3f );
            return m.box( -1.2f, -4.8f, 23.8f, 4.8f );
        }
        if ( is( { "Button", "SW_Push" } ) ) {
            // Its pins are joined inside, two by two.
            named( "Button_6x6mm", "Push button of 6 by 6 mm" );
            m.pad( pin( pins, 0 ), 0, 0, 1.9f, 1.1f, true ), m.pad( pin( pins, 0 ), 6.5f, 0, 1.9f, 1.1f );
            m.pad( pin( pins, 1 ), 0, 4.5f, 1.9f, 1.1f ), m.pad( pin( pins, 1 ), 6.5f, 4.5f, 1.9f, 1.1f );
            m.round( 3.25f, 2.25f, 1.75f );
            return m.box( 0.25f, -0.75f, 6.25f, 5.25f );
        }
        if ( is( { "R", "R_Small", "R_US" } ) ) return named( "Resistor_P10.16mm", "Resistor with wires, 10.16 mm between them" ), axial( m, pins, 10.16f, 6.3f, 2.5f, false );
    }
    if ( !count ) {
        named( "Hole_3.2mm", "Hole for a screw of 3 mm" );
        m.p.pads.push_back( { "", {}, 3.2f, 3.2f, 3.2f, false, false } );
        return m.round( 0, 0, 3 );
    }
    if ( is( { "Transformer" } ) && count == 4 ) {
        named( "Transformer_32x27mm", "Transformer for a board, 32 by 27 mm; 25 mm between its two sides" );
        for ( size_t i = 0; i < 4; ++i ) m.pad( pin( pins, i ), i < 2 ? 0 : 25, i == 0 || i == 3 ? 0 : 10, 2.6f, 1.3f, !i );
        return m.box( -3.5f, -8.5f, 28.5f, 18.5f );
    }
    if ( is( { "Bridge" } ) && count == 4 ) return named( "Bridge_1x04_P5.08mm", "Bridge rectifier with its pins in one row" ), row( m, pins, 4, 5.08f, 2.2f, 1.2f, 2.8f, 2, 2 );
    if ( is( { "R_Potentiometer", "RV" } ) && count == 3 ) return named( "Trimmer_1x03_P2.54mm", "Small potentiometer to set with a screwdriver" ), row( m, pins, 3, 2.54f, 1.7f, 0.8f, 2.3f, 2.6f, 2.6f );
    if ( ( is( { "Q_NMOS", "Q_PMOS", "Regulator" } ) || part.rfind( "LM78", 0 ) == 0 || part.rfind( "L78", 0 ) == 0 ) && count == 3 ) {
        named( "TO-220_standing", "TO-220, standing" );
        row( m, pins, 3, 2.54f, 1.9f, 1.1f, 2.6f, 3.2f, 1.5f );
        return m.print( { -2.6f, -1.9f }, { 7.68f, -1.9f } ); // Its metal side.
    }
    if ( part[0] == 'Q' && count == 3 ) {
        named( "TO-92_P2.54mm", "TO-92 with its wires bent to 2.54 mm" );
        row( m, pins, 3, 2.54f, 1.6f, 0.8f, 1.5f, 2.5f, 1.75f );
        return;
    }
    // Things outside the board get a terminal.
    if ( count == 2 || count == 3 || is( { "Terminal_2", "Terminal_3" } ) ) {
        const auto n = std::to_string( count );
        named( ( "Terminal_1x0" + n + "_P5.08mm" ).c_str(), ( "Screw terminal with " + n + " ways, 5.08 mm" ).c_str() );
        return row( m, pins, count, 5.08f, 2.6f, 1.3f, 2.54f, 5, 4.4f );
    }
    const auto n = std::to_string( count );
    if ( count >= 4 && count <= 40 ) {
        // The numbers of a chip go around, whatever pins the symbol leaves out.
        size_t most = 0;
        bool numbers = true;
        for ( const auto& p : pins ) {
            numbers = numbers && !p.empty() && p.size() < 3 && std::all_of( p.begin(), p.end(), []( char c ) { return c >= '0' && c <= '9'; } );
            if ( numbers ) most = std::max( most, size_t( std::atoi( p.c_str() ) ) );
        }
        if ( numbers && most <= 40 ) {
            const size_t legs = std::max<size_t>( most <= 8 ? 8 : most + most % 2, 4 );
            Pins all;
            for ( size_t i = 1; i <= legs; ++i ) all.push_back( std::to_string( i ) );
            named( ( "DIP-" + std::to_string( legs ) + "_W7.62mm" ).c_str(), ( "Chip with " + std::to_string( legs ) + " legs in two rows" ).c_str() );
            return dual( m, all, legs, 2.54f, legs > 20 ? 15.24f : 7.62f, false, 1.6f, 1.6f, 0.8f );
        }
    }
    named( ( "Pins_1x" + n + "_P2.54mm" ).c_str(), ( n + " pins in one row" ).c_str() );
    row( m, pins, count, 2.54f, 1.7f, 1, 1.27f, 1.27f, 1.27f );
}

} // namespace


Package package_for( const std::string& wanted, const std::string& part, const std::vector<std::string>& pins ) {
    const size_t colon = wanted.find( ':' );
    if ( colon != wanted.npos ) {
        Maker m;
        // Every pin needs its pad, whatever the name promises.
        const auto has_pad = [&]( const std::string& pin ) { return std::any_of( m.p.pads.begin(), m.p.pads.end(), [&]( const PackagePad& pad ) { return pad.number == pin; } ); };
        if ( by_name( m, wanted.substr( colon + 1 ), pins ) && std::all_of( pins.begin(), pins.end(), has_pad ) ) {
            m.p.name = wanted;
            return m.done();
        }
    }
    Maker m;
    own( m, part.empty() ? "?" : part, pins );
    m.p.name = "RIZZISTA:" + m.p.name;
    m.p.known = wanted.empty() || pins.empty();
    return m.done();
}

} // namespace pocketos::koper
