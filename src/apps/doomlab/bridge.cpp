//
//  PocketOS Labs - engine bridge
//

// Includes
#include "bridge.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char** environ;

namespace pocketos::labs {

Layout layout( int width, int height ) {
    Layout result{};
    if ( width <= 0 || height <= 0 ) return result;

    // Reserve the bottom edge for SILK HOME. Render a 4:3 view above two
    // rows of controls; the 320x200 engine uses non-square display pixels.
    const int footer = height / 5;
    const int bottom = ( height + 9 ) / 10;
    const int available = height - footer - bottom;
    int w = width;
    int h = int( int64_t( w ) * 3 / 4 );

    if ( h > available ) {
        h = available;
        w = int( int64_t( h ) * 4 / 3 );
    }

    result.screen = { ( width - w ) / 2, ( available - h ) / 2, w, h };

    for ( int i = 0; i < 8; ++i ) {
        const int col = i % 4;
        const int row = i / 4;
        const int x0 = col * width / 4;
        const int y0 = available + row * footer / 2;
        result.buttons[i] = { x0, y0, ( col + 1 ) * width / 4 - x0,
            available + ( row + 1 ) * footer / 2 - y0 };
    }

    return result;
}

uint16_t hit_test( const Layout& geometry, int x, int y ) {
    for ( size_t i = 0; i < geometry.buttons.size(); ++i )
        if ( geometry.buttons[i].contains( x, y ) )
            return uint16_t( 1u << i );

    return 0;
}

uint16_t rgb565( uint32_t argb ) {
    return uint16_t( ( ( argb >> 8 ) & 0xf800 ) | ( ( argb >> 5 ) & 0x07e0 ) |
        ( ( argb >> 3 ) & 0x001f ) );
}

bool render( const Frame& frame, uint16_t* output, int width, int height ) {
    if ( !output || width <= 0 || height <= 0 || width > 4096 || height > 4096 ) return false;

    const Rect view = layout( width, height ).screen;
    std::fill_n( output, size_t( width ) * height, uint16_t( 0 ) );
    if ( view.w <= 0 || view.h <= 0 ) return true;

    for ( int y = 0; y < view.h; ++y ) {
        const size_t src = size_t( y * HEIGHT / view.h ) * WIDTH;
        const size_t dst = size_t( y + view.y ) * width + view.x;

        for ( int x = 0; x < view.w; ++x )
            output[dst + x] = frame[src + x * WIDTH / view.w];
    }

    return true;
}


Session::~Session() {
    stop();

    // Destruction happens at process exit; ensure our child is reaped.
    if ( pid_ > 0 ) {
        kill( pid_, SIGKILL );
        while ( waitpid( pid_, nullptr, 0 ) < 0 && errno == EINTR ) {}
    }
}

void Session::close_socket() {
    if ( fd_ >= 0 ) close( fd_ );

    fd_ = -1;
}

void Session::reap() {
    if ( pid_ <= 0 ) return;

    int result = 0;
    const pid_t waited = waitpid( pid_, &result, WNOHANG );

    if ( waited == pid_ || ( waited < 0 && errno == ECHILD ) ) {
        pid_ = -1;
        close_socket();

        if ( !stopping_ )
            status_ = waited > 0 && WIFEXITED( result ) && WEXITSTATUS( result ) == 0
                ? "Engine exited" : "Engine stopped - check the terminal";
    }
}

bool Session::start( const char* engine, const char* wad ) {
    stop();
    reap();

    if ( pid_ > 0 ) {
        status_ = "Previous engine is still closing";
        return false;
    }

    struct stat info{};
    if ( !engine || !wad || engine[0] != '/' || wad[0] != '/' ||
        access( engine, X_OK ) || stat( wad, &info ) || !S_ISREG( info.st_mode ) ||
        access( wad, R_OK ) ) {
        status_ = "Set absolute engine and readable game-data paths";
        return false;
    }

    int pair[2];
    if ( socketpair( AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0, pair ) ) {
        status_ = "Cannot open the local engine channel";
        return false;
    }

    posix_spawn_file_actions_t actions;
    const int initialized = posix_spawn_file_actions_init( &actions );
    int error = initialized;

    if ( !error ) error = posix_spawn_file_actions_addclose( &actions, pair[0] );
    if ( !error ) error = posix_spawn_file_actions_adddup2( &actions, pair[1], WORKER_FD );
    if ( !error && pair[1] != WORKER_FD )
        error = posix_spawn_file_actions_addclose( &actions, pair[1] );

    char flag[] = "--lab-worker";
    char* args[] = { const_cast<char*>( engine ), flag, const_cast<char*>( wad ), nullptr };

    if ( !error ) error = posix_spawn( &pid_, engine, &actions, nullptr, args, environ );
    if ( !initialized ) posix_spawn_file_actions_destroy( &actions );

    close( pair[1] );

    if ( error ) {
        close( pair[0] );
        pid_ = -1;
        status_ = "Cannot start the engine";
        return false;
    }

    fd_ = pair[0];
    last_keys_ = 0xffff;
    has_frame_ = stopping_ = false;
    status_ = "Starting engine...";
    return true;
}

void Session::stop() {
    close_socket();
    reap();

    if ( pid_ > 0 ) {
        stopping_ = true;
        kill( pid_, SIGKILL );
        // Bounded wait: reap a normally killed child without leaving a zombie
        // when the app is no longer scheduled. A rare stalled child is retried
        // by the next start or reaped at process shutdown.
        for ( int i = 0; i < 5 && pid_ > 0; ++i ) {
            const timespec delay{ 0, 1000000 };
            nanosleep( &delay, nullptr );
            reap();
        }
    }

    has_frame_ = false;
    status_ = "Engine closed";
}

bool Session::poll() {
    // At most eight packets per Core update. Validate each whole frame;
    // keep the newest complete one and never block the UI.
    bool changed = false;

    for ( int i = 0; fd_ >= 0 && i < 8; ++i ) {
        const ssize_t n = recv( fd_, scratch_.data(), sizeof( Frame ), MSG_DONTWAIT | MSG_TRUNC );

        if ( n == ssize_t( sizeof( Frame ) ) ) {
            frame_.swap( scratch_ );
            has_frame_ = changed = true;
            status_ = "Running";
        } else if ( n == 0 || ( n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR ) ) {
            close_socket();
            status_ = "Engine channel closed";
            break;
        } else if ( n < 0 ) {
            break;
        }
    }

    reap();
    return changed;
}

bool Session::input( uint16_t keys ) {
    if ( fd_ < 0 ) return false;

    keys &= KEY_MASK;
    if ( keys == last_keys_ ) return true;

    const auto n = send( fd_, &keys, sizeof( keys ), MSG_DONTWAIT | MSG_NOSIGNAL );
    if ( n != ssize_t( sizeof( keys ) ) ) return false;

    last_keys_ = keys;
    return true;
}

} // namespace pocketos::labs
