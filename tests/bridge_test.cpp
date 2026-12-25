//
//  PocketOS Labs - isolated transport and pixel tests
//

// Includes
#include "../src/apps/doomlab/bridge.h"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace pocketos::labs;

namespace {

using namespace std::chrono_literals;

int worker() {
    // Synthetic color data only, not game content. Send a truncated packet
    // followed by a valid frame, then echo the input mask as the next pixel.
    const uint16_t bad = 0xffff;
    send( WORKER_FD, &bad, sizeof( bad ), MSG_NOSIGNAL );

    Frame pixels{};
    pixels.fill( 0x07e0 );
    if ( send( WORKER_FD, pixels.data(), sizeof( pixels ), MSG_NOSIGNAL ) != ssize_t( sizeof( pixels ) ) )
        return 2;

    for ( int i = 0; i < 2000; ++i ) {
        uint16_t value = 0;
        const auto n = recv( WORKER_FD, &value, sizeof( value ), MSG_DONTWAIT );

        if ( n == sizeof( value ) ) {
            pixels[0] = value;
            if ( send( WORKER_FD, pixels.data(), sizeof( pixels ), MSG_NOSIGNAL ) ==
                ssize_t( sizeof( pixels ) ) ) return 0;
        }

        std::this_thread::sleep_for( 1ms );
    }

    return 3;
}

void pixels() {
    assert( rgb565( 0x00ff0000 ) == 0xf800 );
    assert( rgb565( 0x0000ff00 ) == 0x07e0 );
    assert( rgb565( 0x000000ff ) == 0x001f );
    assert( rgb565( 0xffffffff ) == 0xffff );
    assert( rgb565( 0xff000000 ) == 0 );

    Frame source{};
    source.fill( 0xf800 );
    source.back() = 0x001f;

    for ( const auto& size : { std::pair{ 1280, 720 }, std::pair{ 720, 1280 },
            std::pair{ 240, 135 }, std::pair{ 800, 480 } } ) {
        const int w = size.first, h = size.second;
        std::vector<uint16_t> out( size_t( w ) * h + 2, 0xa55a );

        assert( render( source, out.data() + 1, w, h ) );
        assert( out.front() == 0xa55a && out.back() == 0xa55a );

        const auto l = layout( w, h );
        const auto& r = l.screen;
        assert( r.x >= 0 && r.y >= 0 && r.x + r.w <= w && r.y + r.h <= h );
        assert( out[1 + size_t( r.y ) * w + r.x] == 0xf800 );
        assert( out[1 + size_t( h - 1 ) * w] == 0 );

        for ( size_t i = 0; i < l.buttons.size(); ++i ) {
            const auto& b = l.buttons[i];
            assert( hit_test( l, b.x + b.w / 2, b.y + b.h / 2 ) == 1u << i );
            assert( b.y + b.h <= h - ( h + 9 ) / 10 );
        }

        assert( hit_test( l, w / 2, h - 1 ) == 0 );
    }

    assert( !render( source, nullptr, 800, 480 ) );
    uint16_t sentinel = 0x00ff;
    assert( !render( source, &sentinel, 4097, 1 ) && sentinel == 0x00ff );
}

void transport( const char* executable, const char* actual_engine, const char* fixture ) {
    Session s;

    assert( !s.start( nullptr, fixture ) );
    assert( !s.start( executable, "/definitely/not/available" ) );
    assert( s.start( executable, fixture ) );

    for ( int i = 0; i < 1000 && !s.has_frame(); ++i ) {
        s.poll();
        std::this_thread::sleep_for( 1ms );
    }

    assert( s.has_frame() && s.frame()[0] == 0x07e0 );
    assert( s.input( 0xffff ) );

    for ( int i = 0; i < 1000 && s.frame()[0] != KEY_MASK; ++i ) {
        s.poll();
        std::this_thread::sleep_for( 1ms );
    }

    assert( s.frame()[0] == KEY_MASK );
    s.stop();
    assert( !s.has_frame() );

    for ( int i = 0; i < 1000 && s.running(); ++i ) {
        s.poll();
        std::this_thread::sleep_for( 1ms );
    }

    assert( !s.running() );

    if ( actual_engine ) {
        // Genuine upstream engine with deliberately invalid bytes: a clean
        // parent-side failure is expected, not a gameplay test.
        assert( s.start( actual_engine, fixture ) );

        for ( int i = 0; i < 3000 && s.running(); ++i ) {
            s.poll();
            std::this_thread::sleep_for( 1ms );
        }

        assert( !s.running() && !s.has_frame() );
    }
}

} // namespace

int main( int argc, char** argv ) {
    if ( argc == 3 && std::strcmp( argv[1], "--lab-worker" ) == 0 ) return worker();

    char fixture[] = "/tmp/pocketos-labs-fixture-XXXXXX";
    const int fd = mkstemp( fixture );
    assert( fd >= 0 );
    close( fd );

    {
        std::ofstream out( fixture );
        out << "invalid game-data fixture";
    }

    pixels();
    transport( argv[0], argc == 2 ? argv[1] : nullptr, fixture );
    unlink( fixture );
    std::puts( "PASS: RGB565, viewport, touch, bounded IPC, process lifecycle" );
}
