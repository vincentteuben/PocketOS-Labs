//
//  PocketOS Labs - trusted Linux host entropy (not part of freestanding Core)
//
#pragma once

#include "euid.h"

#include <cerrno>
#include <set>
#include <sys/random.h>

namespace rod {

inline uint64_t allocate_linux_euid() {
    static std::set<uint64_t> issued;

    for ( unsigned attempt = 0; attempt < 64; ++attempt ) {
        uint64_t value = 0;
        auto* bytes = reinterpret_cast<uint8_t*>( &value );
        size_t used = 0;

        while ( used < sizeof( value ) ) {
            const auto n = getrandom( bytes + used, sizeof( value ) - used, 0 );
            if ( n < 0 && errno == EINTR ) continue;
            if ( n <= 0 ) return 0;
            used += size_t( n );
        }

        if ( valid_euid( value ) && issued.insert( value ).second ) return value;
    }

    return 0;
}

} // namespace rod
