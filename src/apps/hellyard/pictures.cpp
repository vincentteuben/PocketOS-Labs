//
//  PocketOS Labs - HELLYARD - what was made in Blender
//

// Includes
#include "pictures.h"
#include <cstring>
#include <unordered_map>

namespace hellyard {

namespace {

// -- JPEG. Only what our own pictures need: baseline, eight bits, three colours.

struct Bits { // The stream of codes. After its end come zeroes, so that damage never reads too far.
    const uint8_t *at, *end;
    uint32_t held = 0;
    int count = 0;

    void more( int n ) {
        while ( count < n ) {
            uint32_t next = 0;
            if ( at < end ) {
                next = *at;
                if ( next != 255 ) ++at;
                else if ( at + 1 < end && at[1] == 0 ) at += 2;
                else next = 0, at = end; // A marker: the picture is over.
            }
            held = held << 8 | next, count += 8;
        }
    }
    int look( int n ) { return more( n ), int( held >> ( count - n ) & ( ( 1u << n ) - 1 ) ); }
    int take( int n ) {
        if ( !n ) return 0;
        const int v = look( n );
        return count -= n, v;
    }
    int number( int n ) { // A number of n bits; the lower half of them is below zero.
        const int v = take( n );
        return n && v < 1 << ( n - 1 ) ? v - ( 1 << n ) + 1 : v;
    }
};

struct Codes {
    uint8_t length[512]{}, value[512]{}; // For codes of at most nine bits.
    int first[18]{}, from[18]{}, last[18]{};
    uint8_t values[256]{};
    bool there = false;

