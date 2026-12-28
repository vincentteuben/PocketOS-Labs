//
//  PocketOS Labs - YUANA - a small brush
//

// Includes
#include "paint.h"
#include <algorithm>
#include <cmath>

namespace yuana {
namespace {

struct Box {
    float left, top, right, bottom;
};

Box box( const Shape& s ) {
    if ( s.type == Shape::Oval ) {
        const float r = std::max( s.c, s.d );
        return { s.a - r, s.b - r, s.a + r, s.b + r };
    }
    if ( s.type == Shape::Bone )
        return { std::min( s.a - s.c, s.d - s.f ), std::min( s.b - s.c, s.e - s.f ),
            std::max( s.a + s.c, s.d + s.f ), std::max( s.b + s.c, s.e + s.f ) };

    Box result{ 1e9f, 1e9f, -1e9f, -1e9f };
    for ( const auto& p : s.points )
        result = { std::min( result.left, p.x - s.a ), std::min( result.top, p.y - s.a ),
            std::max( result.right, p.x + s.a ), std::max( result.bottom, p.y + s.a ) };
    return result;
}

float nearest( const Shapes& shapes, const std::vector<Box>& boxes, float x, float y, float reach ) {
    float best = 1e9f;
    for ( size_t i = 0; i < shapes.size(); ++i ) {
        const auto& b = boxes[i];
        if ( x < b.left - reach || x > b.right + reach || y < b.top - reach || y > b.bottom + reach ) continue;
        best = std::min( best, shapes[i].distance( x, y ) );
    }
    return best;
}

std::vector<Box> boxes_of( const Shapes& shapes ) {
    std::vector<Box> result;
    for ( const auto& shape : shapes ) result.push_back( box( shape ) );
    return result;
}

} // namespace


uint16_t rgb565( Color c ) {
    return uint16_t( ( c.r >> 3 ) << 11 | ( c.g >> 2 ) << 5 | c.b >> 3 );
}

Shape oval( float x, float y, float rx, float ry, float degrees ) {
    Shape s;
    s.type = Shape::Oval;
    s.a = x, s.b = y, s.c = rx, s.d = ry;
    s.e = std::cos( degrees * 0.0174533f );
    s.f = std::sin( degrees * 0.0174533f );
    return s;
}

Shape bone( float x0, float y0, float r0, float x1, float y1, float r1 ) {
    Shape s;
    s.type = Shape::Bone;
    s.a = x0, s.b = y0, s.c = r0, s.d = x1, s.e = y1, s.f = r1;
    return s;
}

Shape poly( std::vector<Point> points, float round ) {
    Shape s;
    s.type = Shape::Poly;
    s.points = std::move( points );
    s.a = round;
    return s;
}

Shapes line( const std::vector<Point>& points, float first, float last ) {
    Shapes result;
    const float parts = float( points.size() - 1 );
    for ( size_t i = 0; i + 1 < points.size(); ++i )
        result.push_back( bone( points[i].x, points[i].y, first + ( last - first ) * float( i ) / parts,
            points[i + 1].x, points[i + 1].y, first + ( last - first ) * float( i + 1 ) / parts ) );
    return result;
}

float Shape::distance( float x, float y ) const {
    if ( type == Oval ) {
        const float dx = x - a, dy = y - b;
        const float px = ( dx * e + dy * f ) / c, py = ( dy * e - dx * f ) / d;
        const float k = std::sqrt( px * px + py * py );
        const float qx = px / c, qy = py / d, g = std::sqrt( qx * qx + qy * qy );
        return g < 1e-6f ? -std::min( c, d ) : k * ( k - 1 ) / g;
    }

    if ( type == Bone ) {
        const float bx = d - a, by = e - b, px = x - a, py = y - b;
        const float length = bx * bx + by * by;
        const float t = length > 0 ? std::clamp( ( px * bx + py * by ) / length, 0.0f, 1.0f ) : 0;
        return std::hypot( px - bx * t, py - by * t ) - ( c + ( f - c ) * t );
    }

    // Nearest edge, and the crossings tell whether this is inside.
    float best = 1e18f;
    bool in = false;
    for ( size_t i = 0, j = points.size() - 1; i < points.size(); j = i++ ) {
        const Point p = points[i], q = points[j];
        const float ex = q.x - p.x, ey = q.y - p.y, wx = x - p.x, wy = y - p.y;
        const float size = ex * ex + ey * ey;
        const float t = size > 0 ? std::clamp( ( wx * ex + wy * ey ) / size, 0.0f, 1.0f ) : 0;
        const float dx = wx - ex * t, dy = wy - ey * t;
        best = std::min( best, dx * dx + dy * dy );
        if ( ( p.y > y ) != ( q.y > y ) && x < ex * ( y - p.y ) / ey + p.x ) in = !in;
    }
    return ( in ? -std::sqrt( best ) : std::sqrt( best ) ) - a;
}

Canvas::Canvas( float left, float top, float right, float bottom, float scale ) : scale_( scale ) {
    // Start on a whole pixel, so that tiles of the same scale join exactly.
    picture_.left = int( std::floor( left * scale ) );
    picture_.top = int( std::floor( top * scale ) );
    picture_.w = std::max( 1, int( std::ceil( right * scale ) ) - picture_.left );
    picture_.h = std::max( 1, int( std::ceil( bottom * scale ) ) - picture_.top );
    left_ = float( picture_.left ) / scale;
    top_ = float( picture_.top ) / scale;
    picture_.pixels.assign( size_t( picture_.w ) * size_t( picture_.h ), 0 );
}

void Canvas::fill( const Shapes& shapes, Color color, float grow, const Shapes* inside ) {
    fill( shapes, color, color, grow, inside );
}

void Canvas::fill( const Shapes& shapes, Color above, Color below, float grow, const Shapes* inside ) {
    if ( shapes.empty() ) return;
    const auto boxes = boxes_of( shapes );
    const auto borders = inside ? boxes_of( *inside ) : std::vector<Box>{};
    Box all = boxes[0];
    for ( const auto& b : boxes )
        all = { std::min( all.left, b.left ), std::min( all.top, b.top ), std::max( all.right, b.right ),
            std::max( all.bottom, b.bottom ) };

    const float reach = grow + 1.5f / scale_;
    const int x0 = std::max( 0, int( ( all.left - reach - left_ ) * scale_ ) );
    const int y0 = std::max( 0, int( ( all.top - reach - top_ ) * scale_ ) );
    const int x1 = std::min( picture_.w - 1, int( ( all.right + reach - left_ ) * scale_ ) );
    const int y1 = std::min( picture_.h - 1, int( ( all.bottom + reach - top_ ) * scale_ ) );

    for ( int row = y0; row <= y1; ++row ) {
        const float y = ( float( row ) + 0.5f ) / scale_ + top_;
        const float t = std::clamp( ( y - all.top ) / std::max( 1.0f, all.bottom - all.top ), 0.0f, 1.0f );
        const float r = float( above.r ) + float( below.r - above.r ) * t;
        const float g = float( above.g ) + float( below.g - above.g ) * t;
        const float b = float( above.b ) + float( below.b - above.b ) * t;
        const float a = float( above.a ) + float( below.a - above.a ) * t;

        for ( int column = x0; column <= x1; ++column ) {
            const float x = ( float( column ) + 0.5f ) / scale_ + left_;
            float cover = std::clamp( 0.5f - ( nearest( shapes, boxes, x, y, reach ) - grow ) * scale_, 0.0f, 1.0f );
            if ( cover > 0 && inside )
                cover = std::min( cover, std::clamp( 0.5f - nearest( *inside, borders, x, y, 2 ) * scale_, 0.0f, 1.0f ) );
            if ( cover <= 0 ) continue;

            const float alpha = cover * a / 255, keep = 1 - alpha;
            uint32_t& pixel = picture_.pixels[size_t( row ) * size_t( picture_.w ) + size_t( column )];
            const auto mix = [&]( float colour, int shift ) {
                return uint32_t( colour * alpha + float( pixel >> shift & 255 ) * keep + 0.5f ) << shift;
            };
            pixel = mix( r, 0 ) | mix( g, 8 ) | mix( b, 16 ) | mix( 255, 24 );
        }
    }
}

Picture Canvas::take() { return std::move( picture_ ); }

void draw( const Target& target, const Picture& picture, int x, int y, bool mirror, int alpha ) {
    x += mirror ? -picture.left - picture.w : picture.left;
    y += picture.top;
    const int first = std::max( 0, -x ), last = std::min( picture.w, target.w - x );
    if ( first >= last || alpha <= 0 ) return;

    for ( int row = std::max( 0, -y ); row < std::min( picture.h, target.h - y ); ++row ) {
        const uint32_t* source = picture.pixels.data() + size_t( row ) * size_t( picture.w );
        uint16_t* out = target.pixels + size_t( y + row ) * size_t( target.w ) + x;

        for ( int column = first; column < last; ++column ) {
            uint32_t p = source[mirror ? picture.w - 1 - column : column];
            if ( !( p >> 24 ) ) continue;
            if ( alpha < 255 ) {
                const uint32_t part = uint32_t( alpha + 1 );
                p = ( ( p & 0xff00ff ) * part >> 8 & 0xff00ff ) | ( ( p >> 8 & 0xff00ff ) * part & 0xff00ff00 );
            }

            const uint32_t keep = 255 - ( p >> 24 );
            uint32_t r = p & 255, g = p >> 8 & 255, b = p >> 16 & 255;
            if ( keep ) {
                const uint32_t old = out[column];
                r += ( ( ( old >> 11 ) * 527 + 23 ) >> 6 ) * keep / 255;
                g += ( ( ( old >> 5 & 63 ) * 259 + 33 ) >> 6 ) * keep / 255;
                b += ( ( ( old & 31 ) * 527 + 23 ) >> 6 ) * keep / 255;
            }
            out[column] = uint16_t( ( std::min( r, 255u ) >> 3 ) << 11 | ( std::min( g, 255u ) >> 2 ) << 5 |
                std::min( b, 255u ) >> 3 );
        }
    }
}

} // namespace yuana
