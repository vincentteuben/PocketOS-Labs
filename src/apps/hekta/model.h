//
//  #   # ##### #   # #####  ###
//  #   # #     #  #    #   #   #
//  ##### ####  ###     #   #####
//  #   # #     #  #    #   #   #
//  #   # ##### #   #   #   #   #
//
//  PocketOS Labs - HEKTA - feature document
//
#pragma once

// Includes
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>

namespace hekta {

enum Face : int { Base = 0, End, Left, Right, Top, Bottom, FaceCount };
inline constexpr const char* FACE_NAMES[] = { "Sketch 001 / base", "Extrude 001 / end", "Left", "Right", "Top", "Bottom" };

struct Document {
    bool sketch = true;
    bool equal = true;
    bool centered = true;
    float width = 40, height = 40, x = 0, z = 0;
    bool extruded = false, linked = true;
    float distance = 40;
    int material = -1;                  // Stable semantic face, not triangle index.

    float h() const { return equal ? width : height; }
    float d() const { return linked ? width : distance; }
    float cx() const { return centered ? 0.f : x; }
    float cz() const { return centered ? 0.f : z; }
    float volume() const { return extruded ? width * h() * d() : 0.f; }
};


inline bool dimension( float v ) {
    return std::isfinite( v ) && v >= .1f && v <= 10000.f;
}

inline bool valid( const Document& d ) {
    return dimension( d.width ) && dimension( d.height ) && dimension( d.distance ) &&
        std::isfinite( d.x ) && std::isfinite( d.z ) && std::abs( d.x ) <= 10000 && std::abs( d.z ) <= 10000 &&
        ( d.sketch || !d.extruded ) && d.material >= -1 && d.material < FaceCount &&
        ( d.material == -1 || d.extruded );
}

inline std::string save( const Document& d ) {
    std::ostringstream s;
    s.imbue( std::locale::classic() );
    s << std::setprecision( std::numeric_limits<float>::max_digits10 );
    s << "HEKTA 1\n" << d.sketch << ' ' << d.equal << ' ' << d.centered << ' '
      << d.width << ' ' << d.height << ' ' << d.x << ' ' << d.z << '\n'
      << d.extruded << ' ' << d.linked << ' ' << d.distance << ' ' << d.material << "\n";
    return s.str();
}

// Transactional load: invalid input never destroys the open drawing.
inline bool load( const std::string& data, Document& out ) {
    if ( data.size() > 512 ) return false;
    std::istringstream s( data );
    s.imbue( std::locale::classic() );
    Document next;
    std::string tag;
    int version;
    if ( !( s >> tag >> version ) || tag != "HEKTA" || version != 1 ) return false;

    if ( !( s >> next.sketch >> next.equal >> next.centered >> next.width >> next.height >> next.x >> next.z
        >> next.extruded >> next.linked >> next.distance >> next.material ) || !valid( next ) ) return false;

    s >> std::ws;
    if ( !s.eof() ) return false;
    out = next;
    return true;
}

inline bool parse_dimension( const char* value, float& out ) {
    std::istringstream s( value );
    s.imbue( std::locale::classic() );
    float next;
    if ( !( s >> next ) || !dimension( next ) ) return false;
    s >> std::ws;
    if ( !s.eof() ) return false;
    out = next;
    return true;
}

} // namespace hekta
