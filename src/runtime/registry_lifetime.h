//
//  PocketOS Labs - registry lifetime
//  Only explicitly selected settings survive a cold boot.
//
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace rod {
struct RegistryPreferences {
    uint8_t theme = 0;                  // LIGHT / DARK
    uint8_t fps = 30;                   // 10..60
    uint8_t animations = 1;             // Boolean

    static constexpr unsigned Bytes = 12;

    bool valid() const {
        return theme <= 1 && fps >= 10 && fps <= 60 && animations <= 1;
    }

    // Explicit byte order; no struct padding, pointers or volatile RAM dump.
    static uint32_t checksum( const uint8_t* bytes ) {
        uint32_t hash = 2166136261u;
        for ( unsigned i = 0; i < 8; ++i ) hash = ( hash ^ bytes[i] ) * 16777619u;
        return hash;
    }

    void encode( uint8_t* bytes ) const {
        bytes[0] = 'P'; bytes[1] = 'R'; bytes[2] = 'G'; bytes[3] = '1';
        bytes[4] = theme; bytes[5] = fps; bytes[6] = animations; bytes[7] = 0;
        const uint32_t hash = checksum( bytes );
        for ( unsigned i = 0; i < 4; ++i ) bytes[8 + i] = uint8_t( hash >> ( 8 * i ) );
    }

    static bool decode( const uint8_t* bytes, size_t size, RegistryPreferences& out ) {
        if ( size != Bytes || !bytes || bytes[0] != 'P' || bytes[1] != 'R' || bytes[2] != 'G' ||
            bytes[3] != '1' || bytes[7] ) return false;
        const uint32_t hash = checksum( bytes );
        for ( unsigned i = 0; i < 4; ++i ) if ( bytes[8 + i] != uint8_t( hash >> ( 8 * i ) ) ) return false;
        const RegistryPreferences candidate{ bytes[4], bytes[5], bytes[6] };
        if ( !candidate.valid() ) return false;
        out = candidate;
        return true;
    }
};
}