    bool make( const uint8_t* counts, const uint8_t* all, int total ) {
        std::memcpy( values, all, size_t( total ) );
        std::memset( length, 0, sizeof length );
        int code = 0, k = 0;
        for ( int n = 1; n <= 16; ++n ) {
            first[n] = code, from[n] = k;
            for ( int i = 0; i < counts[n - 1]; ++i, ++code, ++k )
                if ( n <= 9 )
                    for ( int fill = 0; fill < 1 << ( 9 - n ); ++fill ) {
                        const int at = code << ( 9 - n ) | fill;
                        if ( at >= 512 ) return false;
                        length[at] = uint8_t( n ), value[at] = values[k];
                    }
            if ( code > 1 << n ) return false;
            last[n] = code, code <<= 1;
        }
        return there = true;
    }
    int read( Bits& bits ) const {
        const int quick = bits.look( 9 );
        if ( length[quick] ) return bits.count -= length[quick], value[quick];
        const int all = bits.look( 16 );
        for ( int n = 10; n <= 16; ++n ) {
            const int code = all >> ( 16 - n );
            if ( code < last[n] && code >= first[n] ) return bits.count -= n, values[from[n] + code - first[n]];
        }
        return bits.count -= 16, -1;
    }
};

// Eight numbers of waves into eight heights.
inline void waves( float* p, int s ) {
    constexpr float A = .98078528f, B = .92387953f, C = .83146961f, D = .70710678f, E = .55557023f, F = .38268343f, G = .19509032f;
    const float x0 = p[0], x1 = p[s], x2 = p[2 * s], x3 = p[3 * s], x4 = p[4 * s], x5 = p[5 * s], x6 = p[6 * s], x7 = p[7 * s];
    const float a = ( x0 + x4 ) * D, b = ( x0 - x4 ) * D, c = x2 * B + x6 * F, d = x2 * F - x6 * B;
    const float e0 = a + c, e1 = b + d, e2 = b - d, e3 = a - c;
    const float o0 = x1 * A + x3 * C + x5 * E + x7 * G, o1 = x1 * C - x3 * G - x5 * A - x7 * E, o2 = x1 * E - x3 * A + x5 * G + x7 * C, o3 = x1 * G - x3 * E + x5 * C - x7 * A;
    p[0] = ( e0 + o0 ) * .5f, p[7 * s] = ( e0 - o0 ) * .5f, p[s] = ( e1 + o1 ) * .5f, p[6 * s] = ( e1 - o1 ) * .5f;
    p[2 * s] = ( e2 + o2 ) * .5f, p[5 * s] = ( e2 - o2 ) * .5f, p[3 * s] = ( e3 + o3 ) * .5f, p[4 * s] = ( e3 - o3 ) * .5f;
}

constexpr uint8_t ZIGZAG[64]{ 0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63 };

struct Part { // One of the three: how light, how blue, how red.
    int id = 0, across = 1, down = 1, table = 0, dc = 0, ac = 0, before = 0, wide = 0;
    std::vector<uint8_t> level;
};

bool read_block( Bits& bits, Part& part, const float* table, const Codes& dc, const Codes& ac, int left, int top ) {
    float p[64]{};
    const int size = dc.read( bits );
    if ( size < 0 || size > 11 ) return false;
    part.before = std::clamp( part.before + bits.number( size ), -32768, 32767 );
    p[0] = float( part.before ) * table[0];
    bool flat = true;
    for ( int k = 1; k < 64; ++k ) {
        const int code = ac.read( bits );
        if ( code < 0 ) return false;
        const int n = code & 15, skip = code >> 4;
        if ( !n ) {
            if ( skip < 15 ) break;
            k += 15;
            continue;
        }
        k += skip;
        if ( k > 63 ) return false;
        p[ZIGZAG[k]] = float( bits.number( n ) ) * table[k];
        flat = false;
    }
    uint8_t* out = part.level.data() + size_t( top ) * size_t( part.wide ) + size_t( left );
    if ( flat ) {
        const uint8_t v = uint8_t( hold( p[0] * .125f + 128.5f, 0, 255 ) );
        for ( int y = 0; y < 8; ++y ) std::memset( out + y * part.wide, v, 8 );
        return true;
    }
    for ( int x = 0; x < 8; ++x ) waves( p + x, 8 );
    for ( int y = 0; y < 8; ++y ) {
        waves( p + y * 8, 1 );
        for ( int x = 0; x < 8; ++x ) out[y * part.wide + x] = uint8_t( hold( p[y * 8 + x] + 128.5f, 0, 255 ) );
    }
    return true;
}

} // namespace

bool read_jpeg( const uint8_t* data, size_t size, Picture& picture ) {
    picture = {};
    if ( size < 4 || data[0] != 255 || data[1] != 0xd8 ) return false;
    float tables[4][64]{};
    std::vector<Codes> codes( 8 ); // Four for the first number of a block, four for the others.
    Part parts[3];
    int wide = 0, high = 0;
    for ( size_t at = 2; at + 4 <= size; ) {
        if ( data[at] != 255 ) return false;
        const int marker = data[at + 1];
        const size_t length = size_t( data[at + 2] << 8 | data[at + 3] );
        if ( length < 2 || at + 2 + length > size ) return false;
        const uint8_t *p = data + at + 4, *const end = data + at + 2 + length;
        at += 2 + length;
        if ( marker == 0xdb ) {
            for ( ; p < end; p += 65 ) {
                if ( *p > 3 || end - p < 65 ) return false;
                for ( int i = 0; i < 64; ++i ) tables[*p][i] = float( p[1 + i] );
            }
        } else if ( marker == 0xc4 ) {
            while ( p < end ) {
                if ( end - p < 17 || ( *p & 0xef ) > 3 ) return false;
                int total = 0;
                for ( int i = 0; i < 16; ++i ) total += p[1 + i];
                if ( total > 256 || end - p < 17 + total || !codes[size_t( ( *p >> 4 ) * 4 + ( *p & 15 ) )].make( p + 1, p + 17, total ) ) return false;
                p += 17 + total;
            }
        } else if ( marker == 0xc0 ) {
            if ( end - p != 15 || p[0] != 8 || p[5] != 3 ) return false;
            high = p[1] << 8 | p[2], wide = p[3] << 8 | p[4];
            if ( wide < 8 || high < 8 || wide > 4096 || high > 4096 ) return false;
            for ( int i = 0; i < 3; ++i ) {
                parts[i].id = p[6 + i * 3], parts[i].across = p[7 + i * 3] >> 4, parts[i].down = p[7 + i * 3] & 15, parts[i].table = p[8 + i * 3];
                if ( parts[i].table > 3 ) return false;
            }
            if ( parts[0].across != parts[0].down || parts[0].across < 1 || parts[0].across > 2 || parts[1].across != 1 || parts[1].down != 1 || parts[2].across != 1 || parts[2].down != 1 ) return false;
        } else if ( marker == 0xda ) {
            if ( !wide || end - p != 10 || p[0] != 3 ) return false;
            for ( int i = 0; i < 3; ++i ) {
                parts[i].dc = p[2 + i * 2] >> 4, parts[i].ac = p[2 + i * 2] & 15;
                if ( p[1 + i * 2] != parts[i].id || parts[i].dc > 3 || parts[i].ac > 3 || !codes[size_t( parts[i].dc )].there || !codes[size_t( 4 + parts[i].ac )].there ) return false;
            }
            const int every = parts[0].across, across = ( wide + every * 8 - 1 ) / ( every * 8 ), down = ( high + every * 8 - 1 ) / ( every * 8 );
            for ( Part& part : parts ) part.wide = across * 8 * part.across, part.level.resize( size_t( part.wide ) * size_t( down * 8 * part.down ) );
            Bits bits{ end, data + size };
            for ( int y = 0; y < down; ++y )
                for ( int x = 0; x < across; ++x )
                    for ( Part& part : parts )
                        for ( int k = 0; k < part.across * part.down; ++k )
                            if ( !read_block( bits, part, tables[part.table], codes[size_t( part.dc )], codes[size_t( 4 + part.ac )], ( x * part.across + k % part.across ) * 8, ( y * part.down + k / part.across ) * 8 ) ) return false;
            picture.wide = wide, picture.high = high;
            picture.pixels.resize( size_t( wide ) * size_t( high ) );
            const int half = every - 1;
            for ( int y = 0; y < high; ++y ) {
                const uint8_t *light = parts[0].level.data() + size_t( y ) * size_t( parts[0].wide ), *blue = parts[1].level.data() + size_t( y >> half ) * size_t( parts[1].wide ), *red = parts[2].level.data() + size_t( y >> half ) * size_t( parts[2].wide );
                uint16_t* out = picture.pixels.data() + size_t( y ) * size_t( wide );
                for ( int x = 0; x < wide; ++x ) {
                    // In whole numbers of 1/1024. A little grain, so that slopes show no steps.
                    const int l = light[x] << 10, b = blue[x >> half] - 128, r = red[x >> half] - 128;
                    static constexpr uint8_t GRAIN[4][4]{ { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
                    const int grain = GRAIN[y & 3][x & 3];
                    const auto level = [&]( int v, int most, int rough ) { return std::clamp( ( v >> 10 ) + grain * rough / 16, 0, 255 ) * most / 255; };
                    out[x] = uint16_t( level( l + 1436 * r, 31, 8 ) << 11 | level( l - 352 * b - 731 * r, 63, 4 ) << 5 | level( l + 1815 * b, 31, 8 ) );
                }
            }
            return true;
        }
    }
    return false;
}


// -- The file: a mark, a sum over the rest, how many, and then each thing with its length before it.

namespace {

struct Reader {
    const uint8_t *at, *end;
    bool good = true;
    template <class T> T get() {
        T v{};
        if ( size_t( end - at ) < sizeof( T ) ) return good = false, v;
        std::memcpy( &v, at, sizeof( T ) );
        return at += sizeof( T ), v;
    }
};

bool read_skin( const uint8_t* data, size_t size, Skin& skin ) {
    Reader r{ data, data + size };
    const float most = r.get<float>();
    const uint32_t corners = r.get<uint32_t>(), faces = r.get<uint32_t>(), glowing = r.get<uint32_t>(); // Those that glow come first.
    if ( !r.good || !( most > 0 && most < 1000 ) || corners > 65535 || faces > 65535 || size != 16 + size_t( corners ) * 10 + size_t( faces ) * 6 ) return false;
    // Corners at one place have one normal, also when their places in the picture differ.
    std::unordered_map<uint64_t, V3> normals;
    std::vector<V3*> same;
    for ( uint32_t i = 0; i < corners; ++i ) {
        Skin::Corner c{};
        uint64_t place = 0;
        for ( float* v : { &c.at.x, &c.at.y, &c.at.z } ) {
            const int16_t whole = r.get<int16_t>();
            *v = float( whole ) / 32767 * most, place = place << 16 | uint16_t( whole );
        }
        same.push_back( &normals[place] );
        for ( float* v : { &c.u, &c.v } ) *v = float( r.get<uint16_t>() ) / 65535;
        skin.corners.push_back( c );
        skin.reach = std::max( skin.reach, size_of( c.at ) );
    }
    for ( uint32_t i = 0; i < faces; ++i ) {
        const uint16_t a = r.get<uint16_t>(), b = r.get<uint16_t>(), c = r.get<uint16_t>();
        if ( a >= corners || b >= corners || c >= corners ) return false;
        skin.faces.push_back( { a, b, c, i < glowing } );
        const V3 way = cross( skin.corners[b].at - skin.corners[a].at, skin.corners[c].at - skin.corners[a].at );
        for ( const uint16_t k : { a, b, c } ) *same[k] += way;
    }
    for ( uint32_t i = 0; i < corners; ++i ) skin.corners[i].normal = unit( *same[i] );
    return r.good;
}

// A quarter of the size, each point the middle of sixteen.
Picture smaller( const Picture& big ) {
    Picture small{ big.wide / 4, big.high / 4, {} };
    small.pixels.reserve( size_t( small.wide ) * size_t( small.high ) );
    for ( int y = 0; y < small.high; ++y )
        for ( int x = 0; x < small.wide; ++x ) {
            int red = 8, green = 8, blue = 8;
            for ( int k = 0; k < 16; ++k ) {
                const uint16_t c = big.pixels[size_t( y * 4 + k / 4 ) * size_t( big.wide ) + size_t( x * 4 + k % 4 )];
                red += c >> 11, green += c >> 5 & 63, blue += c & 31;
            }
            small.pixels.push_back( uint16_t( red / 16 << 11 | green / 16 << 5 | blue / 16 ) );
        }
    return small;
}

constexpr int PARTS[]{ 2, 2, 2, 1, Pictures::HERO_PARTS, Pictures::HERO_PARTS, Pictures::HERO_PARTS, Pictures::HERO_PARTS }; // Of the four weapons and the four heroes.

} // namespace

bool Pictures::read( const uint8_t* data, size_t size ) {
    *this = {};
    const bool good = [&] {
        Reader r{ data, data + size };
        if ( !data || r.get<uint32_t>() != 0x32505948 ) return false; // "HYP2"
        const uint32_t sum = r.get<uint32_t>();
        uint32_t real = 2166136261u;
        for ( const uint8_t* p = r.at; p < r.end; ++p ) real = ( real ^ *p ) * 16777619u;
        if ( !r.good || sum != real ) return false;
        const auto next = [&]( auto read_one, auto& into ) {
            const uint32_t length = r.get<uint32_t>();
            if ( !r.good || length > size_t( r.end - r.at ) || !read_one( r.at, length, into ) ) return false;
            return r.at += length, true;
        };
        if ( !next( read_jpeg, sky ) || !next( read_jpeg, works ) || !next( read_skin, works_shape ) ) return false;
        for ( const int parts : PARTS ) {
            Model& model = ( weapons.size() < 4 ? weapons : heroes ).emplace_back();
            if ( !next( read_jpeg, model.sheet ) ) return false;
            model.small = smaller( model.sheet );
            model.parts.resize( size_t( parts ) );
            for ( Skin& part : model.parts )
                if ( !next( read_skin, part ) ) return false;
        }
        return r.at == r.end;
    }();
    if ( !good ) *this = {};
    return good;
}

} // namespace hellyard
