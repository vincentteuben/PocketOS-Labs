//
//  PocketOS Labs - RIZZISTA - schematic model
//

// Includes
#include "schematic.h"
#include "pocketos/resource.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace pocketos::koper {

namespace {

constexpr float PI = 3.14159265f;
constexpr float DEFAULT_SIZE = 1.27f;
constexpr float DEFAULT_WIDTH = 0.1524f;
constexpr float LINE_PITCH = 1.62f;
constexpr float LABEL_MARGIN = 0.5f;
constexpr float LABEL_LIFT = 0.4f;  // Air between a wire and the label or
constexpr float NOTE_LIFT = 0.29f;  // note above it, as KiCad prints it.
constexpr std::string_view NEWEST_FORMAT = "20260306"; // KiCad 10.0.9

constexpr std::string_view KICAD_7_FORMAT = "20230121";

// Limits against files that would never finish drawing.
constexpr size_t MAX_ITEMS = 100000;
constexpr size_t MAX_PINS = 100000;     // On one sheet.
constexpr size_t MAX_TEXTS = 20000;
constexpr size_t MAX_TEXT = 20000;      // Letters in one text.
constexpr size_t MAX_WORK = 4000000;    // Library items, over all parts together.
constexpr size_t MAX_JUMPERS = 10000;  // Pins in the jumper groups of one drawing.
constexpr int MAX_UNITS = 1000;          // In one part.
constexpr float MAX_DASHES = 400.0f;

} // namespace

Transform placement( Node symbol ) {
    const auto at = symbol.find( "at" );
    const auto mirror = symbol.find( "mirror" ).word( 1 );
    const float angle = at.value( 3 ) * PI / 180.0f;
    const float c = std::round( std::cos( angle ) );
    const float s = std::round( std::sin( angle ) );

    // Rotate counter-clockwise, mirror, then flip to page axes.
    Transform t{ c, -s, s, c, { at.value( 1 ), at.value( 2 ) } };
    if ( mirror == "x" ) t.yx = -t.yx, t.yy = -t.yy;
    if ( mirror == "y" ) t.xx = -t.xx, t.xy = -t.xy;
    t.yx = -t.yx;
    t.yy = -t.yy;
    return t;
}

namespace {


// Text style from (effects ...).
struct Style {
    float height = DEFAULT_SIZE;
    int across = 0; // -1 left, 0 center, 1 right.
    int down = 0;   // -1 top, 0 center, 1 bottom.
    bool hidden = false;
};

Style style_of( Node item ) {
    const auto effects = item.find( "effects" );
    Style style;

    const float height = effects.find( "font" ).find( "size" ).value( 1 );
    if ( height > 0 ) style.height = height;

    const auto justify = effects.find( "justify" );
    if ( justify.flag( "left" ) ) style.across = -1;
    if ( justify.flag( "right" ) ) style.across = 1;
    if ( justify.flag( "top" ) ) style.down = -1;
    if ( justify.flag( "bottom" ) ) style.down = 1;
    style.hidden = item.flag( "hide" ) || effects.flag( "hide" );
    return style;
}

bool is_vertical( float angle ) {
    // Texts inside old library symbols count in tenths of a degree.
    if ( std::fabs( angle ) > 360.0f ) angle /= 10.0f;
    return std::fabs( std::fmod( std::fabs( angle ), 180.0f ) - 90.0f ) < 45.0f;
}


// The PocketOS font holds printable ASCII. Common signs in schematics get a
// readable replacement, everything else a question mark.
struct Replacement {
    uint32_t code;
    const char* text;
};

constexpr Replacement REPLACEMENTS[] = {
    { 0xa0, " " }, { 0xa7, "par." }, { 0xb0, "deg" }, { 0xb1, "+/-" }, { 0xb2, "2" }, { 0xb3, "3" },
    { 0xb5, "u" }, { 0xb7, "." }, { 0xbd, "1/2" }, { 0xc0, "A" }, { 0xc1, "A" }, { 0xc2, "A" }, { 0xc3, "A" },
    { 0xc4, "A" }, { 0xc5, "A" }, { 0xc6, "AE" }, { 0xc7, "C" }, { 0xc8, "E" }, { 0xc9, "E" }, { 0xca, "E" },
    { 0xcb, "E" }, { 0xcc, "I" }, { 0xcd, "I" }, { 0xce, "I" }, { 0xcf, "I" }, { 0xd0, "D" }, { 0xd1, "N" },
    { 0xd2, "O" }, { 0xd3, "O" }, { 0xd4, "O" }, { 0xd5, "O" }, { 0xd6, "O" }, { 0xd7, "x" }, { 0xd8, "O" },
    { 0xd9, "U" }, { 0xda, "U" }, { 0xdb, "U" }, { 0xdc, "U" }, { 0xdd, "Y" }, { 0xde, "Th" }, { 0xdf, "ss" },
    { 0xe0, "a" }, { 0xe1, "a" }, { 0xe2, "a" }, { 0xe3, "a" }, { 0xe4, "a" }, { 0xe5, "a" }, { 0xe6, "ae" },
    { 0xe7, "c" }, { 0xe8, "e" }, { 0xe9, "e" }, { 0xea, "e" }, { 0xeb, "e" }, { 0xec, "i" }, { 0xed, "i" },
    { 0xee, "i" }, { 0xef, "i" }, { 0xf0, "d" }, { 0xf1, "n" }, { 0xf2, "o" }, { 0xf3, "o" }, { 0xf4, "o" },
    { 0xf5, "o" }, { 0xf6, "o" }, { 0xf7, "/" }, { 0xf8, "o" }, { 0xf9, "u" }, { 0xfa, "u" }, { 0xfb, "u" },
    { 0xfc, "u" }, { 0xfd, "y" }, { 0xfe, "th" }, { 0xff, "y" }, { 0x394, "Delta" }, { 0x3a9, "Ohm" },
    { 0x3bc, "u" }, { 0x3c0, "pi" }, { 0x2010, "-" }, { 0x2011, "-" }, { 0x2013, "-" }, { 0x2014, "-" },
    { 0x2018, "'" }, { 0x2019, "'" }, { 0x201c, "\"" }, { 0x201d, "\"" }, { 0x2022, "*" }, { 0x2026, "..." },
    { 0x20ac, "EUR" }, { 0x2103, "degC" }, { 0x2126, "Ohm" }, { 0x2192, "->" }, { 0x2212, "-" },
    { 0x2248, "~" }, { 0x2264, "<=" }, { 0x2265, ">=" }
};

} // namespace

