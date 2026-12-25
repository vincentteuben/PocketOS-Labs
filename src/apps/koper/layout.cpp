//
//  PocketOS Labs - RIZZISTA - neat drawing
//

// Includes
#include "layout.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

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

Box around( Point a, Point b ) {
    Box box;
    box.add( a );
    box.add( b );
    return box;
}

// Finds what lies near a place without looking at the whole sheet: the sheet
// is cut in squares that remember what touches them.
class Squares {
public:
    void add( const Box& box, uint32_t id ) {
        if ( id >= seen_.size() ) seen_.resize( id + 1, 0 );
        const auto r = range( box );
        if ( ( r.x1 - r.x0 + 1 ) * ( r.y1 - r.y0 + 1 ) > MANY ) {
            large_.push_back( id );
            return;
        }

        for ( int64_t y = r.y0; y <= r.y1; ++y )
            for ( int64_t x = r.x0; x <= r.x1; ++x ) squares_[key( x, y )].push_back( id );
    }

    // Calls (use) once for each neighbour; there can be a few too many.
    template <typename Use>
    void near( const Box& box, Use use ) {
        ++round_;
        const auto visit = [&]( uint32_t id ) {
            if ( seen_[id] == round_ ) return;
            seen_[id] = round_;
            ++work;
            use( id );
        };

        for ( const uint32_t id : large_ ) visit( id );

        const auto r = range( box );
        if ( ( r.x1 - r.x0 + 1 ) * ( r.y1 - r.y0 + 1 ) > int64_t( squares_.size() ) ) {
            for ( const auto& [place, ids] : squares_ )
                for ( const uint32_t id : ids ) visit( id );
            return;
        }

        for ( int64_t y = r.y0; y <= r.y1; ++y )
            for ( int64_t x = r.x0; x <= r.x1; ++x )
                if ( const auto found = squares_.find( key( x, y ) ); found != squares_.end() )
                    for ( const uint32_t id : found->second ) visit( id );
    }

    // A file made to be slow must not stop the app.
    static constexpr size_t MAX_WORK = 20000000;
    bool tired() const { return work > MAX_WORK; }
    size_t work = 0;

private:
    static constexpr float SIZE = 10.0f;
    static constexpr int64_t MANY = 400;

    struct Range {
        int64_t x0, y0, x1, y1;
    };

    static Range range( const Box& box ) {
        return { int64_t( std::floor( box.x0 / SIZE ) ), int64_t( std::floor( box.y0 / SIZE ) ),
            int64_t( std::floor( box.x1 / SIZE ) ), int64_t( std::floor( box.y1 / SIZE ) ) };
    }

    static uint64_t key( int64_t x, int64_t y ) { return uint64_t( x ) << 32 ^ uint32_t( y ); }

    std::unordered_map<uint64_t, std::vector<uint32_t>> squares_;
    std::vector<uint32_t> large_;
    std::vector<uint32_t> seen_;
    uint32_t round_ = 0;
};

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

    Squares line_squares, text_squares, body_squares;
    for ( size_t k = 0; k < schematic.lines.size(); ++k )
        if ( schematic.lines[k].role != Role::Mark )
            line_squares.add( around( schematic.lines[k].a, schematic.lines[k].b ).grown( 0.5f ), uint32_t( k ) );
    for ( size_t k = 0; k < schematic.symbols.size(); ++k )
        if ( !schematic.symbols[k].body.empty() ) body_squares.add( schematic.symbols[k].body, uint32_t( k ) );

    // A text can move, so its square also covers every place it can go to.
    for ( size_t k = 0; k < schematic.texts.size(); ++k )
        text_squares.add( movable( schematic.texts[k] ) ? schematic.texts[k].box().grown( MAX_TEXT_SHIFT ) :
                                                          schematic.texts[k].box(), uint32_t( k ) );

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

        line_squares.near( reach, [&]( uint32_t k ) {
            if ( touches( schematic.lines[k], reach ) ) lines.push_back( &schematic.lines[k] );
        } );
        text_squares.near( reach, [&]( uint32_t k ) {
            if ( k != i && schematic.texts[k].box().overlaps( reach ) ) texts.push_back( schematic.texts[k].box() );
        } );
        body_squares.near( reach, [&]( uint32_t k ) {
            if ( schematic.symbols[k].body.overlaps( reach ) ) bodies.push_back( { schematic.symbols[k].body, int( k ) } );
        } );

        if ( line_squares.tired() || text_squares.tired() || body_squares.tired() ) {
            result.complete = false;
            break;
        }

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
    case Problem::TextClash: return "Text on a line or on another text";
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

