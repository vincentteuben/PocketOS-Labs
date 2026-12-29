//
//  PocketOS Labs - HELLYARD - writes the painted yard to a file, for tools/pack_hellyard_yard.py
//

// Includes
#include "../src/apps/hellyard/arena.h"
#include "../src/apps/hellyard/canvas.h"
#include <cstdio>

int main( int count, char** given ) {
    if ( count != 2 ) return 1;
    hellyard::Canvas canvas;
    canvas.make( hellyard::refinery() );
    std::FILE* file = std::fopen( given[1], "wb" );
    const size_t size = size_t( hellyard::Canvas::WIDE ) * size_t( canvas.high() );
    const bool good = file && std::fwrite( canvas.sheet(), 2, size, file ) == size;
    return file && !std::fclose( file ) && good ? 0 : 1;
}
