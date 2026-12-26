//
//  PocketOS Labs - RIZZISTA - ink
//

// Includes
#include "ink.h"
#include "pocketos/resource.h"

#include <algorithm>
#include <cmath>

namespace pocketos::koper {

void Ink::resize( int width, int height ) {
    if ( width == width_ && height == height_ ) return;
    width_ = std::max( width, 0 );
    height_ = std::max( height, 0 );
    mask_.assign( size_t( width_ ) * size_t( height_ ), 0 );
    sums_.assign( size_t( width_ + 2 ) * size_t( height_ ), 0 );
    used_x0_ = used_y0_ = used_x1_ = used_y1_ = 0;
}

void Ink::clear() {
    for ( int y = used_y0_; y < used_y1_; ++y ) std::fill_n( mask_.begin() + long( y ) * width_ + used_x0_, used_x1_ - used_x0_, uint8_t( 0 ) );
    used_x0_ = used_y0_ = used_x1_ = used_y1_ = 0;
}

void Ink::grow( int x0, int y0, int x1, int y1 ) {
    if ( x0 >= x1 || y0 >= y1 ) return;
    const bool none = used_x0_ >= used_x1_;
    used_x0_ = none ? x0 : std::min( used_x0_, x0 );
    used_y0_ = none ? y0 : std::min( used_y0_, y0 );
    used_x1_ = none ? x1 : std::max( used_x1_, x1 );
    used_y1_ = none ? y1 : std::max( used_y1_, y1 );
}

void Ink::cover( int x, int y, float amount ) {
    auto& m = mask_[size_t( y ) * size_t( width_ ) + size_t( x )];
    m = std::max( m, uint8_t( std::min( amount, 1.0f ) * 255 + 0.5f ) );
}

// Visits every pixel that a thick line touches, with the part of it that is covered.
template <typename Use> void Ink::each_pixel( Point a, Point b, float width, Use use ) {
    const float radius = width / 2, reach = radius + 1;
    const float x0 = std::min( a.x, b.x ) - reach, x1 = std::max( a.x, b.x ) + reach, y0 = std::min( a.y, b.y ) - reach, y1 = std::max( a.y, b.y ) + reach;
    if ( !( x1 > 0 && y1 > 0 && x0 < float( width_ ) && y0 < float( height_ ) ) ) return;
    const float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
    const int top = std::max( 0, int( std::floor( std::max( y0, 0.0f ) ) ) ), bottom = std::min( height_, int( std::ceil( std::min( y1, float( height_ ) ) ) ) );

    for ( int y = top; y < bottom; ++y ) {
        const float py = float( y ) + 0.5f;
        // The part of the line that is near this row.
        float from = 0, to = 1;
        if ( std::fabs( dy ) > 1e-6f ) {
            const float t0 = ( py - reach - a.y ) / dy, t1 = ( py + reach - a.y ) / dy;
            from = std::max( 0.0f, std::min( t0, t1 ) );
            to = std::min( 1.0f, std::max( t0, t1 ) );
            if ( from > to ) continue;
        }
        const float xa = a.x + from * dx, xb = a.x + to * dx;
        const int left = int( std::floor( std::clamp( std::min( xa, xb ) - reach, 0.0f, float( width_ ) ) ) );
        const int right = int( std::ceil( std::clamp( std::max( xa, xb ) + reach, 0.0f, float( width_ ) ) ) );
        for ( int x = left; x < right; ++x ) {
            const float px = float( x ) + 0.5f;
            const float t = length > 0 ? std::clamp( ( ( px - a.x ) * dx + ( py - a.y ) * dy ) / length, 0.0f, 1.0f ) : 0;
            const float ex = a.x + t * dx - px, ey = a.y + t * dy - py, square = ex * ex + ey * ey;
            if ( square >= ( radius + 0.5f ) * ( radius + 0.5f ) ) continue;
            use( x, y, radius > 0.5f && square <= ( radius - 0.5f ) * ( radius - 0.5f ) ? 1.0f : std::min( 1.0f, radius + 0.5f - std::sqrt( square ) ) );
        }
        grow( left, y, right, y + 1 );
    }
}

void Ink::stroke( Point a, Point b, float width ) {
    // A line never gets thinner than a pixel, because it would fade away.
    each_pixel( a, b, std::max( width, 1.0f ), [this]( int x, int y, float amount ) { cover( x, y, amount ); } );
}

void Ink::hole( Point a, Point b, float width ) {
    each_pixel( a, b, width, [this]( int x, int y, float amount ) {
        auto& m = mask_[size_t( y ) * size_t( width_ ) + size_t( x )];
        m = std::min( m, uint8_t( ( 1 - amount ) * 255 + 0.5f ) );
    } );
}


void Ink::begin_area() {
    area_x0_ = width_;
    area_y0_ = height_;
    area_x1_ = area_y1_ = 0;
    open_ = false;
}

void Ink::corner( Point p ) {
    if ( open_ ) edge( last_, p );
    else first_ = p;
    last_ = p;
    open_ = true;
}

// Adds the change in cover that one side makes. Every row then holds, from left
// to right, how much of a pixel lies to the right of all sides together.
void Ink::edge( Point a, Point b ) {
    if ( a.y == b.y ) return;
    const float direction = a.y < b.y ? 1.0f : -1.0f;
    if ( a.y > b.y ) std::swap( a, b );
    if ( b.y <= 0 || a.y >= float( height_ ) ) return;
    const float slope = ( b.x - a.x ) / ( b.y - a.y );
    if ( a.y < 0 ) a = { a.x - a.y * slope, 0 };
    if ( b.y > float( height_ ) ) b = { b.x - ( b.y - float( height_ ) ) * slope, float( height_ ) };

    const int top = int( a.y ), bottom = std::min( height_, int( std::ceil( b.y ) ) );
    area_y0_ = std::min( area_y0_, top );
    area_y1_ = std::max( area_y1_, bottom );
    float x = a.x;
    for ( int y = top; y < bottom; ++y ) {
        const float from = std::max( a.y, float( y ) ), to = std::min( b.y, float( y + 1 ) ), part = to - from;
        const float next = x + slope * part;
        // Beside the screen the exact place does not matter.
        const float limit = float( width_ );
        const float left = std::clamp( std::min( x, next ), 0.0f, limit ), right = std::clamp( std::max( x, next ), 0.0f, limit );
        x = next;
        if ( part <= 0 ) continue;
        float* row = &sums_[size_t( y ) * size_t( width_ + 2 )];
        const float amount = part * direction;
        const int first = int( left ), last = int( right );
        area_x0_ = std::min( area_x0_, first );
        area_x1_ = std::max( area_x1_, last + 1 );
        if ( first == last ) {
            const float middle = ( left + right ) / 2 - float( first );
            row[first] += amount * ( 1 - middle );
            row[first + 1] += amount * middle;
        } else {
            // Slanted over several pixels.
            const float each = amount / ( right - left );
            const float in = float( first + 1 ) - left;
            row[first] += each * in * in / 2;
            float before = each * in * in / 2, total = each * in;
            for ( int i = first + 1; i < last; ++i ) {
                const float now = total + each / 2;
                row[i] += now - before;
                before = now;
                total += each;
            }
            const float out = right - float( last );
            const float now = total + each * out * ( 1 - out / 2 );
            row[last] += now - before;
            row[last + 1] += amount - now;
        }
    }
}

void Ink::close_loop() {
    if ( open_ ) edge( last_, first_ );
    open_ = false;
}

void Ink::end_area( bool holes ) {
    close_loop();
    const int right = width_;
    for ( int y = area_y0_; y < area_y1_; ++y ) {
        float* row = &sums_[size_t( y ) * size_t( width_ + 2 )];
        uint8_t* out = &mask_[size_t( y ) * size_t( width_ )];
        float sum = 0;
        for ( int x = area_x0_; x < std::min( area_x1_ + 1, right ); ++x ) {
            sum += row[x];
            row[x] = 0;
            // Every outline adds 1 or takes 1 away. An even number is outside.
            const float all = std::fabs( sum );
            const float amount = holes ? std::fabs( all - 2 * std::round( all / 2 ) ) : std::min( all, 1.0f );
            if ( amount > 0.002f ) out[x] = std::max( out[x], uint8_t( amount * 255 + 0.5f ) );
        }
        for ( int x = right; x < std::min( area_x1_ + 2, width_ + 2 ); ++x ) row[x] = 0;
    }
    if ( area_y0_ < area_y1_ ) grow( area_x0_, area_y0_, std::min( area_x1_ + 1, width_ ), area_y1_ );
}


void Ink::text( const std::string& value, Point at, float height, float width, float angle, bool mirrored, float weight ) {
    const auto& font = pocket_os_system_font();
    const auto& atlas = *font.atlas;
    if ( atlas.format != PocketOSSurfaceFormat::Mask2Bpp || !( height > 0 ) || !( width > 0 ) || value.empty() ) return;

    // The box of the letters, with room for tails and accents.
    const float cos = std::cos( angle ), sin = std::sin( angle );
    const float cell = height * CELL_PER_CAPITAL, above = height * 0.5f + cell / 33;
    const float half = width / 2, flip = mirrored ? -1.0f : 1.0f;
    Box box;
    for ( const float x : { -half, half } )
        for ( const float y : { -above, cell - above } ) box.add( Point{ at.x + x * cos + y * sin, at.y - x * sin + y * cos } );
    if ( !( box.x1 > 0 && box.y1 > 0 && box.x0 < float( width_ ) && box.y0 < float( height_ ) ) ) return;
    const int left = std::max( 0, int( box.x0 ) ), right = std::min( width_, int( box.x1 ) + 1 ), top = std::max( 0, int( box.y0 ) ), bottom = std::min( height_, int( box.y1 ) + 1 );

    // Where each letter begins, in pixels of the font.
    std::vector<float> starts;
    std::vector<int> codes;
    float total = 0;
    for ( const char sign : value ) {
        const auto code = uint8_t( sign );
        if ( code < font.char_start || code > font.char_end ) continue;
        starts.push_back( total );
        codes.push_back( code - font.char_start );
        total += float( font.advances[code - font.char_start] );
    }
    if ( codes.empty() || total <= 0 ) return;
    starts.push_back( total );

    const auto* pixels = static_cast<const uint8_t*>( atlas.data );
    const size_t stride = ( size_t( atlas.width ) * 2 + 7 ) / 8;
    const float to_u = total / width, to_v = float( font.cell_height ) / cell;
    const int samples = to_v > 2 ? 3 : 2;
    size_t letter = 0;
    for ( int y = top; y < bottom; ++y )
        for ( int x = left; x < right; ++x ) {
            int sum = 0;
            for ( int s = 0; s < samples * samples; ++s ) {
                const float px = float( x ) + ( float( s % samples ) + 0.5f ) / float( samples ) - at.x, py = float( y ) + ( float( s / samples ) + 0.5f ) / float( samples ) - at.y;
                const float u = ( ( px * cos - py * sin ) * flip + half ) * to_u, v = ( px * sin + py * cos + above ) * to_v;
                if ( !( u >= 0 && u < total && v >= 0 && v < float( font.cell_height ) ) ) continue;
                while ( u < starts[letter] ) --letter;
                while ( u >= starts[letter + 1] ) ++letter;
                const int in = int( u - starts[letter] );
                if ( in >= font.cell_width ) continue;
                const int fx = codes[letter] % font.atlas_columns * font.cell_width + in, fy = codes[letter] / font.atlas_columns * font.cell_height + int( v );
                sum += pixels[size_t( fy ) * stride + size_t( fx ) / 4] >> ( 6 - 2 * ( fx % 4 ) ) & 3;
            }
            if ( sum ) cover( x, y, float( sum ) * weight / float( 3 * samples * samples ) );
        }
    grow( left, top, right, bottom );
}


namespace {

uint16_t mixed( uint16_t under, uint16_t over, int part ) {
    // Red and blue together, green apart; (part) is 0 to 32.
    const uint32_t a = ( under | uint32_t( under ) << 16 ) & 0x07e0f81f, b = ( over | uint32_t( over ) << 16 ) & 0x07e0f81f;
    const uint32_t c = ( a + ( ( ( b - a ) * uint32_t( part ) ) >> 5 ) ) & 0x07e0f81f;
    return uint16_t( c | c >> 16 );
}

} // namespace

uint16_t mix( uint16_t under, uint16_t over, int part ) { return mixed( under, over, ( part * 33 ) >> 8 ); }

void Ink::lay( std::vector<uint16_t>& picture, uint16_t color, int strength ) const {
    for ( int y = used_y0_; y < used_y1_; ++y ) {
        const uint8_t* m = &mask_[size_t( y ) * size_t( width_ )];
        uint16_t* out = &picture[size_t( y ) * size_t( width_ )];
        for ( int x = used_x0_; x < used_x1_; ++x )
            if ( m[x] ) {
                const int part = ( m[x] * strength + 1016 ) >> 11; // To 0..32.
                out[x] = part >= 32 ? color : mixed( out[x], color, part );
            }
    }
}

void Ink::lay( std::vector<uint16_t>& picture, uint16_t color, uint16_t other, const std::vector<uint8_t>& below, int strength ) const {
    for ( int y = used_y0_; y < used_y1_; ++y )
        for ( int x = used_x0_; x < used_x1_; ++x ) {
            const size_t i = size_t( y ) * size_t( width_ ) + size_t( x );
            if ( mask_[i] ) picture[i] = mixed( picture[i], below[i] > 127 ? color : other, ( mask_[i] * strength + 1016 ) >> 11 );
        }
}

} // namespace pocketos::koper