bool on_wire( const Wire& wire, Point p ) {
    const float length = distance( wire.a, wire.b );
    if ( length < SAME || !around( wire.a, wire.b ).grown( SAME ).contains( p ) ) return false;

    const float across = ( p.x - wire.a.x ) * ( wire.b.y - wire.a.y ) - ( p.y - wire.a.y ) * ( wire.b.x - wire.a.x );
    return std::fabs( across ) / length < SAME;
}

std::string pin_label( const Symbol& symbol, const Pin& pin ) {
    return symbol.reference + " pin " + pin.number;
}

} // namespace

CheckResult check( const Schematic& schematic ) {
    CheckResult result;
    const auto& wires = schematic.wires;
    const auto& symbols = schematic.symbols;

    constexpr size_t MAX_FINDINGS = 999;
    const auto add = [&]( Problem problem, Point place, std::string detail ) {
        if ( result.findings.size() < MAX_FINDINGS ) result.findings.push_back( { problem, place, std::move( detail ) } );
        else result.complete = false;
    };

    Squares wire_squares, body_squares, pin_squares, line_squares, text_squares;
    const auto tired = [&] {
        if ( wire_squares.tired() || body_squares.tired() || pin_squares.tired() || line_squares.tired() ||
            text_squares.tired() )
            result.complete = false;
        return !result.complete;
    };

    std::vector<Point> pins;
    for ( size_t i = 0; i < wires.size(); ++i ) wire_squares.add( around( wires[i].a, wires[i].b ), uint32_t( i ) );
    for ( size_t s = 0; s < symbols.size(); ++s ) {
        if ( !symbols[s].body.empty() ) body_squares.add( symbols[s].body, uint32_t( s ) );
        for ( const auto& pin : symbols[s].pins ) {
            if ( pin.hidden ) continue;
            pin_squares.add( around( pin.end, pin.end ), uint32_t( pins.size() ) );
            pins.push_back( pin.end );
        }
    }

    // Lines on lines.
    for ( size_t i = 0; i < wires.size() && !tired(); ++i )
        wire_squares.near( around( wires[i].a, wires[i].b ).grown( SAME ), [&]( uint32_t k ) {
            Point middle;
            if ( k > i && shared_length( wires[i], wires[k], middle ) > SAME ) add( Problem::LinesOverlap, middle, "" );
        } );

    // Lines and parts. Power signs are only a name on a line.
    for ( size_t s = 0; s < symbols.size() && !tired(); ++s ) {
        const auto& symbol = symbols[s];
        const Box inner = symbol.body.grown( -0.3f );
        if ( symbol.body.empty() || symbol.power || inner.empty() ) continue;

        wire_squares.near( inner, [&]( uint32_t k ) {
            const auto& wire = wires[k];
            if ( length_inside( wire.a, wire.b, inner ) <= 0.3f ) return;

            // Some symbols have a pin that ends inside their own outline.
            const bool own = std::any_of( symbol.pins.begin(), symbol.pins.end(), [&]( const Pin& pin ) {
                return inner.contains( pin.end ) &&
                    ( distance( pin.end, wire.a ) < SAME || distance( pin.end, wire.b ) < SAME );
            } );
            if ( own ) return;

            Point middle{ ( wire.a.x + wire.b.x ) / 2, ( wire.a.y + wire.b.y ) / 2 };
            if ( !inner.contains( middle ) ) middle = symbol.body.center();
            add( Problem::LineThroughPart, middle, symbol.reference );
        } );

        body_squares.near( inner, [&]( uint32_t k ) {
            const Box other = symbols[k].body.grown( -0.3f );
            if ( k > s && !symbols[k].power && !other.empty() && inner.overlaps( other ) )
                add( Problem::PartsOverlap, symbols[k].body.center(), symbol.reference + " and " + symbols[k].reference );
        } );
    }

    // Pins and the ends of lines.
    for ( const auto& symbol : symbols ) {
        if ( tired() ) break;

        for ( const auto& pin : symbol.pins ) {
            if ( pin.hidden ) continue;
            bool connected = false;
            std::vector<Point> ends;

            wire_squares.near( around( pin.end, pin.end ).grown( NEAR ), [&]( uint32_t k ) {
                const auto& wire = wires[k];
                const bool at_a = distance( wire.a, pin.end ) < SAME;
                const bool at_b = distance( wire.b, pin.end ) < SAME;
                if ( !at_a && !at_b ) {
                    if ( on_wire( wire, pin.end ) ) connected = true;
                    for ( const Point end : { wire.a, wire.b } )
                        if ( distance( end, pin.end ) < NEAR ) ends.push_back( end );
                    return;
                }

                connected = true;
                const Point other = at_a ? wire.b : wire.a;
                const float length = distance( other, pin.end );
                if ( pin.length < SAME || length < SAME ) return;

                // The cosine between wire and pin: one means straight back.
                const float same_way = ( ( other.x - pin.end.x ) * pin.inward.x +
                                           ( other.y - pin.end.y ) * pin.inward.y ) / length;
                if ( same_way > 0.99f ) add( Problem::WrongTakeOff, pin.end, pin_label( symbol, pin ) );
            } );

            if ( connected || ends.empty() ) continue;

            const auto on_pin = [&]( Point p ) { return distance( p, pin.end ) < SAME; };
            if ( std::any_of( schematic.no_connects.begin(), schematic.no_connects.end(), on_pin ) ||
                std::any_of( schematic.labels.begin(), schematic.labels.end(), on_pin ) )
                continue;

            for ( const Point end : ends ) {
                // An end that already joins something is not a miss.
                const auto joins = [&]( Point p ) { return distance( p, end ) < SAME; };
                int joined = 0;
                const Box place = around( end, end ).grown( SAME );
                wire_squares.near( place, [&]( uint32_t k ) { joined += joins( wires[k].a ) + joins( wires[k].b ); } );
                pin_squares.near( place, [&]( uint32_t k ) { joined += joins( pins[k] ); } );
                if ( joined == 1 ) add( Problem::NearMiss, end, pin_label( symbol, pin ) );
            }
        }
    }

    // Texts that still stand on something, also after tidy_texts(). The boxes
    // shrink by a hair, because letters may touch the air of each other.
    const auto& texts = schematic.texts;
    const auto ink = [&]( size_t k ) { return texts[k].box().grown( -0.05f * texts[k].height ); };
    for ( size_t k = 0; k < texts.size(); ++k ) text_squares.add( texts[k].box(), uint32_t( k ) );
    for ( size_t k = 0; k < schematic.lines.size(); ++k )
        if ( schematic.lines[k].role != Role::Mark )
            line_squares.add( around( schematic.lines[k].a, schematic.lines[k].b ), uint32_t( k ) );

    for ( size_t i = 0; i < texts.size() && !tired(); ++i ) {
        const Box box = ink( i );
        if ( box.empty() ) continue;

        bool clash = false;
        text_squares.near( box, [&]( uint32_t k ) {
            if ( clash || k <= i || !box.overlaps( ink( k ) ) ) return;
            clash = true;
            add( Problem::TextClash, box.center(), "\"" + texts[i].value + "\" and \"" + texts[k].value + "\"" );
        } );
        if ( clash ) continue;

        line_squares.near( box, [&]( uint32_t k ) {
            const auto& line = schematic.lines[k];
            if ( clash || !touches( line, box ) ) return;

            // How a symbol places its own pin names and words is up to its maker.
            if ( !movable( texts[i] ) && texts[i].symbol != NO_OWNER && line.symbol == texts[i].symbol ) return;

            clash = true;
            add( Problem::TextClash, box.center(), "\"" + texts[i].value + "\" on a line" );
        } );
    }

    return result;
}

} // namespace pocketos::koper