std::string printable( std::string_view source, int& lost ) {
    std::string result;

    for ( size_t i = 0; i < source.size(); ) {
        const auto lead = uint8_t( source[i] );

        if ( lead < 0x80 ) {
            if ( lead >= 0x20 && lead < 0x7f ) result += char( lead );
            else if ( lead == '\n' ) result += '\n';
            else result += ' ';
            ++i;
            continue;
        }

        const size_t extra = lead >= 0xf0 ? 3 : lead >= 0xe0 ? 2 : 1;
        uint32_t code = lead & ( 0x3fu >> extra );
        ++i;
        for ( size_t k = 0; k < extra && i < source.size() && ( uint8_t( source[i] ) & 0xc0 ) == 0x80; ++k )
            code = code << 6 | ( uint8_t( source[i++] ) & 0x3f );

        const auto known = std::find_if( std::begin( REPLACEMENTS ), std::end( REPLACEMENTS ),
            [&]( const Replacement& entry ) { return entry.code == code; } );
        const bool readable = known != std::end( REPLACEMENTS );
        const char* text = readable ? known->text : "?";
        if ( !readable ) ++lost;

        result += text;
    }

    return result;
}

std::string unescape( std::string_view value ) {
    constexpr std::pair<std::string_view, char> NAMES[] = { { "{slash}", '/' }, { "{backslash}", '\\' },
        { "{dblquote}", '"' }, { "{quote}", '\'' }, { "{lt}", '<' }, { "{gt}", '>' }, { "{colon}", ':' },
        { "{space}", ' ' }, { "{brace}", '{' }, { "{bar}", '|' }, { "{tab}", ' ' }, { "{return}", ' ' } };

    std::string result;
    for ( size_t at = 0; at < value.size(); ) {
        const auto rest = value.substr( at );
        const auto known = rest.front() != '{' ? std::end( NAMES ) :
            std::find_if( std::begin( NAMES ), std::end( NAMES ),
                [&]( const auto& name ) { return rest.substr( 0, name.first.size() ) == name.first; } );

        if ( known == std::end( NAMES ) ) {
            result += value[at++];
        } else {
            result += known->second;
            at += known->first.size();
        }
    }

    return result;
}


void Box::add( Point p ) {
    x0 = std::min( x0, p.x );
    y0 = std::min( y0, p.y );
    x1 = std::max( x1, p.x );
    y1 = std::max( y1, p.y );
}

void Box::add( const Box& other ) {
    if ( other.empty() ) return;
    add( Point{ other.x0, other.y0 } );
    add( Point{ other.x1, other.y1 } );
}

Box Box::grown( float margin ) const {
    return { x0 - margin, y0 - margin, x1 + margin, y1 + margin };
}

bool Box::overlaps( const Box& other ) const {
    return x0 < other.x1 && other.x0 < x1 && y0 < other.y1 && other.y0 < y1;
}

bool Box::contains( Point p ) const {
    return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1;
}

Box Text::box() const {
    const float half_x = ( vertical ? height : width ) / 2;
    const float half_y = ( vertical ? width : height ) / 2;
    const Point c{ center.x + moved.x, center.y + moved.y };
    return { c.x - half_x, c.y - half_y, c.x + half_x, c.y + half_y };
}

bool is_sheet_name( Node property ) {
    const auto id = property.find( "id" ), key = property.at( 1 );
    return property.name() == "property" &&
        ( id ? id.word( 1 ) == "0" : key.text() == "Sheetname" || key.text() == "Sheet name" );
}

bool is_sheet_file( Node property ) {
    const auto id = property.find( "id" ), key = property.at( 1 );
    return property.name() == "property" &&
        ( id ? id.word( 1 ) == "1" : key.text() == "Sheetfile" || key.text() == "Sheet file" );
}

Uses read_uses( Node root ) {
    Uses uses;
    for ( Node use = root.find( "symbol_instances" ).first(); use; use = use.next() )
        if ( use.name() == "path" )
            uses[std::string( use.word( 1 ) )] = { std::string( use.find( "reference" ).word( 1 ) ),
                int( use.find( "unit" ).value( 1 ) ) };
    return uses;
}

// The table leaves out the first sheet: "/root/sheet" and part "x" give "/sheet/x".
std::string use_key( const std::string& path, Node symbol ) {
    const size_t below_root = path.find( '/', 1 );
    const auto sheet_path = below_root == std::string::npos ? std::string() : path.substr( below_root );
    return sheet_path + "/" + std::string( symbol.find( "uuid" ).word( 1 ) );
}

bool is_main_sheet( Node root ) {
    return bool( root.find( "sheet_instances" ) );
}

Placed placed( Node symbol, const std::string& path, const Uses& uses ) {
    Placed result;
    result.unit = int( symbol.find( "unit" ).value( 1 ) );
    for ( Node p = symbol.first(); p; p = p.next() )
        if ( p.name() == "property" && p.word( 1 ) == "Reference" ) result.reference = std::string( p.word( 2 ) );

    // A sheet that is used more than once keeps the names for each use.
    for ( Node project = symbol.find( "instances" ).first(); project; project = project.next() )
        for ( Node use = project.first(); use; use = use.next() )
            if ( use.name() == "path" && use.word( 1 ) == path ) {
                if ( const auto r = use.find( "reference" ) ) result.reference = std::string( r.word( 1 ) );
                if ( const auto u = use.find( "unit" ) ) result.unit = int( u.value( 1 ) );
            }

    // KiCad 6 keeps those names together in the first sheet.
    const auto use = uses.find( use_key( path, symbol ) );
    if ( use != uses.end() ) {
        result.reference = use->second.first;
        if ( use->second.second > 0 ) result.unit = use->second.second;
    }

    if ( result.unit < 1 ) result.unit = 1;
    return result;
}

float text_width( const std::string& value ) {
    const auto& font = pocket_os_system_font();
    int width = 0;

    for ( const char c : value )
        if ( uint8_t( c ) >= font.char_start && uint8_t( c ) <= font.char_end )
            width += font.advances[uint8_t( c ) - font.char_start];

    return float( width ) * CELL_PER_CAPITAL / float( font.cell_height );
}


namespace {

// Builds one Schematic from one Tree.
class Builder {
public:
    Builder( Schematic& out, std::string path, const Uses& uses )
        : out_( out ), path_( std::move( path ) ), uses_( &uses ) {}

    void build( Node root );

private:
    using Names = std::map<std::string, std::string, std::less<>>;

    void page( Node root );
    void element( Node item );
    void symbol( Node item );
    void symbol_part( Node part, const Transform& t, Node instance, bool hide_numbers,
        bool hide_names, float name_offset );
    void pin( Node item, const Transform& t, Node instance, bool hide_number, bool hide_name, float offset );
    void sheet( Node item );
    void label( Node item );
    void flag( Node item );
    void table( Node item );
    void text_box( Node item );

    void line( Point a, Point b, Role role, float width = 0, std::string_view dash = {} );
    void path( const std::vector<Point>& points, Role role, float width, std::string_view dash );
    bool shape( Node item, Role role, const std::function<Point( float, float )>& place );
    void text( std::string_view value, Point at, bool vertical, const Style& style, Role role,
        const Transform* turn = nullptr );
    void field( Node property, const Transform* turn, Role role, std::string_view value );
    void label_shape( std::string_view shape, Point at, Point along, float body, float half );

    std::string resolve( std::string_view value ) const;
    void missing( const std::string& what ) { ++out_.not_shown[what]; }

