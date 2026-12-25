//
//  PocketOS Labs - Koper - neat drawing
//

// Includes
#include "layout.h"

#include <algorithm>
#include <cmath>

namespace pocketos::koper {

namespace {

constexpr float SAME = 0.01f;      // KiCad stores 0.0001 mm; this is one hundredth.
constexpr float TEXT_GAP = 0.15f;  // Air between a text and its surroundings.
constexpr float NEAR = 1.0f;       // Less than one 1.27 mm grid step.

float distance( Point a, Point b ) {
    return std::hypot( a.x - b.x, a.y - b.y );
}

// Length of the line inside the box, zero when it stays outside.
float length_inside( Point a, Point b, const Box& box ) {
    const float dx = b.x - a.x, dy = b.y - a.y;
    float from = 0, to = 1;

    const auto clip = [&]( float direction, float room ) {
        if ( std::fabs( direction ) < 1e-6f ) return room >= 0;
        const float t = room / direction;
        if ( direction < 0 ) from = std::max( from, t );
        else to = std::min( to, t );
        return from <= to;
    };

    if ( !clip( -dx, a.x - box.x0 ) || !clip( dx, box.x1 - a.x ) || !clip( -dy, a.y - box.y0 ) ||
        !clip( dy, box.y1 - a.y ) )
        return -1.0f;

    return ( to - from ) * std::hypot( dx, dy );
}

bool touches( const Line& line, const Box& box ) {
    return length_inside( line.a, line.b, box.grown( line.width / 2 ) ) >= 0;
}

bool movable( const Text& text ) {
    return text.symbol != NO_OWNER && ( text.role == Role::Reference || text.role == Role::Value );
}

Box shifted( Box box, Point by ) {
    return { box.x0 + by.x, box.y0 + by.y, box.x1 + by.x, box.y1 + by.y };
}

} // namespace


TidyResult tidy_texts( Schematic& schematic ) {
    TidyResult result;

    // Every place on a quarter of the KiCad grid, the nearest first. Straight
    // moves go before slanted ones, so columns of values stay aligned.
    std::vector<Point> places;
    constexpr float STEP = 0.635f;
    constexpr int REACH = int( MAX_TEXT_SHIFT / STEP );
    for ( int y = -REACH; y <= REACH; ++y )
        for ( int x = -REACH; x <= REACH; ++x )
            if ( x || y ) places.push_back( { float( x ) * STEP, float( y ) * STEP } );

    const auto cost = []( Point p ) {
        return std::hypot( p.x, p.y ) + 0.5f * std::min( std::fabs( p.x ), std::fabs( p.y ) );
    };
    std::stable_sort( places.begin(), places.end(), [&]( Point a, Point b ) { return cost( a ) < cost( b ); } );
    places.erase( std::remove_if( places.begin(), places.end(),
                      []( Point p ) { return std::hypot( p.x, p.y ) > MAX_TEXT_SHIFT; } ),
        places.end() );

    std::vector<const Line*> lines;
    std::vector<Box> texts;
    std::vector<std::pair<Box, int>> bodies;

    for ( size_t i = 0; i < schematic.texts.size(); ++i ) {
        auto& text = schematic.texts[i];
        if ( !movable( text ) ) continue;

        // Only things within reach can matter for this text.
        const Box home = text.box().grown( TEXT_GAP );
        const Box reach = home.grown( MAX_TEXT_SHIFT );
        lines.clear();
        texts.clear();
        bodies.clear();

        for ( const auto& line : schematic.lines )
            if ( line.role != Role::Mark && touches( line, reach ) )
                lines.push_back( &line );

        for ( size_t k = 0; k < schematic.texts.size(); ++k )
            if ( k != i && schematic.texts[k].box().overlaps( reach ) )
                texts.push_back( schematic.texts[k].box() );

        for ( size_t k = 0; k < schematic.symbols.size(); ++k )
            if ( !schematic.symbols[k].body.empty() && schematic.symbols[k].body.overlaps( reach ) )
                bodies.push_back( { schematic.symbols[k].body, int( k ) } );

        const auto free = [&]( const Box& box ) {
            for ( const auto& other : texts )
                if ( box.overlaps( other ) ) return false;
            for ( const auto* line : lines )
                if ( touches( *line, box ) ) return false;
            return true;
        };

        if ( free( home ) ) continue;

        // A free place inside another part would name the wrong one.
        const auto own = [&]( const Box& box ) {
            for ( const auto& [body, owner] : bodies )
                if ( owner != text.symbol && box.overlaps( body ) ) return false;
            return true;
        };

        const auto found = std::find_if( places.begin(), places.end(), [&]( Point by ) {
            const Box box = shifted( home, by );
            return own( box ) && free( box );
        } );

        if ( found == places.end() ) {
            ++result.unsolved;
        } else {
            text.moved = *found;
            ++result.moved;
        }
    }

    return result;
}


const char* describe( Problem problem ) {
    switch ( problem ) {
    case Problem::LinesOverlap: return "Lines on top of each other";
    case Problem::LineThroughPart: return "Line through a part";
    case Problem::PartsOverlap: return "Parts on top of each other";
    case Problem::WrongTakeOff: return "Line runs back over a pin";
    case Problem::NearMiss: return "Line ends just beside a pin";
    }
    return "";
}

namespace {

// Shared length of two lines on the same infinite line, and its middle.
float shared_length( const Wire& a, const Wire& b, Point& middle ) {
    const float length = distance( a.a, a.b );
    if ( length < SAME ) return 0;

    const float dx = ( a.b.x - a.a.x ) / length, dy = ( a.b.y - a.a.y ) / length;
    const auto across = [&]( Point p ) { return ( p.x - a.a.x ) * dy - ( p.y - a.a.y ) * dx; };
    const auto along = [&]( Point p ) { return ( p.x - a.a.x ) * dx + ( p.y - a.a.y ) * dy; };
    if ( std::fabs( across( b.a ) ) > SAME || std::fabs( across( b.b ) ) > SAME ) return 0;

    const float from = std::max( 0.0f, std::min( along( b.a ), along( b.b ) ) );
    const float to = std::min( length, std::max( along( b.a ), along( b.b ) ) );
    middle = { a.a.x + dx * ( from + to ) / 2, a.a.y + dy * ( from + to ) / 2 };
    return to - from;
}

std::string pin_label( const Symbol& symbol, const Pin& pin ) {
    return symbol.reference + " pin " + pin.number;
}

} // namespace

std::vector<Finding> check( const Schematic& schematic ) {
    std::vector<Finding> findings;
    const auto& wires = schematic.wires;
    const auto& symbols = schematic.symbols;

    // Lines on lines.
    for ( size_t i = 0; i < wires.size(); ++i )
        for ( size_t k = i + 1; k < wires.size(); ++k ) {
            Point middle;
            if ( shared_length( wires[i], wires[k], middle ) > SAME )
                findings.push_back( { Problem::LinesOverlap, middle, "" } );
        }

    // Lines and parts. Power signs are only a name on a line.
    for ( size_t s = 0; s < symbols.size(); ++s ) {
        const auto& symbol = symbols[s];
        if ( symbol.body.empty() ) continue;

        const Box inner = symbol.body.grown( -0.3f );
        if ( !symbol.power && !inner.empty() )
            for ( const auto& wire : wires ) {
                if ( length_inside( wire.a, wire.b, inner ) <= 0.3f ) continue;

                // Some symbols have a pin that ends inside their own outline.
                const bool own = std::any_of( symbol.pins.begin(), symbol.pins.end(), [&]( const Pin& pin ) {
                    return inner.contains( pin.end ) &&
                        ( distance( pin.end, wire.a ) < SAME || distance( pin.end, wire.b ) < SAME );
                } );
                if ( own ) continue;

                Point middle{ ( wire.a.x + wire.b.x ) / 2, ( wire.a.y + wire.b.y ) / 2 };
                if ( !inner.contains( middle ) ) middle = symbol.body.center();
                findings.push_back( { Problem::LineThroughPart, middle, symbol.reference } );
            }

        for ( size_t k = s + 1; k < symbols.size() && !symbol.power; ++k ) {
            const Box other = symbols[k].body.grown( -0.3f );
            if ( !symbols[k].power && !inner.empty() && !other.empty() && inner.overlaps( other ) )
                findings.push_back( { Problem::PartsOverlap, symbols[k].body.center(),
                    symbol.reference + " and " + symbols[k].reference } );
        }
    }

    // Pins and the ends of lines.
    for ( const auto& symbol : symbols )
        for ( const auto& pin : symbol.pins ) {
            bool connected = false;

            for ( const auto& wire : wires ) {
                const bool at_a = distance( wire.a, pin.end ) < SAME;
                const bool at_b = distance( wire.b, pin.end ) < SAME;
                if ( !at_a && !at_b ) {
                    Wire point{ pin.end, pin.end, false };
                    Point ignored;
                    const Box line = [&] { Box b; b.add( wire.a ); b.add( wire.b ); return b.grown( SAME ); }();
                    if ( line.contains( pin.end ) && std::fabs( shared_length( wire, point, ignored ) ) < SAME )
                        connected = true;
                    continue;
                }

                connected = true;
                const Point other = at_a ? wire.b : wire.a;
                const float length = distance( other, pin.end );
                if ( pin.length < SAME || length < SAME ) continue;

                // The cosine between wire and pin: one means straight back.
                const float same_way = ( ( other.x - pin.end.x ) * pin.inward.x +
                                           ( other.y - pin.end.y ) * pin.inward.y ) / length;
                if ( same_way > 0.99f )
                    findings.push_back( { Problem::WrongTakeOff, pin.end, pin_label( symbol, pin ) } );
            }

            if ( connected ) continue;

            const auto on_pin = [&]( Point p ) { return distance( p, pin.end ) < SAME; };
            if ( std::any_of( schematic.no_connects.begin(), schematic.no_connects.end(), on_pin ) ||
                std::any_of( schematic.label_points.begin(), schematic.label_points.end(), on_pin ) )
                continue;

            for ( const auto& wire : wires )
                for ( const Point end : { wire.a, wire.b } ) {
                    if ( distance( end, pin.end ) >= NEAR ) continue;

                    // An end that already joins something is not a miss.
                    const auto joins = [&]( Point p ) { return distance( p, end ) < SAME; };
                    int joined = 0;
                    for ( const auto& w : wires ) joined += joins( w.a ) + joins( w.b );
                    for ( const auto& s : symbols )
                        for ( const auto& p : s.pins ) joined += joins( p.end );
                    if ( joined == 1 )
                        findings.push_back( { Problem::NearMiss, end, pin_label( symbol, pin ) } );
                }
        }

    return findings;
}

} // namespace pocketos::koper
