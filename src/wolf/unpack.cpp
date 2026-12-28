// PocketOS Labs - reads the .SHR file of the original shareware installer.
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Layout as documented by extract.c of RPM Fusion's wolf3d-shareware package:
// a 58-byte header, then per file a 168-byte header (name at 0, packed size at
// 0x88) and PKWARE DCL data, which Mark Adler's blast unpacks.

extern "C" {
#include "blast.h"
}

#include <emscripten.h>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

struct Input { const unsigned char* data; unsigned size; };

unsigned read_all( void* how, unsigned char** buffer ) {
    auto* in = static_cast<Input*>( how );
    const unsigned size = in->size;
    *buffer = const_cast<unsigned char*>( in->data );
    in->size = 0;
    return size;
}

int write_file( void* how, unsigned char* data, unsigned size ) {
    return std::fwrite( data, 1, size, static_cast<FILE*>( how ) ) != size;
}

} // namespace

// Unpacks to the current directory. Returns the number of files, or 0.
extern "C" EMSCRIPTEN_KEEPALIVE int lab_unpack( const unsigned char* data, unsigned size ) {
    constexpr unsigned FIRST = 0x3A, HEADER = 0xA8, NAME = 16;
    unsigned at = FIRST;
    int files = 0;

    while ( at + HEADER <= size ) {
        char name[NAME + 1]{};
        std::memcpy( name, data + at, NAME );
        for ( char* c = name; *c; ++c ) {
            if ( !std::isalnum( static_cast<unsigned char>( *c ) ) && *c != '.' && *c != '_' ) return 0;
            *c = char( std::tolower( static_cast<unsigned char>( *c ) ) );
        }

        const unsigned char* p = data + at + 0x88;
        const unsigned packed = p[0] | p[1] << 8 | p[2] << 16 | unsigned( p[3] ) << 24;
        at += HEADER;
        if ( !name[0] || packed > size - at ) return 0;

        FILE* out = std::fopen( ( std::string( "/" ) + name ).c_str(), "wb" );
        if ( !out ) return 0;
        Input in{ data + at, packed };
        const int error = blast( read_all, &in, write_file, out, nullptr, nullptr );
        std::fclose( out );
        if ( error ) return 0;

        at += packed;
        ++files;
    }
    return files;
}