    Schematic& out_;
    std::string path_;
    const Uses* uses_;
    size_t work_ = 0;
    size_t pins_ = 0;
    std::map<std::string, Node, std::less<>> library_;
    std::map<std::string, std::shared_ptr<const Symbol::Jumpers>> jumpers_; // For each drawing in the library.
    std::shared_ptr<const Symbol::Jumpers> jumpers( const std::string& name, Node library );
    Names names_;             // Title block words, for ${TITLE}.
    const Names* fields_ = nullptr; // Fields of the current symbol, for ${VALUE}.
    int owner_ = NO_OWNER;
};


void Builder::line( Point a, Point b, Role role, float width, std::string_view dash ) {
    if ( out_.lines.size() >= MAX_ITEMS ) return missing( "line beyond the limit" );
    if ( width <= 0 ) width = DEFAULT_WIDTH;

    const float length = std::hypot( b.x - a.x, b.y - a.y );
    float on = 0, off = 0;
    if ( dash == "dash" || dash == "dash_dot" || dash == "dash_dot_dot" ) on = 1.6f, off = 0.9f;
    if ( dash == "dot" ) on = 0.25f, off = 0.6f;

    if ( on <= 0 || length > MAX_DASHES * ( on + off ) ) {
        out_.lines.push_back( { a, b, width, role, owner_ } );
        return;
    }

    for ( float from = 0; from < length; from += on + off ) {
        const float to = std::min( from + on, length );
        const float dx = ( b.x - a.x ) / length, dy = ( b.y - a.y ) / length;
        out_.lines.push_back( { { a.x + dx * from, a.y + dy * from }, { a.x + dx * to, a.y + dy * to },
            width, role, owner_ } );
    }
}

void Builder::path( const std::vector<Point>& points, Role role, float width, std::string_view dash ) {
    for ( size_t i = 1; i < points.size(); ++i ) line( points[i - 1], points[i], role, width, dash );
}

// Draws the five shapes that symbols and sheets share. Returns false when
// (item) is something else.
bool Builder::shape( Node item, Role role, const std::function<Point( float, float )>& place ) {
    const auto name = item.name();
    std::vector<Point> points;

    const auto spot = [&]( const char* key ) {
        const auto node = item.find( key );
        return Point{ node.value( 1 ), node.value( 2 ) };
    };

    if ( name == "polyline" ) {
        for ( Node p = item.find( "pts" ).first(); p; p = p.next() )
            if ( p.name() == "xy" ) points.push_back( place( p.value( 1 ), p.value( 2 ) ) );
    } else if ( name == "rectangle" ) {
        const auto a = spot( "start" ), b = spot( "end" );
        points = { place( a.x, a.y ), place( b.x, a.y ), place( b.x, b.y ), place( a.x, b.y ),
            place( a.x, a.y ) };
    } else if ( name == "circle" ) {
        const auto c = spot( "center" );
        const float radius = item.find( "radius" ).value( 1 );
        for ( int i = 0; i <= 48; ++i ) {
            const float angle = float( i ) * PI / 24.0f;
            points.push_back( place( c.x + radius * std::cos( angle ), c.y + radius * std::sin( angle ) ) );
        }
    } else if ( name == "arc" ) {
        // Circle through start, mid and end.
        const auto a = spot( "start" ), m = spot( "mid" ), b = spot( "end" );
        const float d = 2 * ( a.x * ( m.y - b.y ) + m.x * ( b.y - a.y ) + b.x * ( a.y - m.y ) );

        if ( std::fabs( d ) < 1e-5f ) {
            points = { place( a.x, a.y ), place( b.x, b.y ) };
        } else {
            const float aa = a.x * a.x + a.y * a.y, mm = m.x * m.x + m.y * m.y, bb = b.x * b.x + b.y * b.y;
            const Point c{ ( aa * ( m.y - b.y ) + mm * ( b.y - a.y ) + bb * ( a.y - m.y ) ) / d,
                ( aa * ( b.x - m.x ) + mm * ( a.x - b.x ) + bb * ( m.x - a.x ) ) / d };
            const float radius = std::hypot( a.x - c.x, a.y - c.y );
            const float from = std::atan2( a.y - c.y, a.x - c.x );
            const auto turn = [&]( Point p ) {
                float angle = std::atan2( p.y - c.y, p.x - c.x ) - from;
                while ( angle < 0 ) angle += 2 * PI;
                return angle;
            };

            float sweep = turn( b );
            if ( turn( m ) > sweep ) sweep -= 2 * PI;
            for ( int i = 0; i <= 24; ++i ) {
                const float angle = from + sweep * float( i ) / 24.0f;
                points.push_back( place( c.x + radius * std::cos( angle ), c.y + radius * std::sin( angle ) ) );
            }
        }
    } else if ( name == "bezier" ) {
        std::vector<Point> p;
        for ( Node n = item.find( "pts" ).first(); n; n = n.next() )
            if ( n.name() == "xy" ) p.push_back( { n.value( 1 ), n.value( 2 ) } );

        if ( p.size() == 4 )
            for ( int i = 0; i <= 24; ++i ) {
                const float t = float( i ) / 24.0f, u = 1 - t;
                const float k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t;
                points.push_back( place( k0 * p[0].x + k1 * p[1].x + k2 * p[2].x + k3 * p[3].x,
                    k0 * p[0].y + k1 * p[1].y + k2 * p[2].y + k3 * p[3].y ) );
            }
    } else {
        return false;
    }

    const auto stroke = item.find( "stroke" );
    const auto fill = item.find( "fill" ).find( "type" ).word( 1 );
    if ( ( fill == "outline" || fill == "background" || fill == "color" ) && points.size() > 2 )
        out_.areas.push_back( { points, fill == "outline", role } );

    // A negative width asks for no outline at all.
    if ( stroke.find( "width" ).value( 1 ) >= 0 )
        path( points, role, stroke.find( "width" ).value( 1 ), stroke.find( "type" ).word( 1 ) );

    if ( owner_ != NO_OWNER )
        for ( const auto& p : points ) out_.symbols[size_t( owner_ )].body.add( p );

    return true;
}


// Replaces ${NAME} by a field or a title block word. Unknown names stay
// readable, so nothing disappears silently.
std::string Builder::resolve( std::string_view value ) const {
    const auto same = []( char a, char b ) { return std::toupper( uint8_t( a ) ) == std::toupper( uint8_t( b ) ); };
    std::string result;

    while ( !value.empty() && result.size() < MAX_TEXT ) {
        const size_t at = value.find( "${" );
        const size_t end = at == value.npos ? at : value.find( '}', at );
        if ( end == value.npos ) break;

        const auto name = value.substr( at + 2, end - at - 2 );
        const std::string* found = nullptr;

        if ( fields_ )
            for ( const auto& [key, text] : *fields_ )
                if ( key.size() == name.size() && std::equal( key.begin(), key.end(), name.begin(), same ) ) found = &text;

        const auto known = names_.find( name );
        if ( !found && known != names_.end() ) found = &known->second;

        result += value.substr( 0, at );
        if ( found && found->find( "${" ) == std::string::npos ) result += *found;
        else result += value.substr( at, end - at + 1 );
        value.remove_prefix( end + 1 );
    }

    result += value.substr( 0, MAX_TEXT );
    if ( result.size() > MAX_TEXT ) result.resize( MAX_TEXT );
    return result;
}

// Places text by its anchor. (turn) is the placement of a symbol: its fields
// store their angle and alignment as if the symbol was not turned.
void Builder::text( std::string_view value, Point at, bool vertical, const Style& style, Role role,
    const Transform* turn ) {
    if ( style.hidden ) return;
    if ( out_.texts.size() >= MAX_TEXTS ) return missing( "text beyond the limit" );
    if ( value.size() > MAX_TEXT ) missing( "end of a very long text" );

    const auto whole = printable( unescape( resolve( value ) ), out_.lost_letters );
    std::vector<std::string> rows( 1 );
    for ( const char c : whole ) {
        if ( c == '\n' ) rows.emplace_back();
        else rows.back() += c;
    }
    while ( rows.size() > 1 && rows.back().empty() ) rows.pop_back();

    // Axes of the page: (along) the text and (up) over its lines.
    Point along = vertical ? Point{ 0, -1 } : Point{ 1, 0 };
    Point up = vertical ? Point{ -1, 0 } : Point{ 0, -1 };
    if ( turn ) {
        along = turn->direction( along.x, -along.y );
        up = turn->direction( up.x, -up.y );
    }

    const float h = style.height;
    const float pitch = h * LINE_PITCH;
    const float block = h + pitch * float( rows.size() - 1 );
    float top = style.down < 0 ? 0 : style.down > 0 ? block : block / 2;

    for ( size_t i = 0; i < rows.size(); ++i ) {
        // Markup: ~{X} is a bar, _{X} and ^{X} only lose their signs.
        Text item;
        std::vector<std::pair<char, uint16_t>> open;
        const auto& row = rows[i];

        for ( size_t k = 0; k < row.size(); ++k ) {
            if ( ( row[k] == '~' || row[k] == '_' || row[k] == '^' ) && k + 1 < row.size() &&
                row[k + 1] == '{' ) {
                open.push_back( { row[k], uint16_t( item.value.size() ) } );
                ++k;
            } else if ( row[k] == '}' && !open.empty() ) {
                if ( open.back().first == '~' )
                    item.bars.push_back( { open.back().second, uint16_t( item.value.size() ) } );
                open.pop_back();
            } else {
                item.value += row[k];
            }
        }

        const size_t begin = item.value.find_first_not_of( ' ' );
        if ( begin == std::string::npos ) continue;

        item.height = h;
        item.width = text_width( item.value ) * h;
        item.role = role;
        item.symbol = owner_;

        const float a = style.across < 0 ? item.width / 2 : style.across > 0 ? -item.width / 2 : 0;
        // Lines always read from top to bottom, also in a mirrored symbol.
        const bool flipped = turn && ( std::fabs( up.y ) > 0.5f ? up.y > 0 : up.x > 0 );
        const float row_shift = float( flipped ? rows.size() - 1 - i : i ) * pitch;
        const float n = top - h / 2 - row_shift;

        item.vertical = std::fabs( along.y ) > 0.5f;
        item.center = { at.x + along.x * a + up.x * n, at.y + along.y * a + up.y * n };
        out_.texts.push_back( std::move( item ) );
    }
}

void Builder::field( Node property, const Transform* turn, Role role, std::string_view value ) {
    const auto at = property.find( "at" );
    const auto style = style_of( property );
    if ( value.empty() || value == "~" ) return;

    std::string shown( value );
    if ( property.flag( "show_name" ) ) shown = std::string( property.word( 1 ) ) + ": " + shown;
    text( shown, { at.value( 1 ), at.value( 2 ) }, is_vertical( at.value( 3 ) ), style, role, turn );
}


void Builder::pin( Node item, const Transform& t, Node instance, bool hide_number, bool hide_name,
    float offset ) {
    const auto at = item.find( "at" );
    const float angle = at.value( 3 ) * PI / 180.0f;
    const float length = item.find( "length" ).value( 1 );
    const float dx = std::round( std::cos( angle ) ), dy = std::round( std::sin( angle ) );

    Pin result;
    result.end = t( at.value( 1 ), at.value( 2 ) );
    result.inward = t.direction( dx, dy );
    result.length = length;
    result.type = std::string( item.word( 1 ) );

    const auto number = item.find( "number" );
    const auto name = item.find( "name" );
    result.number = std::string( number.word( 1 ) );
    result.name = std::string( name.word( 1 ) );

    // A part can choose another function for a pin.
    for ( Node p = instance.first(); p; p = p.next() )
        if ( p.name() == "pin" && p.word( 1 ) == result.number && p.find( "alternate" ) ) {
            result.name = std::string( p.find( "alternate" ).word( 1 ) );
            for ( Node other = item.first(); other; other = other.next() )
                if ( other.name() == "alternate" && other.word( 1 ) == result.name ) result.type = std::string( other.word( 2 ) );
        }

    if ( item.flag( "hide" ) ) {
        result.hidden = true;
        out_.symbols[size_t( owner_ )].pins.push_back( std::move( result ) );
        return;
    }

    const Point in = result.inward;
    const Point side{ -std::fabs( in.y ), -std::fabs( in.x ) }; // Above, or left of a standing pin.
    const auto along = [&]( float distance, float across = 0 ) {
        return Point{ result.end.x + in.x * distance + side.x * across,
            result.end.y + in.y * distance + side.y * across };
    };

    // Signs at the body: a circle for inverted, a wedge for a clock.
    const auto look = item.word( 2 );
    const float circle = 0.635f;
    float shaft = length;

    if ( look == "inverted" || look == "inverted_clock" ) {
        shaft = std::max( 0.0f, length - 2 * circle );
        Point before = along( shaft );
        for ( int i = 1; i <= 24; ++i ) {
            const float a = PI + float( i ) * PI / 12.0f;
            const Point next = along( shaft + circle + circle * std::cos( a ), circle * std::sin( a ) );
            line( before, next, Role::Body );
            before = next;
        }
    }
    if ( look == "clock" || look == "inverted_clock" || look == "clock_low" || look == "edge_clock_high" ) {
        line( along( length, circle ), along( length + 2 * circle ), Role::Body );
        line( along( length + 2 * circle ), along( length, -circle ), Role::Body );
    }
    if ( look == "input_low" || look == "clock_low" ) {
        line( along( length - 2 * circle ), along( length - 2 * circle, 2 * circle ), Role::Body );
        line( along( length - 2 * circle, 2 * circle ), along( length ), Role::Body );
    }
    if ( look == "output_low" ) line( along( length - 2 * circle ), along( length, 2 * circle ), Role::Body );
    if ( look == "non_logic" ) {
        line( along( length - circle, circle ), along( length + circle, -circle ), Role::Body );
        line( along( length - circle, -circle ), along( length + circle, circle ), Role::Body );
    }

    if ( shaft > 0 ) line( result.end, along( shaft ), Role::Pin );

    if ( result.type == "no_connect" ) {
        line( { result.end.x - 0.5f, result.end.y - 0.5f }, { result.end.x + 0.5f, result.end.y + 0.5f }, Role::Mark );
        line( { result.end.x - 0.5f, result.end.y + 0.5f }, { result.end.x + 0.5f, result.end.y - 0.5f }, Role::Mark );
    }

    // The name stands inside the body. Without an offset it stands on the
    // pin, with the number below.
    const bool standing = std::fabs( in.y ) > 0.5f;
    const bool named = !hide_name && !result.name.empty() && result.name != "~";
    const bool numbered = !hide_number && !result.number.empty() && result.number != "~";
    auto name_style = style_of( name );
    auto number_style = style_of( number );
    name_style.down = number_style.down = 0;
    name_style.across = number_style.across = 0;
    constexpr float GAP = 0.45f;

    if ( named && offset > 0 ) {
        // Aligned to the body: starts there for a pin that enters from the
        // left or from below, ends there for the others.
        const bool starts = standing ? in.y < 0 : in.x > 0;
        name_style.across = starts ? -1 : 1;
        text( result.name, along( length + offset ), standing, name_style, Role::PinName );
    } else if ( named ) {
        text( result.name, along( length / 2, GAP + name_style.height / 2 ), standing, name_style, Role::PinName );
    }

    if ( numbered ) {
        const float distance = GAP + number_style.height / 2;
        const bool below = offset <= 0 && !result.name.empty() && result.name != "~";
        text( result.number, along( length / 2, below ? -distance : distance ), standing,
            number_style, Role::PinNumber );
    }

    auto& symbol = out_.symbols[size_t( owner_ )];
    symbol.box.add( result.end );
    symbol.box.add( along( length ) );
    symbol.pins.push_back( std::move( result ) );
}

std::shared_ptr<const Symbol::Jumpers> Builder::jumpers( const std::string& name, Node library ) {
    const auto [known, fresh] = jumpers_.insert( { name, nullptr } );
    if ( !fresh ) return known->second;
    auto result = std::make_shared<Symbol::Jumpers>();
    size_t pins = 0;
    int number = 0;
    const Node groups = library.find( "jumper_pin_groups" );
    for ( Node group = groups.first(); group; group = group.next(), ++number )
        if ( group.list() )
            for ( Node n = group.at( 0 ); n; n = n.next() ) {
                if ( ++pins > MAX_JUMPERS ) return missing( "jumper beyond the limit" ), nullptr;
                ( *result )[std::string( n.text() )].push_back( number );
            }
    if ( !result->empty() ) known->second = std::move( result );
    return known->second;
}

void Builder::symbol_part( Node part, const Transform& t, Node instance, bool hide_numbers,
    bool hide_names, float name_offset ) {
    const auto place = [&]( float x, float y ) { return t( x, y ); };

    for ( Node item = part.first(); item; item = item.next() ) {
        if ( ++work_ > MAX_WORK ) return missing( "part beyond the limit" );
        const auto name = item.name();

        if ( name == "pin" ) {
            if ( ++pins_ > MAX_PINS ) return missing( "part beyond the limit" );
            pin( item, t, instance, hide_numbers, hide_names, name_offset );
        } else if ( name == "text" ) {
            const auto at = item.find( "at" );
            text( item.word( 1 ), t( at.value( 1 ), at.value( 2 ) ), is_vertical( at.value( 3 ) ),
                style_of( item ), Role::Body, &t );
        } else if ( name == "text_box" ) {
            missing( "text box inside a part" );
        } else if ( item.list() && !shape( item, Role::Body, place ) && name != "unit_name" ) {
            missing( std::string( name ) + " inside a part" );
        }
    }
}

void Builder::symbol( Node item ) {
    owner_ = int( out_.symbols.size() );
    out_.symbols.emplace_back();
    out_.symbols.back().source = item.position();

    const auto id = item.find( "lib_id" ).word( 1 );
    const auto local = item.find( "lib_name" ).word( 1 );
    const auto found = library_.find( local.empty() ? id : local );
    const auto t = placement( item );
    int body = int( item.find( "convert" ).value( 1 ) );
    if ( const auto newer = item.find( "body_style" ) ) body = int( newer.value( 1 ) );

    Names fields;
    for ( Node p = item.first(); p; p = p.next() )
        if ( p.name() == "property" ) fields[std::string( p.word( 1 ) )] = std::string( p.word( 2 ) );

    // KiCad 6 and 7 keep the description with the part in the library only.
    if ( fields["Description"].empty() && found != library_.end() )
        for ( Node p = found->second.first(); p; p = p.next() )
            if ( p.name() == "property" && p.word( 1 ) == "ki_description" ) fields["Description"] = std::string( p.word( 2 ) );

    const auto use = placed( item, path_, *uses_ );
    fields["Reference"] = use.reference;
    const int unit = use.unit;
    if ( body < 1 ) body = 1;

    // Library parts are named NAME_unit_body; zero means all.
    int units = 1;
    const auto split = []( std::string_view name, int& part_unit, int& part_body ) {
        const size_t last = name.rfind( '_' );
        const size_t before = last ? name.rfind( '_', last - 1 ) : std::string_view::npos;
        if ( last == std::string_view::npos || before == std::string_view::npos ) return false;
        part_unit = std::atoi( std::string( name.substr( before + 1, last - before - 1 ) ).c_str() );
        part_body = std::atoi( std::string( name.substr( last + 1 ) ).c_str() );
        return true;
    };

    if ( found == library_.end() ) {
        missing( "part without a drawing" );
        out_.symbols.back().drawn = false;
        const Point c = t.origin;
        const float r = 2.54f;
        const std::vector<Point> frame{ { c.x - r, c.y - r }, { c.x + r, c.y - r }, { c.x + r, c.y + r },
            { c.x - r, c.y + r }, { c.x - r, c.y - r } };
        path( frame, Role::Body, 0, "dash" );
        for ( const auto& p : frame ) out_.symbols.back().body.add( p );
    } else {
        const Node library = found->second;
        const auto names = library.find( "pin_names" );
        const bool hide_names = names.flag( "hide" );
        const bool hide_numbers = library.find( "pin_numbers" ).flag( "hide" );
        const auto offset = names.find( "offset" );
        const float name_offset = offset ? offset.value( 1 ) : 0.508f;
        out_.symbols.back().power = bool( library.find( "power" ) );
        out_.symbols.back().same_number_joined = library.find( "duplicate_pin_numbers_are_jumpers" ).word( 1 ) == "yes";
        out_.symbols.back().jumpers = jumpers( found->first, library );
        out_.symbols.back().local_power = library.find( "power" ).word( 1 ) == "local";

        for ( Node part = library.first(); part; part = part.next() ) {
            int part_unit = 0, part_body = 0;
            if ( part.name() != "symbol" || !split( part.word( 1 ), part_unit, part_body ) ) continue;

            units = std::max( units, part_unit );
            auto& needs = out_.symbols.back().needs;
            if ( part_unit >= 0 && part_unit < MAX_UNITS && ( !part_body || part_body == body ) ) {
                if ( needs.size() <= size_t( part_unit ) ) needs.resize( size_t( part_unit ) + 1 );
                for ( Node pin = part.first(); pin; pin = pin.next() ) {
                    if ( pin.name() != "pin" ) continue;
                    const auto type = pin.word( 1 );
                    needs[size_t( part_unit )] |= uint8_t( type == "power_in" ? Symbol::NeedsPower : type == "input" ? Symbol::NeedsInput : type == "bidirectional" ? Symbol::NeedsTwoWay : 0 );
                }
            }
            if ( ( part_unit && part_unit != unit ) || ( part_body && part_body != body ) ) continue;
            symbol_part( part, t, item, hide_numbers, hide_names, name_offset );
        }
    }

    // One of several units is shown as U1A, U1B and so on.
    auto& reference = fields["Reference"];
    out_.symbols[size_t( owner_ )].part = reference;
    if ( units > 1 && !reference.empty() ) {
        std::string letters;
        for ( int n = unit; n > 0; n = ( n - 1 ) / 26 ) letters.insert( letters.begin(), char( 'A' + ( n - 1 ) % 26 ) );
        reference += letters;
    }

    fields_ = &fields;
    auto& symbol = out_.symbols[size_t( owner_ )];
    int ignored = 0;
    symbol.stored_reference = use.reference;
    symbol.stored_value = fields["Value"];
    symbol.units = units;
    symbol.unit = unit;
    symbol.reference = printable( unescape( reference ), ignored );
    symbol.value = printable( unescape( resolve( fields["Value"] ) ), ignored );
    symbol.footprint = printable( unescape( fields["Footprint"] ), ignored );
    symbol.description = printable( unescape( fields["Description"] ), ignored );
    symbol.library = printable( unescape( std::string( id ) ), ignored );
    symbol.dnp = item.flag( "dnp" );
    if ( symbol.body.empty() ) symbol.body = symbol.box;
    symbol.box.add( symbol.body );

    for ( Node p = item.first(); p; p = p.next() ) {
        if ( p.name() != "property" ) continue;

        const auto key = p.word( 1 );
        const Role role = key == "Reference" ? Role::Reference : Role::Value;
        field( p, &t, role, fields[std::string( key )] );
    }

    // A part that is not placed on the board gets a cross.
    if ( symbol.dnp && !symbol.body.empty() ) {
        const auto b = symbol.body;
        line( { b.x0, b.y0 }, { b.x1, b.y1 }, Role::Mark, 0.25f );
        line( { b.x0, b.y1 }, { b.x1, b.y0 }, Role::Mark, 0.25f );
    }

    fields_ = nullptr;
    owner_ = NO_OWNER;
}


// Outline around a global label, or the small sign before a hierarchical one.
// It starts at (at) and runs (along) for (body) millimetres.
void Builder::label_shape( std::string_view shape, Point at, Point along, float body, float half ) {
    const Point side{ -along.y, along.x };
    const auto p = [&]( float a, float s ) {
        return Point{ at.x + along.x * a + side.x * s, at.y + along.y * a + side.y * s };
    };

    // The arrow shows where the signal goes: towards the wire for an output.
    const bool points_out = shape == "input" || shape == "bidirectional" || shape == "tri_state";
    const bool points_in = shape == "output" || shape == "bidirectional" || shape == "tri_state";
    std::vector<Point> outline;

    if ( points_out ) outline = { p( half, -half ), p( 0, 0 ), p( half, half ) };
    else outline = { p( 0, -half ), p( 0, half ) };

    if ( points_in ) {
        outline.push_back( p( body - half, half ) );
        outline.push_back( p( body, 0 ) );
        outline.push_back( p( body - half, -half ) );
    } else {
        outline.push_back( p( body, half ) );
        outline.push_back( p( body, -half ) );
    }

    outline.push_back( outline.front() );
    path( outline, Role::Label, 0, {} );
}

void Builder::label( Node item ) {
    const auto kind = item.name();
    const auto at = item.find( "at" );
    const Point point{ at.value( 1 ), at.value( 2 ) };
    const bool vertical = is_vertical( at.value( 3 ) );
    auto style = style_of( item );
    if ( style.across == 0 ) {
        const float angle = std::fmod( std::fabs( at.value( 3 ) ), 360.0f );
        style.across = angle >= 135.0f && angle < 315.0f ? 1 : -1;
    }

    const float sign = style.across > 0 ? -1.0f : 1.0f;
    const Point along = vertical ? Point{ 0, -sign } : Point{ sign, 0 };
    const Point up = vertical ? Point{ -1, 0 } : Point{ 0, -1 };
    const float h = style.height;
    auto shape = item.find( "shape" ) ? item.find( "shape" ).word( 1 ) : item.word( 2 );

    // On the edge of a sheet the arrow is seen from outside: an input points in.
    if ( kind == "pin" && shape == "input" ) shape = "output";
    else if ( kind == "pin" && shape == "output" ) shape = "input";

    // The sheet itself is added after its pins.
    if ( kind == "pin" ) out_.sheet_pins.push_back( { point, std::string( item.word( 1 ) ), int( out_.sheets.size() ) } );
    const size_t first_text = out_.texts.size();
    const auto remember = [&] {
        if ( kind == "pin" ) return;
        Label label;
        label.x = point.x;
        label.y = point.y;
        label.source = item.position();
        label.kind = std::string( kind );
        label.name = std::string( item.word( 1 ) );
        if ( first_text < out_.texts.size() ) label.box = out_.texts[first_text].box();
        out_.labels.push_back( std::move( label ) );
    };

    if ( kind == "label" ) {
        // A plain label stands on its wire, with a little air.
        style.down = 1;
        text( item.word( 1 ), { point.x + up.x * h * LABEL_LIFT, point.y + up.y * h * LABEL_LIFT }, vertical, style, Role::Label );
        remember();
        return;
    }

    style.down = 0;

    if ( kind == "global_label" ) {
        int ignored = 0;
        const auto shown = printable( unescape( resolve( item.word( 1 ) ) ), ignored );
        const float margin = h * LABEL_MARGIN, half = h / 2 + margin;
        const bool first = shape == "input" || shape == "bidirectional" || shape == "tri_state";
        const bool last = shape == "output" || shape == "bidirectional" || shape == "tri_state";
        const float start = first ? half : margin;
        const float body = start + text_width( shown ) * h + ( last ? half : margin );

        text( item.word( 1 ), { point.x + along.x * start, point.y + along.y * start }, vertical, style, Role::Label );
        label_shape( shape, point, along, body, half );
    } else {
        const float start = h * 1.25f;
        text( item.word( 1 ), { point.x + along.x * start, point.y + along.y * start }, vertical, style, Role::Label );
        label_shape( shape, point, along, h, h / 2 );
    }
    remember();

    for ( Node p = item.first(); p; p = p.next() )
        if ( p.name() == "property" && p.word( 1 ) != "Intersheetrefs" && p.word( 1 ) != "Intersheet References" )
            field( p, nullptr, Role::Note, p.word( 2 ) );
}

// A net class flag: a short stem with a sign and its fields.
void Builder::flag( Node item ) {
    const auto at = item.find( "at" );
    const float angle = at.value( 3 ) * PI / 180.0f;
    const float length = item.find( "length" ).value( 1 );
    const Point from{ at.value( 1 ), at.value( 2 ) };
    const Point up{ -std::round( std::sin( angle ) ), -std::round( std::cos( angle ) ) };
    const Point to{ from.x + up.x * length, from.y + up.y * length };

    line( from, to, Role::Note );
    out_.dots.push_back( { to, 0.4f, Role::Note } );

    for ( Node p = item.first(); p; p = p.next() )
        if ( p.name() == "property" ) field( p, nullptr, Role::Note, p.word( 2 ) );
}

void Builder::sheet( Node item ) {
    const auto at = item.find( "at" ), size = item.find( "size" );
    const Point a{ at.value( 1 ), at.value( 2 ) };
    const Point b{ a.x + size.value( 1 ), a.y + size.value( 2 ) };
    path( { a, { b.x, a.y }, b, { a.x, b.y }, a }, Role::Sheet, 0.25f, {} );

    Sheet result;
    result.box.add( a );
    result.box.add( b );
    result.uuid = std::string( item.find( "uuid" ).word( 1 ) );

    for ( Node p = item.first(); p; p = p.next() ) {
        if ( p.name() == "pin" ) label( p );
        if ( p.name() != "property" ) continue;

        if ( is_sheet_name( p ) ) {
            result.name = std::string( p.word( 2 ) );
            field( p, nullptr, Role::Sheet, p.word( 2 ) );
        } else if ( is_sheet_file( p ) ) {
            result.file = std::string( p.word( 2 ) );
            field( p, nullptr, Role::Note, "File: " + result.file );
        } else {
            field( p, nullptr, Role::Note, p.word( 2 ) );
        }
    }

    out_.sheets.push_back( std::move( result ) );
}

void Builder::text_box( Node item ) {
    const auto at = item.find( "at" ), size = item.find( "size" ), margins = item.find( "margins" );
    Box box;
    box.add( Point{ at.value( 1 ), at.value( 2 ) } );
    box.add( Point{ at.value( 1 ) + size.value( 1 ), at.value( 2 ) + size.value( 2 ) } );

    const auto stroke = item.find( "stroke" );
    if ( stroke.find( "width" ).value( 1 ) >= 0 )
        path( { { box.x0, box.y0 }, { box.x1, box.y0 }, { box.x1, box.y1 }, { box.x0, box.y1 }, { box.x0, box.y0 } },
            Role::Note, stroke.find( "width" ).value( 1 ), stroke.find( "type" ).word( 1 ) );

    const auto style = style_of( item );
    const bool vertical = is_vertical( at.value( 3 ) );
    const float left = margins ? margins.value( 1 ) : style.height * 0.75f;
    const float top = margins ? margins.value( 2 ) : style.height * 0.75f;
    const float right = margins ? margins.value( 3 ) : left;
    const float bottom = margins ? margins.value( 4 ) : top;
    const Box inner{ box.x0 + left, box.y0 + top, box.x1 - right, box.y1 - bottom };
    const float room = ( vertical ? inner.height() : inner.width() ) / style.height;

    // Break lines between words where the box ends.
    int ignored = 0;
    const auto source = printable( resolve( item.word( 1 ) ), ignored );
    std::string wrapped, row, word;
    const auto put = [&]( char after ) {
        if ( !row.empty() && text_width( row + " " + word ) > room ) {
            wrapped += row + '\n';
            row = word;
        } else {
            row += ( row.empty() ? "" : " " ) + word;
        }

        word.clear();
        if ( after == '\n' ) {
            wrapped += row + '\n';
            row.clear();
        }
    };

    for ( const char c : source ) {
        if ( c == ' ' || c == '\n' ) put( c );
        else word += c;
    }
    put( ' ' );
    wrapped += row;

    const auto middle = inner.center();
    Point anchor = middle;
    if ( vertical ) {
        anchor.y = style.across < 0 ? inner.y1 : style.across > 0 ? inner.y0 : middle.y;
        anchor.x = style.down < 0 ? inner.x0 : style.down > 0 ? inner.x1 : middle.x;
    } else {
        anchor.x = style.across < 0 ? inner.x0 : style.across > 0 ? inner.x1 : middle.x;
        anchor.y = style.down < 0 ? inner.y0 : style.down > 0 ? inner.y1 : middle.y;
    }

    text( wrapped, anchor, vertical, style, Role::Note );
}

void Builder::table( Node item ) {
    for ( Node cell = item.find( "cells" ).first(); cell; cell = cell.next() )
        if ( cell.name() == "table_cell" ) {
            const auto span = cell.find( "span" );
            if ( !span || ( span.value( 1 ) > 0 && span.value( 2 ) > 0 ) ) text_box( cell );
        }
}


void Builder::page( Node root ) {
    constexpr struct {
        const char* name;
        float w, h;
    } PAPERS[] = { { "A5", 210, 148 }, { "A4", 297, 210 }, { "A3", 420, 297 }, { "A2", 594, 420 },
        { "A1", 841, 594 }, { "A0", 1189, 841 }, { "A", 279.4f, 215.9f }, { "B", 431.8f, 279.4f },
        { "C", 558.8f, 431.8f }, { "D", 863.6f, 558.8f }, { "E", 1117.6f, 863.6f },
        { "USLetter", 279.4f, 215.9f }, { "USLegal", 355.6f, 215.9f }, { "USLedger", 431.8f, 279.4f } };

    const auto paper = root.find( "paper" );
    float w = 297, h = 210;
    for ( const auto& p : PAPERS )
        if ( paper.word( 1 ) == p.name ) w = p.w, h = p.h;
    if ( paper.word( 1 ) == "User" ) w = paper.value( 2 ), h = paper.value( 3 );
    if ( paper.flag( "portrait" ) ) std::swap( w, h );

    out_.page = { 0, 0, w, h };

    const auto block = root.find( "title_block" );
    int ignored = 0;
    out_.title = printable( block.find( "title" ).word( 1 ), ignored );
    out_.date = printable( block.find( "date" ).word( 1 ), ignored );
    out_.revision = printable( block.find( "rev" ).word( 1 ), ignored );
    out_.company = printable( block.find( "company" ).word( 1 ), ignored );
    names_ = { { "TITLE", out_.title }, { "ISSUE_DATE", out_.date }, { "REVISION", out_.revision },
        { "COMPANY", out_.company } };

    for ( Node c = block.first(); c; c = c.next() )
        if ( c.name() == "comment" ) names_["COMMENT" + std::string( c.word( 1 ) )] = std::string( c.word( 2 ) );
}

void Builder::element( Node item ) {
    const auto name = item.name();
    const auto same = []( float x, float y ) { return Point{ x, y }; };
    const auto spot = [&] {
        const auto at = item.find( "at" );
        return Point{ at.value( 1 ), at.value( 2 ) };
    };

    if ( name == "wire" || name == "bus" ) {
        const bool bus = name == "bus";
        const auto stroke = item.find( "stroke" );
        Node before;
        const size_t first = out_.wires.size();

        for ( Node p = item.find( "pts" ).first(); p; p = p.next() ) {
            if ( p.name() != "xy" ) continue;
            if ( before ) {
                const Wire wire{ { before.value( 1 ), before.value( 2 ) }, { p.value( 1 ), p.value( 2 ) }, bus, true, item.position() };
                out_.wires.push_back( wire );
                const float width = stroke.find( "width" ).value( 1 );
                line( wire.a, wire.b, bus ? Role::Bus : Role::Wire, width > 0 ? width : bus ? 0.3048f : 0,
                    stroke.find( "type" ).word( 1 ) );
            }
            before = p;
        }
        for ( size_t i = first; out_.wires.size() - first > 1 && i < out_.wires.size(); ++i ) out_.wires[i].plain = false;
    } else if ( name == "junction" ) {
        const float diameter = item.find( "diameter" ).value( 1 );
        out_.junctions.push_back( { spot(), item.position() } );
        out_.dots.push_back( { spot(), diameter > 0 ? diameter / 2 : 0.4572f, Role::Wire } );
    } else if ( name == "no_connect" ) {
        const auto p = spot();
        const float r = 0.6f;
        out_.no_connects.push_back( { p, item.position() } );
        line( { p.x - r, p.y - r }, { p.x + r, p.y + r }, Role::Mark );
        line( { p.x - r, p.y + r }, { p.x + r, p.y - r }, Role::Mark );
    } else if ( name == "bus_entry" ) {
        const auto a = spot();
        const auto size = item.find( "size" );
        const Point b{ a.x + size.value( 1 ), a.y + size.value( 2 ) };
        out_.bus_entries.push_back( a );
        out_.bus_entries.push_back( b );
        line( a, b, Role::Wire );
    } else if ( name == "label" || name == "global_label" || name == "hierarchical_label" ) {
        label( item );
    } else if ( name == "netclass_flag" || name == "directive_label" ) {
        const Node at = item.find( "at" );
        out_.flags.push_back( { { at.value( 1 ), at.value( 2 ) }, item.position() } );
        flag( item );
    } else if ( name == "symbol" ) {
        symbol( item );
    } else if ( name == "sheet" ) {
        sheet( item );
    } else if ( name == "text" ) {
        const auto at = item.find( "at" );
        const auto style = style_of( item );
        const bool vertical = is_vertical( at.value( 3 ) );
        const float lift = style.down > 0 ? style.height * NOTE_LIFT : 0;
        Point place = spot();
        ( vertical ? place.x : place.y ) -= lift;
        text( item.word( 1 ), place, vertical, style, Role::Note );
    } else if ( name == "text_box" ) {
        text_box( item );
    } else if ( name == "table" ) {
        table( item );
    } else if ( name == "rule_area" ) {
        for ( Node p = item.first(); p; p = p.next() )
            if ( p.list() ) shape( p, Role::Note, same );
        const Node pts = item.find( "polyline" ).find( "pts" );
        std::vector<Point> corners;
        for ( Node p = pts.first(); p; p = p.next() )
            if ( p.name() == "xy" ) corners.push_back( { p.value( 1 ), p.value( 2 ) } );
        for ( size_t i = 0; i < corners.size(); ++i ) out_.rule_edges.push_back( { corners[i], corners[( i + 1 ) % corners.size()] } );
    } else if ( name == "bus_alias" ) {
        auto& members = out_.aliases[std::string( item.word( 1 ) )];
        for ( Node m = item.find( "members" ).at( 1 ); m; m = m.next() ) members.push_back( std::string( m.text() ) );
    } else if ( name == "image" ) {
        missing( "picture" );
    } else if ( !shape( item, Role::Note, same ) ) {
        // Everything below is known and has nothing to draw.
        constexpr std::string_view SILENT[] = { "version", "generator", "generator_version", "uuid", "paper",
            "title_block", "lib_symbols", "sheet_instances", "symbol_instances", "embedded_fonts",
            "embedded_files", "group", "property" };
        if ( item.list() && std::find( std::begin( SILENT ), std::end( SILENT ), name ) == std::end( SILENT ) )
            missing( std::string( name ) );
    }
}

void Builder::build( Node root ) {
    for ( Node item = root.find( "lib_symbols" ).first(); item; item = item.next() )
        if ( item.name() == "symbol" ) library_[std::string( item.word( 1 ) )] = item;

    out_.uuid = std::string( root.find( "uuid" ).word( 1 ) );
    if ( path_.empty() ) path_ = "/" + out_.uuid;

    page( root );
    for ( Node item = root.first().next(); item; item = item.next() ) element( item );

    // The view fits the drawing itself, not an almost empty page. One lost
    // line far away must not make everything else too small to see.
    const Box around = out_.page.grown( 2 * std::max( out_.page.width(), out_.page.height() ) );
    const auto fit = [&]( const Box& box ) {
        if ( around.contains( { box.x0, box.y0 } ) && around.contains( { box.x1, box.y1 } ) ) out_.extent.add( box );
        else ++out_.outside;
    };

    for ( const auto& l : out_.lines ) {
        Box box;
        box.add( l.a );
        box.add( l.b );
        fit( box );
    }
    for ( const auto& t : out_.texts ) fit( t.box() );
    for ( const auto& d : out_.dots ) fit( Box{ d.center.x, d.center.y, d.center.x, d.center.y }.grown( d.radius ) );
    if ( out_.extent.empty() ) out_.extent = out_.page;
}

} // namespace


const char* Schematic::load( std::string text, const std::string& path, const Uses* shared ) {
    *this = {};

    if ( text.rfind( "EESchema", 0 ) == 0 ) return "KiCad 5 or older: save it once in a newer KiCad";

    Tree tree;
    if ( const char* error = tree.parse( std::move( text ) ) ) return error;

    const auto root = tree.root();
    if ( root.name() == "kicad_pcb" ) return "This is a board, RIZZISTA opens schematics";
    if ( root.name() == "kicad_symbol_lib" ) return "This is a parts library, not a schematic";
    if ( root.name() != "kicad_sch" ) return "This is not a KiCad schematic";

    newer_format = root.find( "version" ).word( 1 ) > NEWEST_FORMAT;
    power_by_pin = root.find( "version" ).word( 1 ) <= KICAD_7_FORMAT;

    uses = read_uses( root );
    Builder( *this, path, shared && !shared->empty() ? *shared : uses ).build( root );
    return nullptr;
}

} // namespace pocketos::koper
