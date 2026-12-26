//
//  PocketOS Labs - boot identity, independent of platform and transport
//
#pragma once

#include <stdint.h>

namespace rod {

constexpr bool valid_euid( uint64_t euid ) {
    return euid != 0 && euid != UINT64_MAX;
}

constexpr uint64_t euid_from_words( uint32_t low, uint32_t high ) {
    return uint64_t( low ) | ( uint64_t( high ) << 32 );
}

// Registry strings preserve all 64 bits, including leading zeroes.
inline void format_euid( uint64_t euid, char ( &text )[24] ) {
    constexpr char digits[] = "0123456789ABCDEF";
    unsigned at = 0;

    for ( unsigned shift = 56; ; shift -= 8 ) {
        const auto byte = uint8_t( euid >> shift );
        text[at++] = digits[byte >> 4];
        text[at++] = digits[byte & 15];
        if ( shift == 0 ) break;
        text[at++] = ':';
    }

    text[at] = 0;
}

} // namespace rod
