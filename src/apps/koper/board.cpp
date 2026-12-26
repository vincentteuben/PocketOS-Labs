//
//  PocketOS Labs - RIZZISTA - printed circuit board
//

// Includes
#include "board.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <functional>
#include <set>

namespace pocketos::koper {

namespace {

constexpr std::string_view NEWEST_FORMAT = "20260206"; // KiCad 10.0.9
constexpr std::string_view OLDEST_FORMAT = "20171130"; // KiCad 5
constexpr std::string_view EXACT_AREAS = "20250210";   // From here the edge of an area is in its outline.
constexpr float PI = 3.14159265f;
// An arc is never further from the truth than this, and has no more lines in a circle.
struct Smooth {
    float off;
    int most;
};
constexpr Smooth DRAWN{ 0.004f, 72 };
constexpr Smooth MEASURED{ 0.0004f, 1024 }; // For copper and the edge.
constexpr float FAR_AWAY = 2000;     // Millimetres; KiCad itself stops at about this.
constexpr size_t MAX_STROKES = 2000000;
constexpr size_t MAX_POINTS = 4000000;
constexpr float JOIN = 0.02f;        // Two ends of the edge this close are one corner.
constexpr size_t MAX_TEXT = 400;
constexpr size_t MAX_LETTERS = 400000;  // On the whole board.
constexpr size_t MAX_LAYERS = 200;      // KiCad itself has about 100.
constexpr float SQUARE = 4;             // Millimetres, for finding tracks near a hole.
constexpr size_t MAX_SQUARES = 1000000; // Of all tracks together.
constexpr size_t MAX_LOOKS = 200000000; // Work for one file that is made to be difficult.

// Turns to the left as seen on the screen, where y goes down.
struct Turn {
    Point at;
    float cos = 1, sin = 0;

    Turn() = default;
    Turn( Point place, float degrees ) : at( place ) {
        // Quarter turns stay exact.
        const float quarters = degrees / 90;
        if ( std::fabs( quarters - std::round( quarters ) ) < 1e-5f ) {
            const int q = ( int( std::lround( quarters ) ) % 4 + 4 ) % 4;
            cos = q == 0 ? 1.0f : q == 2 ? -1.0f : 0.0f;
            sin = q == 1 ? 1.0f : q == 3 ? -1.0f : 0.0f;
            return;
        }
        cos = std::cos( degrees * PI / 180 );
        sin = std::sin( degrees * PI / 180 );
    }
    Point operator()( Point p ) const { return { at.x + p.x * cos + p.y * sin, at.y - p.x * sin + p.y * cos }; }
};

Point point( Node n ) { return { n.value( 1 ), n.value( 2 ) }; }
float distance( Point a, Point b ) { return std::hypot( a.x - b.x, a.y - b.y ); }

bool far( Point p ) { return !( std::fabs( p.x ) < FAR_AWAY && std::fabs( p.y ) < FAR_AWAY ); }

// From the edge of a line; below zero is in it.
float away( const Stroke& s, Point p ) {
    const float dx = s.b.x - s.a.x, dy = s.b.y - s.a.y, length = dx * dx + dy * dy;
    const float t = length > 0 ? std::clamp( ( ( p.x - s.a.x ) * dx + ( p.y - s.a.y ) * dy ) / length, 0.0f, 1.0f ) : 0;
    return distance( { s.a.x + t * dx, s.a.y + t * dy }, p ) - s.width / 2;
}


int steps( float radius, float sweep, const Smooth& smooth ) {
    if ( !( radius > smooth.off ) ) return 2;
    const float step = 2 * std::acos( 1 - smooth.off / radius );
    return std::clamp( int( std::ceil( std::fabs( sweep ) / step ) ), 2, std::max( 2, int( std::ceil( float( smooth.most ) * std::fabs( sweep ) / ( 2 * PI ) ) ) ) );
}

void circle( Point center, float radius, std::vector<Point>& out, const Smooth& smooth ) {
    const int n = std::max( 8, steps( radius, 2 * PI, smooth ) );
    for ( int i = 0; i <= n; ++i ) out.push_back( { center.x + radius * std::cos( 2 * PI * float( i ) / float( n ) ), center.y + radius * std::sin( 2 * PI * float( i ) / float( n ) ) } );
}

void sweep( Point center, Point start, float angle, std::vector<Point>& out, const Smooth& smooth ) {
    const float radius = distance( center, start ), from = std::atan2( start.y - center.y, start.x - center.x );
    const int n = steps( radius, angle, smooth );
    for ( int i = 0; i <= n; ++i ) {
        const float a = from + angle * float( i ) / float( n );
        out.push_back( { center.x + radius * std::cos( a ), center.y + radius * std::sin( a ) } );
    }
}

// An arc from (a) through (b) to (c).
void arc( Point a, Point b, Point c, std::vector<Point>& out, const Smooth& smooth ) {
    const double ax = b.x - a.x, ay = b.y - a.y, bx = c.x - a.x, by = c.y - a.y;
    const double d = 2 * ( ax * by - ay * bx );
    const double reach = std::max( std::hypot( ax, ay ), std::hypot( bx, by ) );
    if ( std::fabs( d ) < 1e-9 * reach * reach + 1e-12 ) {
        out.insert( out.end(), { a, b, c } );
        return;
    }
    const double u = ax * ax + ay * ay, v = bx * bx + by * by;
    const Point center{ float( a.x + ( by * u - ay * v ) / d ), float( a.y + ( ax * v - bx * u ) / d ) };
    if ( distance( center, a ) > 50 * float( reach ) ) { // As good as straight.
        out.insert( out.end(), { a, b, c } );
        return;
    }
    const auto angle = [&]( Point p ) { return std::atan2( p.y - center.y, p.x - center.x ); };
    const auto positive = []( float x ) { return x < 0 ? x + 2 * PI : x; };
    const float to = positive( angle( c ) - angle( a ) ), middle = positive( angle( b ) - angle( a ) );
    sweep( center, a, middle <= to ? to : to - 2 * PI, out, smooth );
    out.back() = c;
}

void curve( const std::array<Point, 4>& p, std::vector<Point>& out ) {
    constexpr int N = 32;
    for ( int i = 0; i <= N; ++i ) {
        const float t = float( i ) / N, u = 1 - t;
        const float k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t;
        out.push_back( { k0 * p[0].x + k1 * p[1].x + k2 * p[2].x + k3 * p[3].x, k0 * p[0].y + k1 * p[1].y + k2 * p[2].y + k3 * p[3].y } );
    }
}

// The corners of (pts ...), which can also hold arcs.
std::vector<Point> corners( Node pts, const Smooth& smooth = DRAWN ) {
    std::vector<Point> result;
    for ( Node n = pts.first(); n; n = n.next() ) {
        if ( n.name() == "xy" ) result.push_back( point( n ) );
        else if ( n.name() == "arc" ) arc( point( n.find( "start" ) ), point( n.find( "mid" ) ), point( n.find( "end" ) ), result, smooth );
    }
    return result;
}

bool starts( std::string_view text, std::string_view begin ) { return text.substr( 0, begin.size() ) == begin; }
bool ends( std::string_view text, std::string_view end ) { return text.size() >= end.size() && text.substr( text.size() - end.size() ) == end; }

LayerKind kind_of( std::string_view name ) {
    if ( ends( name, ".Cu" ) ) return LayerKind::Copper;
    if ( ends( name, ".SilkS" ) ) return LayerKind::Silk;
    if ( ends( name, ".CrtYd" ) ) return LayerKind::Courtyard;
    if ( ends( name, ".Fab" ) ) return LayerKind::Fab;
    return name == "Edge.Cuts" ? LayerKind::Edge : LayerKind::Other;
}

// The parts of the solder mask and paste would need the rules of the factory.
bool left_out( std::string_view name ) { return ends( name, ".Mask" ) || ends( name, ".Paste" ); }

} // namespace


class Board::Reader {
public:
    explicit Reader( Board& out ) : out_( out ) {}
    void read( Node root );

private:
    // Where a shape goes: a layer, or the copper on all layers.
    struct Target {
        BoardLayer* layer = nullptr;
        int number = -1;
    };

