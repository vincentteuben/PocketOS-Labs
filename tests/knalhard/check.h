//
//  PocketOS Labs - KNALHARD - small test helper
//
//  Each test carries the number of its contract rule in its name.
//  tools/build_knalhard.py counts them.
//

#pragma once

// Includes
#include <cstdio>
#include <cstdlib>

#define CHECK( what ) \
    do { \
        if ( !( what ) ) { \
            std::printf( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #what ); \
            std::exit( 1 ); \
        } \
    } while ( 0 )

inline void pass( const char* name ) {
    std::printf( "PASS %s\n", name );
    std::fflush( stdout );
}
