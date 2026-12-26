// RIZZISTA on the processor of a Tab5, in an emulator: what does each step cost?
//
//     RV32_CXX=.../riscv32-esp-elf-g++ python3 tools/build_koper.py tab5
//
// Tells for each step the heaviest picture in millions of instructions, the memory from
// malloc and the stack. The two pictures of the virtual device (3.7 MB) are in that memory.
// It stops with an error when a step needs more stack than the main task of a Tab5 has, or
// when the screen does not say what it should. Instructions are not time: only a real Tab5
// tells that.

// Includes
#include "apps/koper/koper.h"
#include "example.h"
#include "koper_host/host.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <malloc.h>
#include <string>
#include <sys/time.h>
#include <time.h>

extern "C" {
extern char __stack[], __stack_size[];
void* __real_malloc( size_t );
void __real_free( void* );
}

namespace {

constexpr int WIDTH = 1280, HEIGHT = 720;
constexpr size_t MAIN_STACK = 16384;     // CONFIG_ESP_MAIN_TASK_STACK_SIZE of tab5_native.
constexpr size_t KEPT_FREE = 4096;       // For what PocketOS does around the app.
constexpr uint32_t PAINT = 0xA5A5A5A5;
constexpr uint64_t CLOCK = 360000000;    // As if each instruction takes one tick.

size_t taken = 0, most = 0;
uint64_t heaviest = 0;
uint32_t now = 0;
bool good = true;

uint64_t retired() {
    uint32_t high, low, again;
    do {
        asm volatile( "csrr %0, minstreth" : "=r"( high ) );
        asm volatile( "csrr %0, minstret" : "=r"( low ) );
        asm volatile( "csrr %0, minstreth" : "=r"( again ) );
    } while ( high != again );
    return uint64_t( high ) << 32 | low;
}

uint32_t* floor_of_stack() { return reinterpret_cast<uint32_t*>( __stack - size_t( __stack_size ) ); }

__attribute__( ( noinline ) ) void paint_stack() {
    const auto top = reinterpret_cast<uint32_t*>( __builtin_frame_address( 0 ) ) - 16;
    for ( auto p = floor_of_stack(); p < top; ++p ) *p = PAINT;
}

size_t used_stack() {
    auto p = floor_of_stack();
    while ( *p == PAINT ) ++p;
    return size_t( __stack - reinterpret_cast<char*>( p ) );
}

template <typename F>
void step( const char* name, const char* expected, int pictures, F begin ) {
    heaviest = 0;
    most = taken;
    paint_stack();
    begin();
    for ( int i = 0; i < pictures; ++i ) {
        now += 16;
        const auto before = retired();
        koper_host::step( now );
        heaviest = std::max( heaviest, retired() - before );
    }
    const auto stack = used_stack();
    const auto said = pocketos::koper::situation();
    const bool right = said.find( expected ) != said.npos && stack <= MAIN_STACK - KEPT_FREE;
    good = good && right;
    std::printf( "%s %-14s %6.1f M instructions, %5.2f MB, at most %5.2f MB, stack %5u\n", right ? "PASS" : "FAIL", name,
        double( heaviest ) / 1e6, double( taken ) / 1e6, double( most ) / 1e6, unsigned( stack ) );
    if ( !right ) std::printf( "     %s\n", said.c_str() );
}

void tap( const char* name, const char* expected, int x, int y, int pictures = 30 ) {
    step( name, expected, pictures, [&] {
        koper_host::touch( x, y, true );
        koper_host::touch( x, y, false );
    } );
}

// Button (index) of (total) in the column at the right.
void press( const char* name, const char* expected, int index, int total ) {
    const int height = ( HEIGHT - 90 ) / total;
    tap( name, expected, WIDTH - 68, 80 + index * height + height / 2 );
}

} // namespace


extern "C" {
void* __wrap_malloc( size_t size ) {
    void* p = __real_malloc( size );
    if ( p ) taken += malloc_usable_size( p ), most = std::max( most, taken );
    return p;
}
void __wrap_free( void* p ) {
    if ( p ) taken -= malloc_usable_size( p );
    __real_free( p );
}
// What the C library asks of a system.
int clock_gettime( clockid_t, struct timespec* t ) {
    const auto ticks = retired();
    t->tv_sec = time_t( ticks / CLOCK );
    t->tv_nsec = long( ticks % CLOCK * 1000000000 / CLOCK );
    return 0;
}
int _gettimeofday( struct timeval* t, void* ) {
    struct timespec s;
    clock_gettime( CLOCK_REALTIME, &s );
    t->tv_sec = s.tv_sec;
    t->tv_usec = s.tv_nsec / 1000;
    return 0;
}
int getentropy( void* data, size_t size ) {
    static uint32_t dice = 7;
    for ( size_t i = 0; i < size; ++i ) static_cast<uint8_t*>( data )[i] = uint8_t( ( dice = dice * 1103515245 + 12345 ) >> 16 );
    return 0;
}
}

int main() {
    std::setvbuf( stdout, nullptr, _IONBF, 0 );
    step( "start", "Start", 420, [] { koper_host::start( WIDTH, HEIGHT ); } );
    step( "schematic", "lights.kicad_sch, 11 parts", 30, [] {
        koper_host::add_file( "lights.kicad_sch", KOPER_EXAMPLE_SHEET );
        koper_host::publish_files();
    } );
    press( "check", "nothing wrong", 4, 7 );
    press( "make board", "16 connections open", 6, 7 );
    press( "layers away", "16 connections open", 2, 8 );
    tap( "auto", "All 16 connections drawn", WIDTH - 136 - 76, 102, 400 );
    press( "check board", "nothing wrong", 3, 8 );
    tap( "auto again", "Every connection is made", WIDTH - 136 - 76, 102, 400 );
    step( "too large", "large.kicad_pcb: File is larger than 1 MB", 30, [] {
        koper_host::clear_files();
        koper_host::add_file( "large.kicad_pcb", std::string( 1100000, ' ' ) );
        koper_host::publish_files();
    } );
    std::printf( good ? "RIZZISTA on a Tab5 processor PASS\n" : "RIZZISTA on a Tab5 processor FAIL\n" );
    return good ? 0 : 1;
}