    void read_layers( Node list );
    void footprint( Node item );
    void pad( Node item, const Turn& turn );
    void pad_shape( Node shape, Node options, Point size, Target target, const Turn& turn, Pad& pad );
    bool graphic( Node item, std::string_view name, const Turn& turn );
    void draw( std::string_view kind, Node item, const Turn& turn, Target target, float width, bool filled, int net, Pad* pad = nullptr );
    void text( Node item, std::string_view value, const Turn& turn );
    void text_box( Node item, const Turn& turn );
    void dimension( Node item );
    void zone( Node item );
    void via( Node item );
    void find_outline();

    Target target( std::string_view layer );
    std::vector<int> copper_of( Node layers, bool through = false ) const;
    std::vector<int> without_unused( Node item, std::vector<int> layers, Point at, float radius );
    void find_tracks();
    void lock_groups();
    int net( Node item );
    std::string resolve( std::string_view value ) const;
    void missing( const std::string& what ) { ++out_.not_shown[what]; }

    size_t add( Target target, Stroke stroke );
    size_t add( Target target, const std::vector<Point>& outline, int net, bool zone );
    void path( Target target, const std::vector<Point>& points, float width, int net, Pad* pad = nullptr );

    Board& out_;
    int part_ = NO_OWNER;
    size_t source_ = 0; // Of the item that is being read.
    float clearance_ = 0;
    bool old_areas_ = false;
    Node root_;
    bool tracks_found_ = false;
    std::vector<Stroke> tracks_;
    std::map<std::array<int, 3>, std::vector<size_t>> squares_; // The tracks on a layer in one square.
    size_t looks_ = 0;
    size_t strokes_ = 0;
    size_t letters_ = 0;
    Box courtyard_, body_;
    std::map<std::string, int, std::less<>> net_names_;
    std::map<std::string, int, std::less<>> net_numbers_;
    std::map<std::string, std::string, std::less<>> fields_; // Of the current part.
    std::map<std::string, std::string, std::less<>> names_;  // Of the board.
};


int Board::layer( std::string_view name ) const {
    for ( size_t i = 0; i < layers.size(); ++i )
        if ( layers[i].name == name || layers[i].written == name ) return int( i );
    return -1;
}

void Board::Reader::read_layers( Node list ) {
    for ( Node n = list.first(); n; n = n.next() ) {
        if ( !n.list() ) continue;
        // (0 "F.Cu" signal "Top"): the number is the name of the list.
        const std::string written( n.word( 1 ) );
        std::string name = written;
        // KiCad 5 has the name of the user there instead; the number tells which
        // copper it is.
        const auto type = n.word( 2 );
        if ( kind_of( name ) == LayerKind::Other && ( type == "signal" || type == "power" || type == "mixed" || type == "jumper" ) ) {
            const float number = n.value( 0 );
            if ( number == 0 ) name = "F.Cu";
            else if ( number == 31 ) name = "B.Cu";
            else if ( number > 0 && number < 31 ) name = "In" + std::to_string( int( number ) ) + ".Cu";
        }
        if ( name.empty() || left_out( name ) || out_.layer( name ) >= 0 ) continue;
        if ( out_.layers.size() >= MAX_LAYERS ) {
            missing( "layers beyond the limit" );
            return;
        }
        BoardLayer layer;
        layer.name = name;
        layer.written = written;
        layer.title = n.word( 3 ).empty() ? printable( unescape( written ), out_.lost_letters ) : printable( unescape( n.word( 3 ) ), out_.lost_letters );
        // These say what a layer is for better than its own name does.
        if ( name == "F.Cu" && layer.title == name ) layer.title = "F.Cu (front)";
        if ( name == "B.Cu" && layer.title == name ) layer.title = "B.Cu (back)";
        layer.kind = kind_of( name );
        layer.back = starts( name, "B." );
        out_.copper += layer.kind == LayerKind::Copper;
        out_.layers.push_back( std::move( layer ) );
    }
}

Board::Reader::Target Board::Reader::target( std::string_view layer ) {
    const int number = out_.layer( layer );
    if ( number >= 0 ) return { &out_.layers[size_t( number )], number };
    if ( left_out( layer ) ) missing( "solder mask and paste" );
    return {};
}

std::vector<int> Board::Reader::copper_of( Node layers, bool through ) const {
    std::vector<int> result;
    for ( size_t i = 0; i < out_.layers.size(); ++i ) {
        const auto& layer = out_.layers[i];
        if ( layer.kind != LayerKind::Copper ) continue;
        for ( Node n = layers.at( 1 ); n; n = n.next() ) {
            const auto word = n.text();
            if ( word == layer.name || word == layer.written || word == "*.Cu" || ( word == "F&B.Cu" && ( layer.name == "F.Cu" || layer.name == "B.Cu" ) ) ) {
                result.push_back( int( i ) );
                break;
            }
        }
    }
    // A plated hole with copper on both sides also has it inside.
    const auto has = [&]( const char* name ) { return std::any_of( result.begin(), result.end(), [&]( int i ) { return out_.layers[size_t( i )].name == name; } ); };
    if ( through && has( "F.Cu" ) && has( "B.Cu" ) ) {
        result.clear();
        for ( size_t i = 0; i < out_.layers.size(); ++i )
            if ( out_.layers[i].kind == LayerKind::Copper ) result.push_back( int( i ) );
    }
    return result;
}

// A hole can go without copper on the layers where nothing connects to it.
std::vector<int> Board::Reader::without_unused( Node item, std::vector<int> layers, Point at, float radius ) {
    const auto on = [&]( const char* name ) {
        const Node n = item.find( name );
        return n && n.word( 1 ) != "no";
    };
    if ( !on( "remove_unused_layers" ) || layers.empty() ) return layers;
    if ( !tracks_found_ ) find_tracks();
    if ( looks_ > MAX_LOOKS ) return layers;
    const bool ends = on( "keep_end_layers" );
    const Node zones = item.find( "zone_layer_connections" );
    const int first = layers.front(), last = layers.back();
    const auto unused = [&]( int layer ) {
        if ( ends && ( layer == first || layer == last ) ) return false;
        for ( Node n = zones.at( 1 ); n; n = n.next() )
            if ( n.text() == out_.layers[size_t( layer )].name || n.text() == out_.layers[size_t( layer )].written ) return false;
        const int x = int( std::floor( at.x / SQUARE ) ), y = int( std::floor( at.y / SQUARE ) );
        for ( int dx = -1; dx <= 1; ++dx )
            for ( int dy = -1; dy <= 1; ++dy ) {
                const auto found = squares_.find( { layer, x + dx, y + dy } );
                if ( found == squares_.end() ) continue;
                looks_ += found->second.size();
                if ( looks_ > MAX_LOOKS ) return false;
                // A track that only passes the side does not count.
                for ( const size_t t : found->second )
                    if ( away( tracks_[t], at ) + tracks_[t].width / 2 <= radius / 2 ) return false;
            }
        return true;
    };
    layers.erase( std::remove_if( layers.begin(), layers.end(), unused ), layers.end() );
    if ( looks_ > MAX_LOOKS ) missing( "the check for unused rings" );
    return layers;
}

void Board::Reader::find_tracks() {
    tracks_found_ = true;
    size_t squares = 0;
    for ( Node n = root_.first(); n; n = n.next() ) {
        if ( n.name() != "segment" && n.name() != "arc" ) continue;
        const int layer = out_.layer( n.find( "layer" ).word( 1 ) );
        std::vector<Point> p{ point( n.find( "start" ) ), point( n.find( "end" ) ) };
        if ( n.name() == "arc" ) p.insert( p.begin() + 1, point( n.find( "mid" ) ) );
        for ( size_t i = 1; i < p.size(); ++i ) {
            const Stroke track{ p[i - 1], p[i], n.find( "width" ).value( 1 ), NO_NET, NO_OWNER };
            if ( far( track.a ) || far( track.b ) ) continue;
            // The squares on its way. One that is only cut at a corner can be missed,
            // but the search also looks in the squares around.
            const int steps = int( distance( track.a, track.b ) / ( SQUARE / 2 ) ) + 1;
            std::array<int, 3> before{ -1, 0, 0 };
            for ( int s = 0; s <= steps; ++s ) {
                const float t = float( s ) / float( steps );
                const std::array<int, 3> square{ layer, int( std::floor( ( track.a.x + t * ( track.b.x - track.a.x ) ) / SQUARE ) ), int( std::floor( ( track.a.y + t * ( track.b.y - track.a.y ) ) / SQUARE ) ) };
                if ( s && square == before ) continue;
                before = square;
                if ( ++squares > MAX_SQUARES ) {
                    looks_ = MAX_LOOKS + 1;
                    return missing( "the check for unused rings" );
                }
                squares_[square].push_back( tracks_.size() );
            }
            tracks_.push_back( track );
        }
    }
}

// KiCad 10 writes the name of a net, older ones its number.
int Board::Reader::net( Node item ) {
    const Node n = item.find( "net" );
    if ( !n ) return NO_NET;
    const Node first = n.at( 1 );
    const auto known = [&]( std::string_view name ) {
        if ( name.empty() ) return NO_NET;
        const auto found = net_names_.find( name );
        if ( found != net_names_.end() ) return found->second;
        out_.nets.push_back( printable( unescape( name ), out_.lost_letters ) );
        out_.net_names.emplace_back( name );
        return net_names_[std::string( name )] = int( out_.nets.size() ) - 1;
    };
    if ( first.next() ) return known( first.next().text() );
    if ( first.quoted() ) return known( first.text() );
    const auto found = net_numbers_.find( first.text() );
    return found == net_numbers_.end() ? NO_NET : found->second;
}

std::string Board::Reader::resolve( std::string_view value ) const {
    std::string result;
    while ( !value.empty() ) {
        const size_t at = value.find( "${" ), end = at == value.npos ? at : value.find( '}', at );
        if ( end == value.npos ) break;
        std::string name( value.substr( at + 2, end - at - 2 ) );
        result += value.substr( 0, at );
        const auto field = fields_.find( name );
        std::transform( name.begin(), name.end(), name.begin(), []( unsigned char c ) { return char( std::toupper( c ) ); } );
        const auto same = std::find_if( fields_.begin(), fields_.end(), [&]( const auto& f ) {
            return f.first.size() == name.size() && std::equal( name.begin(), name.end(), f.first.begin(), []( char a, char b ) { return a == std::toupper( uint8_t( b ) ); } );
        } );
        const auto known = names_.find( name );
        if ( field != fields_.end() ) result += field->second;
        else if ( same != fields_.end() ) result += same->second;
        else if ( known != names_.end() ) result += known->second;
        else result += value.substr( at, end - at + 1 );
        value.remove_prefix( end + 1 );
    }
    result += value;
    if ( result.size() > MAX_TEXT ) result.resize( MAX_TEXT );
    return result;
}


size_t Board::Reader::add( Target target, Stroke stroke ) {
    if ( !target.layer ) return size_t( -1 );
    if ( far( stroke.a ) || far( stroke.b ) || !( stroke.width >= 0 && stroke.width < FAR_AWAY ) ) return missing( "items far away" ), size_t( -1 );
    if ( ++strokes_ > MAX_STROKES ) return missing( "lines beyond the limit" ), size_t( -1 );
    stroke.part = part_;
    stroke.source = source_;
    target.layer->strokes.push_back( stroke );
    Box box;
    box.add( stroke.a );
    box.add( stroke.b );
    box = box.grown( stroke.width / 2 );
    out_.extent.add( box );
    if ( part_ != NO_OWNER ) ( target.layer->kind == LayerKind::Courtyard ? courtyard_ : body_ ).add( box );
    return target.layer->strokes.size() - 1;
}

size_t Board::Reader::add( Target target, const std::vector<Point>& outline, int net, bool zone ) {
    if ( !target.layer || outline.size() < 3 ) return size_t( -1 );
    if ( out_.points.size() + outline.size() > MAX_POINTS ) return missing( "areas beyond the limit" ), size_t( -1 );
    Fill fill;
    fill.begin = out_.points.size();
    fill.count = outline.size();
    fill.net = net;
    fill.part = part_;
    fill.zone = zone;
    fill.clearance = zone ? clearance_ : 0;
    fill.source = source_;
    for ( const auto& p : outline ) {
        if ( far( p ) ) return missing( "items far away" ), size_t( -1 );
        fill.box.add( p );
    }
    out_.points.insert( out_.points.end(), outline.begin(), outline.end() );
    target.layer->fills.push_back( fill );
    out_.extent.add( fill.box );
    if ( part_ != NO_OWNER ) ( target.layer->kind == LayerKind::Courtyard ? courtyard_ : body_ ).add( fill.box );
    return target.layer->fills.size() - 1;
}

void Board::Reader::path( Target target, const std::vector<Point>& points, float width, int net, Pad* pad ) {
    for ( size_t i = 1; i < points.size(); ++i ) {
        const size_t at = add( target, { points[i - 1], points[i], width, net, NO_OWNER } );
        if ( pad && at != size_t( -1 ) ) pad->strokes.push_back( { target.number, at } );
    }
}


// One line, circle or other figure. (kind) is its name without gr_ or fp_.
void Board::Reader::draw( std::string_view kind, Node item, const Turn& turn, Target target, float width, bool filled, int net, Pad* pad ) {
    std::vector<Point> p;
    bool closed = true;
    const Point start = point( item.find( "start" ) ), end = point( item.find( "end" ) );
    const auto& smooth = target.layer && ( target.layer == &out_.through || target.layer->kind == LayerKind::Copper || target.layer->kind == LayerKind::Edge ) ? MEASURED : DRAWN;

    if ( kind == "line" ) {
        p = { start, end };
        closed = false;
    } else if ( kind == "rect" ) {
        const float radius = std::min( { item.find( "radius" ).value( 1 ), std::fabs( end.x - start.x ) / 2, std::fabs( end.y - start.y ) / 2 } );
        if ( radius > 0 ) {
            const Point a{ std::min( start.x, end.x ), std::min( start.y, end.y ) }, b{ std::max( start.x, end.x ), std::max( start.y, end.y ) };
            sweep( { a.x + radius, a.y + radius }, { a.x, a.y + radius }, PI / 2, p, smooth );
            sweep( { b.x - radius, a.y + radius }, { b.x - radius, a.y }, PI / 2, p, smooth );
            sweep( { b.x - radius, b.y - radius }, { b.x, b.y - radius }, PI / 2, p, smooth );
            sweep( { a.x + radius, b.y - radius }, { a.x + radius, b.y }, PI / 2, p, smooth );
            p.push_back( p.front() );
        } else p = { start, { end.x, start.y }, end, { start.x, end.y }, start };
    } else if ( kind == "circle" ) {
        const Point center = point( item.find( "center" ) );
        const float radius = distance( center, end );
        if ( filled ) {
            // A dot is smoother than an area with corners.
            const size_t at = add( target, { turn( center ), turn( center ), 2 * radius + std::max( width, 0.0f ), net, NO_OWNER } );
            if ( pad && at != size_t( -1 ) ) pad->strokes.push_back( { target.number, at } );
            return;
        }
        circle( center, radius, p, smooth );
    } else if ( kind == "arc" ) {
        closed = false;
        if ( item.find( "mid" ) ) arc( start, point( item.find( "mid" ) ), end, p, smooth );
        else sweep( start, end, item.find( "angle" ).value( 1 ) * PI / 180, p, smooth ); // KiCad 5: the centre and one end.
    } else if ( kind == "poly" ) {
        p = corners( item.find( "pts" ), smooth );
        if ( !p.empty() ) p.push_back( p.front() );
    } else if ( kind == "curve" ) {
        const auto c = corners( item.find( "pts" ) );
        if ( c.size() == 4 ) curve( { c[0], c[1], c[2], c[3] }, p );
        closed = false;
    }

    for ( auto& q : p ) q = turn( q );
    if ( filled && closed ) {
        const size_t at = add( target, p, net, false );
        if ( pad && at != size_t( -1 ) ) pad->fills.push_back( { target.number, at } );
    }
    // A filled figure without a width has no line around it.
    if ( width > 0 || !filled ) path( target, p, std::max( width, 0.0f ), net, pad );
}

bool Board::Reader::graphic( Node item, std::string_view name, const Turn& turn ) {
    const auto kind = name.substr( 3 );
    if ( kind != "line" && kind != "rect" && kind != "circle" && kind != "arc" && kind != "poly" && kind != "curve" ) return false;

    const Node stroke = item.find( "stroke" ), fill = item.find( "fill" );
    const float width = stroke ? stroke.find( "width" ).value( 1 ) : item.find( "width" ).value( 1 );
    const auto style = fill.word( 1 );
    const bool filled = fill ? style == "yes" || style == "solid" : kind == "poly";
    if ( ends( style, "hatch" ) ) missing( "the pattern in hatched areas" );
    if ( const auto dashes = stroke.find( "type" ).word( 1 ); starts( dashes, "dash" ) || dashes == "dot" ) missing( "the gaps in dashed lines" );
    const auto put = [&]( std::string_view layer ) { draw( kind, item, turn, target( layer ), width, filled, net( item ) ); };
    if ( const Node layer = item.find( "layer" ) ) put( layer.word( 1 ) );
    else
        for ( Node n = item.find( "layers" ).at( 1 ); n; n = n.next() ) put( n.text() ); // Copper and its mask.
    return true;
}


// The figure of a pad on one layer. (shape) is the pad or a part of its stack.
void Board::Reader::pad_shape( Node shape, Node options, Point size, Target target, const Turn& turn, Pad& pad ) {
    // A pad has its shape as the third word, a stack as a list.
    auto kind = shape.find( "shape" ) ? shape.find( "shape" ).word( 1 ) : shape.word( 3 );
    const Point half{ size.x / 2, size.y / 2 };
    const auto dot = [&]( Point a, Point b, float width ) {
        const size_t at = add( target, { turn( a ), turn( b ), width, pad.net, NO_OWNER } );
        if ( at != size_t( -1 ) ) pad.strokes.push_back( { target.number, at } );
    };
    const auto area = [&]( std::vector<Point> p ) {
        for ( auto& q : p ) q = turn( q );
        const size_t at = add( target, p, pad.net, false );
        if ( at != size_t( -1 ) ) pad.fills.push_back( { target.number, at } );
    };

    if ( kind == "custom" ) {
        const Node figures = shape.find( "primitives" );
        for ( Node n = figures.first(); n; n = n.next() ) {
            if ( !starts( n.name(), "gr_" ) ) continue;
            const auto what = n.name().substr( 3 );
            const auto fill = n.find( "fill" ).word( 1 );
            draw( what, n, turn, target, n.find( "width" ).value( 1 ), n.find( "fill" ) ? fill == "yes" || fill == "solid" : what == "poly", pad.net, &pad );
        }
        kind = options.find( "anchor" ).word( 1 ) == "circle" ? "circle" : "rect";
    }

    if ( kind == "circle" ) {
        dot( {}, {}, size.x );
    } else if ( kind == "oval" ) {
        const float width = std::min( size.x, size.y );
        const Point end{ half.x - width / 2, half.y - width / 2 };
        dot( { -end.x, -end.y }, end, width );
    } else if ( kind == "trapezoid" ) {
        const Node delta = shape.find( "rect_delta" );
        const float dy = delta.value( 1 ) / 2, dx = delta.value( 2 ) / 2; // Height first.
        area( { { -half.x - dx, half.y + dy }, { half.x + dx, half.y - dy }, { half.x - dx, -half.y + dy }, { -half.x + dx, -half.y - dy } } );
    } else if ( const float ratio = std::min( 0.5f, shape.find( "roundrect_rratio" ).value( 1 ) ); kind == "roundrect" && ratio > 0 && !( shape.find( "chamfer_ratio" ).value( 1 ) > 0 ) ) {
        // Four thick lines around an area are truly round.
        const float radius = ratio * std::min( size.x, size.y );
        const Point in{ half.x - radius, half.y - radius };
        if ( in.x > 0 && in.y > 0 ) area( { { -in.x, -in.y }, { in.x, -in.y }, in, { -in.x, in.y } } );
        dot( { -in.x, -in.y }, { in.x, -in.y }, 2 * radius );
        dot( { in.x, -in.y }, in, 2 * radius );
        dot( in, { -in.x, in.y }, 2 * radius );
        dot( { -in.x, in.y }, { -in.x, -in.y }, 2 * radius );
    } else if ( kind == "roundrect" ) {
        const float least = std::min( size.x, size.y );
        const float radius = std::min( 0.5f, shape.find( "roundrect_rratio" ).value( 1 ) ) * least;
        const float cut = std::min( 0.5f, shape.find( "chamfer_ratio" ).value( 1 ) ) * least;
        const Node chamfer = shape.find( "chamfer" );
        const auto cuts = [&]( std::string_view corner ) {
            for ( Node n = chamfer.at( 1 ); n; n = n.next() )
                if ( n.text() == corner ) return cut > 0;
            return false;
        };
        std::vector<Point> p;
        const auto corner = [&]( Point at, Point in, Point out, std::string_view name ) {
            // (in) and (out) point from the corner along the sides, in the order of drawing.
            if ( cuts( name ) ) {
                p.push_back( { at.x + in.x * cut, at.y + in.y * cut } );
                p.push_back( { at.x + out.x * cut, at.y + out.y * cut } );
            } else if ( radius > 0 ) {
                const Point center{ at.x + ( in.x + out.x ) * radius, at.y + ( in.y + out.y ) * radius };
                sweep( center, { at.x + in.x * radius, at.y + in.y * radius }, PI / 2, p, MEASURED );
            } else p.push_back( at );
        };
        corner( { -half.x, -half.y }, { 0, 1 }, { 1, 0 }, "top_left" );
        corner( { half.x, -half.y }, { -1, 0 }, { 0, 1 }, "top_right" );
        corner( { half.x, half.y }, { 0, -1 }, { -1, 0 }, "bottom_right" );
        corner( { -half.x, half.y }, { 1, 0 }, { 0, -1 }, "bottom_left" );
        area( std::move( p ) );
    } else {
        area( { { -half.x, -half.y }, { half.x, -half.y }, { half.x, half.y }, { -half.x, half.y } } );
    }
}

void Board::Reader::pad( Node item, const Turn& turn ) {
    const auto type = item.word( 2 );
    const Node at = item.find( "at" ), drill = item.find( "drill" );
    Pad pad;
    pad.number = printable( unescape( item.word( 1 ) ), out_.lost_letters );
    pad.function = printable( unescape( item.find( "pinfunction" ).word( 1 ) ), out_.lost_letters );
    pad.part = part_;
    pad.net = net( item );
    pad.source = source_ = item.position();
    if ( const Node own = item.find( "clearance" ); own && own.value( 1 ) > 0 ) pad.clearance = own.value( 1 );
    pad.at = turn( point( at ) );

    // The angle in the file already has that of the part in it.
    const Turn place( pad.at, at.value( 3 ) );
    const auto copper = without_unused( item, copper_of( item.find( "layers" ), type == "thru_hole" ), pad.at, std::min( point( item.find( "size" ) ).x, point( item.find( "size" ) ).y ) / 2 );
    const Node offset = drill.find( "offset" ), stack = item.find( "padstack" );
    const auto shape_turn = [&]( Node from ) {
        Turn result = place;
        if ( from ) result.at = place( point( from ) );
        return result;
    };

    const bool oval = drill.word( 1 ) == "oval";
    const Point hole{ drill.value( oval ? 2 : 1 ), oval ? ( drill.at( 3 ).list() || !drill.at( 3 ) ? drill.value( 2 ) : drill.value( 3 ) ) : drill.value( 1 ) };
    const bool plated = type != "np_thru_hole";
    const Point size = point( item.find( "size" ) );
    const bool castellated = item.find( "property" ).word( 1 ) == "pad_prop_castellated";
    pad.at_edge = castellated || type == "connect";
    pad.through = ( type == "thru_hole" || !plated ) && hole.x > 0;
    if ( castellated ) pad.cut = pad.through ? std::min( hole.x, hole.y ) / 2 : 0;

    if ( pad.through && !stack ) {
        // The copper around a hole for a screw can be no wider than the hole.
        if ( !copper.empty() && ( plated || size.x > hole.x || size.y > hole.y ) ) {
            if ( int( copper.size() ) == out_.copper ) pad_shape( item, item.find( "options" ), size, { &out_.through, -1 }, shape_turn( offset ), pad );
            else for ( const int layer : copper ) pad_shape( item, item.find( "options" ), size, { &out_.layers[size_t( layer )], layer }, shape_turn( offset ), pad );
        }
    } else {
        for ( const int layer : copper ) {
            // A stack has its own figure for the back and the inside.
            Node own;
            for ( Node n = stack.first(); n; n = n.next() )
                if ( n.name() == "layer" && ( n.word( 1 ) == out_.layers[size_t( layer )].name || ( n.word( 1 ) == "Inner" && starts( out_.layers[size_t( layer )].name, "In" ) ) ) ) own = n;
            if ( own ) pad_shape( own, own.find( "options" ) ? own.find( "options" ) : item.find( "options" ), own.find( "size" ) ? point( own.find( "size" ) ) : size, { &out_.layers[size_t( layer )], layer }, shape_turn( own.find( "offset" ) ), pad );
            else pad_shape( item, item.find( "options" ), size, { &out_.layers[size_t( layer )], layer }, shape_turn( offset ), pad );
        }
    }

    if ( pad.through ) {
        const float width = std::min( hole.x, hole.y );
        const Point end{ ( hole.x - width ) / 2, ( hole.y - width ) / 2 };
        out_.holes.push_back( { { place( { -end.x, -end.y } ), place( end ), width, pad.net, part_, source_ }, plated, false, source_ } );
        Box box;
        box.add( pad.at );
        body_.add( box.grown( width / 2 ) );
    }
    if ( !pad.number.empty() || !copper.empty() ) out_.pads.push_back( std::move( pad ) );
}


void Board::Reader::text( Node item, std::string_view value, const Turn& turn ) {
    const Node at = item.find( "at" ), effects = item.find( "effects" ), font = effects.find( "font" ), justify = effects.find( "justify" );
    const Node layer = item.find( "layer" );
    if ( item.flag( "hide" ) || effects.flag( "hide" ) ) return;
    const auto place = target( layer.word( 1 ) );
    if ( !place.layer ) return;
    if ( layer.flag( "knockout" ) ) missing( "the block around cut-out letters" );

    // Text in another font brings its own outlines.
    if ( const Node cache = item.find( "render_cache" ) ) {
        for ( Node n = cache.first(); n; n = n.next() )
            if ( n.name() == "polygon" ) add( place, corners( n.find( "pts" ) ), NO_NET, false );
        return;
    }

    std::vector<std::string> rows( 1 );
    const auto letters = printable( unescape( resolve( value ) ), out_.lost_letters );
    if ( ( letters_ += letters.size() ) > MAX_LETTERS ) return missing( "text beyond the limit" );
    for ( const char c : letters ) {
        if ( c == '\n' ) rows.emplace_back();
        else rows.back() += c;
    }
    if ( rows.size() > 1 && rows.back().empty() ) rows.pop_back();

    BoardText text;
    text.height = font.find( "size" ).value( 1 );
    text.thickness = font.find( "thickness" ).value( 1 );
    text.mirrored = justify.flag( "mirror" );
    text.part = part_;
    if ( !( text.height > 0 && text.height < FAR_AWAY ) ) return;
    const float stretch = font.find( "size" ).value( 2 ) / text.height;

    // The text of a part stays readable from below or from the right.
    float angle = at.value( 3 );
    if ( part_ != NO_OWNER && !item.flag( "unlocked" ) && !at.flag( "unlocked" ) ) {
        angle = std::fmod( std::fmod( angle, 360.0f ) + 360, 360.0f );
        if ( angle > 90 && angle <= 270 ) angle -= 180;
    }
    text.angle = angle * PI / 180;

    const Turn place_of( turn( point( at ) ), angle );
    const bool left = justify.flag( "left" ), right = justify.flag( "right" ), top = justify.flag( "top" ), bottom = justify.flag( "bottom" );
    constexpr float AS_WIDE_AS_KICAD = 1.35f; // The letters of KiCad are wider than those of the system.
    constexpr float ROW = 1.62f; // Between two lines, for one height.
    const float total = float( rows.size() - 1 ) * ROW * text.height;
    float y = top ? text.height / 2 : bottom ? -text.height / 2 - total : -total / 2;

    for ( auto& row : rows ) {
        text.width = text_width( row ) * AS_WIDE_AS_KICAD * text.height * std::clamp( stretch, 0.3f, 3.0f );
        const float side = left == right ? 0 : left ? text.width / 2 : -text.width / 2;
        text.at = place_of( { text.mirrored ? -side : side, y } );
        text.value = std::move( row );
        if ( !text.value.empty() && std::fabs( text.at.x ) < FAR_AWAY && std::fabs( text.at.y ) < FAR_AWAY ) {
            place.layer->texts.push_back( text );
            const float reach = std::hypot( text.width, text.height ) / 2;
            const Point half{ std::fabs( std::cos( text.angle ) ) * text.width / 2 + std::fabs( std::sin( text.angle ) ) * text.height / 2,
                std::fabs( std::sin( text.angle ) ) * text.width / 2 + std::fabs( std::cos( text.angle ) ) * text.height / 2 };
            Box box;
            box.add( Point{ text.at.x - half.x, text.at.y - half.y } );
            box.add( Point{ text.at.x + half.x, text.at.y + half.y } );
            if ( reach < FAR_AWAY ) out_.extent.add( box );
        }
        y += ROW * text.height;
    }
}

// A frame with text; the letters stand at its top left.
void Board::Reader::text_box( Node item, const Turn& turn ) {
    const auto place = target( item.find( "layer" ).word( 1 ) );
    auto edge = corners( item.find( "pts" ) );
    const Point a = point( item.find( "start" ) ), b = point( item.find( "end" ) );
    if ( edge.empty() ) edge = { a, { b.x, a.y }, b, { a.x, b.y } };
    edge.push_back( edge.front() );
    for ( auto& p : edge ) p = turn( p );
    if ( item.find( "border" ).word( 1 ) != "no" ) path( place, edge, std::max( 0.0f, item.find( "stroke" ).find( "width" ).value( 1 ) ), NO_NET );
    missing( "text in a frame" );
}

// A measured distance: two lines from the board and one with the size. Also in
// a part its places are those of the board.
void Board::Reader::dimension( Node item ) {
    if ( const Node label = item.find( "gr_text" ) ) {
        // Older files have a comma in the number, KiCad now shows a point.
        std::string value( label.word( 1 ) );
        for ( size_t i = 1; i + 1 < value.size(); ++i )
            if ( value[i] == ',' && std::isdigit( uint8_t( value[i - 1] ) ) && std::isdigit( uint8_t( value[i + 1] ) ) ) value[i] = '.';
        text( label, value, Turn() );
    }
    const auto place = target( item.find( "layer" ).word( 1 ) );
    const auto ends = corners( item.find( "pts" ) );
    const auto type = item.find( "type" ).word( 1 );
    const float width = item.find( "style" ).find( "thickness" ).value( 1 );
    if ( ends.size() < 2 ) return;
    const Point a = ends[0], b = ends[1];
    if ( type != "aligned" && type != "orthogonal" ) {
        path( place, { a, b }, width, NO_NET );
        return;
    }

    const float height = item.find( "height" ).value( 1 );
    Point a1, b1;
    if ( type == "aligned" ) {
        const float length = std::max( distance( a, b ), 1e-6f );
        const Point side{ -( b.y - a.y ) / length * height, ( b.x - a.x ) / length * height };
        a1 = { a.x + side.x, a.y + side.y };
        b1 = { b.x + side.x, b.y + side.y };
    } else if ( item.find( "orientation" ).value( 1 ) == 0 ) {
        a1 = { a.x, a.y + height };
        b1 = { b.x, a.y + height };
    } else {
        a1 = { a.x + height, a.y };
        b1 = { a.x + height, b.y };
    }
    path( place, { a, a1, b1, b }, width, NO_NET );
}


void Board::Reader::footprint( Node item ) {
    const Node at = item.find( "at" );
    const Turn turn( point( at ), at.value( 3 ) );
    Part part;
    part.library = printable( unescape( item.word( 1 ) ), out_.lost_letters );
    part.description = printable( unescape( item.find( "descr" ).word( 1 ) ), out_.lost_letters );
    part.at = turn.at;
    part.angle = at.value( 3 );
    part.back = starts( item.find( "layer" ).word( 1 ), "B." );
    const Node attributes = item.find( "attr" );
    for ( Node n = attributes.at( 1 ); n; n = n.next() ) {
        if ( n.text() == "smd" ) part.kind = "SMD";
        if ( n.text() == "through_hole" ) part.kind = "Through-hole";
        if ( n.text() == "dnp" ) part.dnp = true;
    }

    part.source = item.position();
    part.path = item.find( "path" ).word( 1 );
    part.locked = item.flag( "locked" );
    for ( Node group = item.find( "net_tie_pad_groups" ).at( 1 ); group; group = group.next() ) {
        part.ties.emplace_back( 1 );
        for ( const char c : group.text() )
            if ( c == ',' ) part.ties.back().emplace_back();
            else if ( c != ' ' ) part.ties.back().back() += c;
    }
    const float own = item.find( "clearance" ).value( 1 );

    part_ = int( out_.parts.size() );
    courtyard_ = body_ = {};
    fields_.clear();
    for ( Node n = item.first(); n; n = n.next() ) {
        if ( n.name() == "property" ) fields_[std::string( n.word( 1 ) )] = n.word( 2 );
        if ( n.name() == "fp_text" && ( n.word( 1 ) == "reference" || n.word( 1 ) == "value" ) ) fields_[n.word( 1 ) == "value" ? "Value" : "Reference"] = n.word( 2 );
    }
    part.reference = printable( unescape( fields_["Reference"] ), out_.lost_letters );
    part.value = printable( unescape( fields_["Value"] ), out_.lost_letters );
    out_.parts.push_back( part );

    const size_t before = out_.pads.size();
    for ( Node n = item.first(); n; n = n.next() ) {
        const auto name = n.name();
        source_ = n.position();
        if ( name == "zone" || name == "dimension" ) out_.parts.back().own_areas = true;
        if ( name == "pad" ) pad( n, turn );
        else if ( name == "fp_text" ) text( n, n.word( 2 ), turn );
        else if ( name == "property" ) {
            // Older files have fields without a place.
            if ( n.find( "at" ) && n.find( "layer" ) ) text( n, n.word( 2 ), turn );
        } else if ( name == "fp_text_box" ) text_box( n, turn );
        else if ( name == "zone" ) zone( n );
        else if ( name == "dimension" ) dimension( n );
        else if ( name == "image" ) missing( "pictures" );
        else if ( name == "table" ) missing( "tables" );
        else if ( starts( name, "fp_" ) && !graphic( n, name, turn ) ) missing( std::string( name ) );
    }

    auto& done = out_.parts.back();
    done.pads = int( out_.pads.size() - before );
    for ( size_t i = before; i < out_.pads.size() && own > 0; ++i )
        if ( out_.pads[i].clearance < 0 ) out_.pads[i].clearance = own;
    done.box = courtyard_.empty() ? body_ : courtyard_;
    part_ = NO_OWNER;
    fields_.clear();
}

void Board::Reader::zone( Node item ) {
    if ( const Node keepout = item.find( "keepout" ) ) {
        const auto no = [&]( const char* what ) { return keepout.find( what ).word( 1 ) == "not_allowed"; };
        const auto outline = corners( item.find( "polygon" ).find( "pts" ) );
        const auto layers = copper_of( item.find( "layers" ) ? item.find( "layers" ) : item.find( "layer" ) );
        const bool any = no( "tracks" ) || no( "vias" ) || no( "pads" ) || no( "footprints" );
        if ( any && outline.size() > 2 && !layers.empty() ) out_.barred.push_back( { outline, layers, no( "tracks" ), no( "vias" ), no( "pads" ), no( "footprints" ), part_, false, item.position() } );
        return missing( "keep-out areas" );
    }
    ++out_.areas;
    clearance_ = std::max( 0.0f, item.find( "connect_pads" ).find( "clearance" ).value( 1 ) );
    const int owner = part_;
    part_ = NO_OWNER; // Copper of the board, also when a part brings it.
    const int number = net( item );
    const Node old = item.find( "filled_areas_thickness" );
    const float edge = !old_areas_ || ( old && old.word( 1 ) == "no" ) ? 0 : item.find( "min_thickness" ).value( 1 );
    bool filled = false;

    for ( Node n = item.first(); n; n = n.next() ) {
        if ( n.name() != "filled_polygon" ) continue;
        filled = true;
        auto outline = corners( n.find( "pts" ) );
        const Node layer = n.find( "layer" ) ? n.find( "layer" ) : item.find( "layer" );
        const auto place = target( layer.word( 1 ) );
        add( place, outline, number, true );
        if ( edge > 0 && !outline.empty() ) {
            // Older files leave out the round edge of an area.
            outline.push_back( outline.front() );
            path( place, outline, edge, number );
        }
    }
    if ( !filled ) missing( "copper areas that are not filled" );
    part_ = owner;
}

static bool by_auto( Node item ) { return ( item.find( "uuid" ) ? item.find( "uuid" ) : item.find( "tstamp" ) ).word( 1 ).find( BY_AUTO ) == 13; }

void Board::Reader::via( Node item ) {
    const Point at = point( item.find( "at" ) );
    const int number = net( item );
    const float size = item.find( "size" ).value( 1 ), drill = item.find( "drill" ).value( 1 );
    auto layers = copper_of( item.find( "layers" ) );
    const Stroke dot{ at, at, size, number, NO_OWNER };
    if ( layers.empty() ) return;
    // The file only names the first and the last layer.
    const int first = layers.front(), last = layers.back();
    layers.clear();
    for ( int layer = first; layer <= last; ++layer ) layers.push_back( layer );
    out_.vias.push_back( { at, size, drill, first, last, number, item.flag( "locked" ), source_, by_auto( item ) } );
    layers = without_unused( item, std::move( layers ), at, size / 2 );
    const Node stack = item.find( "padstack" );
    if ( int( layers.size() ) == out_.copper && !stack ) add( { &out_.through, -1 }, dot );
    else
        // A blind via, or one with another size inside.
        for ( const int layer : layers ) {
            auto own = dot;
            for ( Node n = stack.first(); n; n = n.next() )
                if ( n.name() == "layer" && ( n.word( 1 ) == out_.layers[size_t( layer )].name || ( n.word( 1 ) == "Inner" && starts( out_.layers[size_t( layer )].name, "In" ) ) ) && n.find( "size" ) ) own.width = n.find( "size" ).value( 1 );
            add( { &out_.layers[size_t( layer )], layer }, own );
        }
    if ( drill > 0 ) out_.holes.push_back( { { at, at, drill, number, NO_OWNER, source_ }, true, true, source_ } );
}


// Joins the lines of the edge into closed outlines.
void Board::Reader::find_outline() {
    const int number = out_.layer( "Edge.Cuts" );
    if ( number < 0 ) return;
    const auto& edge = out_.layers[size_t( number )].strokes;
    for ( const auto& s : edge ) out_.size.add( s.a ), out_.size.add( s.b );

    using Key = std::pair<int, int>;
    const auto key = []( Point p ) { return Key{ int( std::floor( p.x / JOIN ) ), int( std::floor( p.y / JOIN ) ) }; };
    std::multimap<Key, size_t> ends;
    for ( size_t i = 0; i < edge.size(); ++i ) ends.insert( { key( edge[i].a ), i } ), ends.insert( { key( edge[i].b ), i } );
    std::vector<bool> used( edge.size() );
    size_t looks = 0;

    for ( size_t first = 0; first < edge.size(); ++first ) {
        if ( used[first] || distance( edge[first].a, edge[first].b ) == 0 ) continue;
        std::vector<Point> loop{ edge[first].a, edge[first].b };
        used[first] = true;
        while ( distance( loop.back(), loop.front() ) > JOIN ) {
            const Point at = loop.back();
            size_t next = edge.size();
            float nearest = JOIN;
            const Key k = key( at );
            for ( int dx = -1; dx <= 1; ++dx )
                for ( int dy = -1; dy <= 1; ++dy ) {
                    const Key place{ k.first + dx, k.second + dy };
                    for ( auto it = ends.lower_bound( place ); it != ends.end() && it->first == place && ( next == edge.size() || nearest > 0 ); ) {
                        if ( used[it->second] ) {
                            it = ends.erase( it );
                            continue;
                        }
                        const auto& s = edge[it->second];
                        const float away = std::min( distance( s.a, at ), distance( s.b, at ) );
                        if ( ++looks > MAX_LOOKS / 4 ) return missing( "the edge of the board" );
                        if ( away <= nearest ) nearest = away, next = it->second;
                        ++it;
                    }
                }
            if ( next == edge.size() ) break;
            used[next] = true;
            const auto& s = edge[next];
            loop.push_back( distance( s.a, at ) < distance( s.b, at ) ? s.b : s.a );
        }
        if ( loop.size() > 3 && distance( loop.back(), loop.front() ) <= JOIN ) out_.outline.push_back( std::move( loop ) );
    }
}

// What is in a locked group is locked, also in a group inside that one.
void Board::Reader::lock_groups() {
    std::set<std::string_view> locked;
    const auto name = []( Node n ) { return ( n.find( "uuid" ) ? n.find( "uuid" ) : n.find( "tstamp" ) ? n.find( "tstamp" ) : n.find( "id" ) ).word( 1 ); };
    for ( size_t before = 1, depth = 0; before != locked.size() && depth < 20; ++depth ) {
        before = locked.size();
        for ( Node n = root_.first(); n; n = n.next() )
            if ( n.name() == "group" && ( n.flag( "locked" ) || locked.count( name( n ) ) ) )
                for ( Node member = n.find( "members" ).at( 1 ); member; member = member.next() ) locked.insert( member.text() );
    }
    if ( locked.empty() ) return;
    std::set<size_t> sources;
    for ( Node n = root_.first(); n; n = n.next() )
        if ( n.list() && locked.count( name( n ) ) ) sources.insert( n.position() );
    for ( auto& p : out_.parts ) p.locked = p.locked || sources.count( p.source );
    for ( auto& t : out_.tracks ) t.locked = t.locked || sources.count( t.source );
    for ( auto& v : out_.vias ) v.locked = v.locked || sources.count( v.source );
}

void Board::Reader::read( Node root ) {
    root_ = root;
    old_areas_ = root.find( "version" ).word( 1 ) < EXACT_AREAS;
    out_.nets.push_back( "" );
    out_.net_names.push_back( "" );
    out_.thickness = root.find( "general" ).find( "thickness" ).value( 1 );
    const Node title = root.find( "title_block" );
    const auto word = [&]( const char* name ) { return printable( unescape( title.find( name ).word( 1 ) ), out_.lost_letters ); };
    out_.title = word( "title" );
    out_.revision = word( "rev" );
    out_.date = word( "date" );
    out_.company = word( "company" );
    names_ = { { "TITLE", out_.title }, { "REVISION", out_.revision }, { "ISSUE_DATE", out_.date }, { "COMPANY", out_.company } };
    for ( Node n = root.first(); n; n = n.next() )
        if ( n.name() == "property" ) names_[std::string( n.word( 1 ) )] = n.word( 2 );

    read_layers( root.find( "layers" ) );
    for ( Node n = root.first(); n; n = n.next() ) {
        const auto name = n.name();
        source_ = n.list() ? n.position() : 0;
        if ( name == "net" ) {
            // (net 5 "GND") at the top gives the number its name.
            if ( n.word( 2 ).empty() ) continue;
            out_.nets.push_back( printable( unescape( n.word( 2 ) ), out_.lost_letters ) );
            out_.net_names.emplace_back( n.word( 2 ) );
            net_names_[std::string( n.word( 2 ) )] = net_numbers_[std::string( n.word( 1 ) )] = int( out_.nets.size() ) - 1;
        } else if ( name == "net_class" ) {
            const auto length = [&]( const char* what ) { const Node own = n.find( what ); return own ? own.value( 1 ) : -1; };
            Board::OldClass c{ std::string( n.word( 1 ) ), {}, length( "clearance" ), length( "trace_width" ), length( "via_dia" ), length( "via_drill" ) };
            for ( Node own = n.first(); own; own = own.next() )
                if ( own.name() == "add_net" ) c.nets.emplace_back( own.word( 1 ) );
            out_.classes.push_back( std::move( c ) );
            const Node setup = root.find( "setup" );
            const auto least = [&]( const char* what ) { const Node own = setup.find( what ); return own ? own.value( 1 ) : -1; };
            out_.least_track = least( "trace_min" ), out_.least_via = least( "via_min_size" ), out_.least_drill = least( "via_min_drill" );
        } else if ( name == "footprint" || name == "module" ) footprint( n );
        else if ( name == "segment" ) {
            const auto place = target( n.find( "layer" ).word( 1 ) );
            const Track t{ point( n.find( "start" ) ), point( n.find( "end" ) ), n.find( "width" ).value( 1 ), place.number, net( n ), false, n.flag( "locked" ), source_, by_auto( n ) };
            if ( add( place, { t.a, t.b, t.width, t.net, NO_OWNER } ) != size_t( -1 ) ) out_.tracks.push_back( t );
        } else if ( name == "arc" ) {
            const auto place = target( n.find( "layer" ).word( 1 ) );
            const Track t{ point( n.find( "start" ) ), point( n.find( "end" ) ), n.find( "width" ).value( 1 ), place.number, net( n ), true, n.flag( "locked" ), source_ };
            std::vector<Point> p;
            arc( t.a, point( n.find( "mid" ) ), t.b, p, MEASURED );
            path( place, p, t.width, t.net );
            if ( place.layer && !far( t.a ) && !far( t.b ) ) out_.tracks.push_back( t );
        } else if ( name == "via" ) via( n );
        else if ( name == "zone" ) zone( n );
        else if ( name == "gr_text" ) text( n, n.word( 1 ), Turn() );
        else if ( name == "gr_text_box" ) text_box( n, Turn() );
        else if ( name == "dimension" ) dimension( n );
        else if ( name == "image" ) missing( "pictures" );
        else if ( name == "table" ) missing( "tables" );
        else if ( name == "barcode" ) missing( "barcodes" );
        else if ( starts( name, "gr_" ) && !graphic( n, name, Turn() ) ) missing( std::string( name ) );
    }
    find_outline();
    lock_groups();

    // Letters in copper: the room of each line.
    for ( size_t i = 0; i < out_.layers.size(); ++i ) {
        if ( out_.layers[i].kind != LayerKind::Copper ) continue;
        for ( const auto& t : out_.layers[i].texts ) {
            const float w = t.width / 2 + t.thickness / 2, h = t.height * 0.7f + t.thickness / 2, c = std::cos( t.angle ), s = std::sin( t.angle );
            const auto corner = [&]( float x, float y ) { return Point{ t.at.x + x * c + y * s, t.at.y - x * s + y * c }; };
            out_.barred.push_back( { { corner( -w, -h ), corner( w, -h ), corner( w, h ), corner( -w, h ) }, { int( i ) }, true, true, false, false, NO_OWNER, true, 0 } );
        }
    }

    std::set<int> connecting;
    for ( const auto& p : out_.pads )
        if ( !p.number.empty() ) connecting.insert( p.part );
    out_.placed = int( connecting.size() );
}

const char* Board::load( std::string text ) {
    Tree tree;
    if ( const char* error = tree.parse( std::move( text ) ) ) return error;
    const Node root = tree.root();
    if ( root.name() != "kicad_pcb" ) return "This is not a KiCad board";
    const auto version = root.find( "version" ).word( 1 );
    // KiCad 4 wrote a short number here, later ones a date.
    if ( version.size() < OLDEST_FORMAT.size() || version < OLDEST_FORMAT ) return "Made with a very old KiCad; open and save it in a newer one first";
    newer_format = version > NEWEST_FORMAT;
    Reader( *this ).read( root );
    if ( layers.empty() ) return "This board has no layers";
    return nullptr;
}


bool Board::inside( const Fill& fill, Point p ) const {
    if ( !fill.box.contains( p ) ) return false;
    bool in = false;
    for ( size_t i = 0, k = fill.count - 1; i < fill.count; k = i++ ) {
        const Point a = points[fill.begin + k], b = points[fill.begin + i];
        if ( ( a.y > p.y ) != ( b.y > p.y ) && p.x < a.x + ( p.y - a.y ) * ( b.x - a.x ) / ( b.y - a.y ) ) in = !in;
    }
    return in;
}

int Board::pad_at( Point p, const std::vector<bool>& visible, float reach ) const {
    int best = -1;
    float nearest = reach;
    for ( size_t i = 0; i < pads.size(); ++i ) {
        const auto& pad = pads[i];
        const auto seen = [&]( int number ) { return number < 0 || visible[size_t( number )]; };
        const auto& from = [&]( int number ) -> const BoardLayer& { return number < 0 ? through : layers[size_t( number )]; };
        for ( const auto& [number, at] : pad.strokes )
            if ( const float d = seen( number ) ? away( from( number ).strokes[at], p ) : reach; d < nearest ) nearest = d, best = int( i );
        for ( const auto& [number, at] : pad.fills ) {
            if ( !seen( number ) ) continue;
            const auto& fill = from( number ).fills[at];
            if ( fill.box.contains( p ) && inside( fill, p ) && 0 < nearest ) nearest = 0, best = int( i );
        }
    }
    return best;
}

int Board::track_at( Point p, const std::vector<bool>& visible, float reach ) const {
    int best = NO_NET;
    float nearest = reach;
    const auto look = [&]( const BoardLayer& layer ) {
        for ( const auto& s : layer.strokes )
            if ( s.net != NO_NET )
                if ( const float d = away( s, p ); d < nearest ) nearest = d, best = s.net;
    };
    look( through );
    for ( size_t i = 0; i < layers.size(); ++i )
        if ( visible[i] && layers[i].kind == LayerKind::Copper ) look( layers[i] );
    return best;
}

int Board::area_at( Point p, const std::vector<bool>& visible ) const {
    for ( size_t i = 0; i < layers.size(); ++i ) {
        if ( !visible[i] || layers[i].kind != LayerKind::Copper ) continue;
        for ( const auto& f : layers[i].fills )
            if ( f.net != NO_NET && inside( f, p ) ) return f.net;
    }
    return NO_NET;
}

// The smallest part, first of the side that is in front.
int Board::part_at( Point p, bool back ) const {
    int best = NO_OWNER;
    float size = 0;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        const auto& part = parts[i];
        if ( part.box.empty() || !part.box.contains( p ) ) continue;
        const float own = part.box.width() * part.box.height() * ( part.back == back ? 1.0f : 1e6f );
        if ( best != NO_OWNER && own >= size ) continue;
        best = int( i );
        size = own;
    }
    return best;
}

} // namespace pocketos::koper
