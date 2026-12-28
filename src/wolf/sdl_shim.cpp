// PocketOS Labs - the part of the SDL3 API that Intenseflow uses, without SDL.
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The engine is compiled unmodified against the genuine SDL3 headers. This file
// implements the calls it makes: one RGB565 frame out, keys in, sound on demand.
// Every wait hands the fiber back to the PocketOS loop, see browser.cpp.

#include <SDL3/SDL.h>

#include "bridge.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>

struct SDL_Window { int unused; };
struct SDL_Renderer { int unused; };
struct SDL_Mutex { int unused; };

struct SDL_AudioStream {
    SDL_AudioStreamCallback callback;
    void* user;
    bool playing;
};

namespace {

SDL_Window the_window;
SDL_Renderer the_renderer;
SDL_Mutex the_mutex;
SDL_AudioStream the_stream{};
SDL_Texture the_texture{};
std::deque<SDL_Event> events;
SDL_Keymod modifiers = SDL_KMOD_NONE;
int16_t* audio_out = nullptr;
int audio_bytes = 0, audio_capacity = 0;

// Internal data of a surface made here: its palette.
SDL_Palette* palette_of( SDL_Surface* s ) { return static_cast<SDL_Palette*>( s->reserved ); }

uint16_t rgb565( const SDL_Color& c ) {
    return uint16_t( ( c.r >> 3 ) << 11 | ( c.g >> 2 ) << 5 | c.b >> 3 );
}

} // namespace

void wolf_push_key( uint32_t key, bool down ) {
    SDL_Event e;
    SDL_zero( e );
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.key = key;
    e.key.down = down;

    if ( key == SDLK_LSHIFT ) modifiers = down ? SDL_KMOD_LSHIFT : SDL_KMOD_NONE;

    events.push_back( e );
}

int wolf_mix_audio( int16_t* out, int frames ) {
    if ( !the_stream.playing ) return 0;

    audio_out = out;
    audio_bytes = 0;
    audio_capacity = frames * 4;
    the_stream.callback( the_stream.user, &the_stream, audio_capacity, audio_capacity );
    audio_out = nullptr;
    return audio_bytes / 4;
}

extern "C" {

// ---- Start, errors, memory -------------------------------------------------

bool SDL_Init( SDL_InitFlags ) { return true; }
void SDL_Quit( void ) {}
const char* SDL_GetError( void ) { return "not available in PocketOS Labs"; }
bool SDL_SetHint( const char*, const char* ) { return true; }
void SDL_free( void* p ) { std::free( p ); }
char* SDL_strdup( const char* s ) { return strdup( s ); }
const char* SDL_GetBasePath( void ) { return "/"; }
char* SDL_GetPrefPath( const char*, const char* ) { return strdup( "/save/" ); }

bool SDL_ShowSimpleMessageBox( SDL_MessageBoxFlags, const char*, const char* message, SDL_Window* ) {
    std::fprintf( stderr, "%s\n", message );
    return true;
}

// ---- Time ------------------------------------------------------------------

Uint64 SDL_GetTicks( void ) { return wolf_ticks(); }

void SDL_Delay( Uint32 ms ) {
    const uint32_t until = wolf_ticks() + ms;
    do wolf_yield();
    while ( int32_t( until - wolf_ticks() ) > 0 );
}

// ---- Events ----------------------------------------------------------------

bool SDL_PollEvent( SDL_Event* e ) {
    if ( events.empty() ) {
        // Some waits of the engine only poll. Never let them hold the browser.
        if ( wolf_slice_used() ) wolf_yield();
        return false;
    }

    *e = events.front();
    events.pop_front();
    return true;
}

bool SDL_WaitEvent( SDL_Event* e ) {
    while ( events.empty() ) wolf_yield();
    return SDL_PollEvent( e );
}

bool SDL_PushEvent( SDL_Event* e ) { events.push_back( *e ); return true; }
SDL_Keymod SDL_GetModState( void ) { return modifiers; }

SDL_MouseButtonFlags SDL_GetRelativeMouseState( float* x, float* y ) {
    if ( x ) *x = 0;
    if ( y ) *y = 0;
    return 0;
}

void SDL_WarpMouseInWindow( SDL_Window*, float, float ) {}
bool SDL_SetWindowRelativeMouseMode( SDL_Window*, bool ) { return true; }

SDL_JoystickID* SDL_GetJoysticks( int* count ) { *count = 0; return nullptr; }
SDL_Joystick* SDL_OpenJoystick( SDL_JoystickID ) { return nullptr; }
void SDL_CloseJoystick( SDL_Joystick* ) {}
void SDL_UpdateJoysticks( void ) {}
void SDL_SetJoystickEventsEnabled( bool ) {}
int SDL_GetNumJoystickButtons( SDL_Joystick* ) { return 0; }
int SDL_GetNumJoystickHats( SDL_Joystick* ) { return 0; }
Sint16 SDL_GetJoystickAxis( SDL_Joystick*, int ) { return 0; }
bool SDL_GetJoystickButton( SDL_Joystick*, int ) { return false; }
Uint8 SDL_GetJoystickHat( SDL_Joystick*, int ) { return 0; }

// ---- Window and picture ----------------------------------------------------

SDL_Window* SDL_CreateWindow( const char*, int, int, SDL_WindowFlags ) { return &the_window; }
void SDL_DestroyWindow( SDL_Window* ) {}
SDL_WindowID SDL_GetWindowID( SDL_Window* ) { return 1; }
SDL_PixelFormat SDL_GetWindowPixelFormat( SDL_Window* ) { return SDL_PIXELFORMAT_RGB565; }
bool SDL_SetWindowMinimumSize( SDL_Window*, int, int ) { return true; }
bool SDL_SetWindowSize( SDL_Window*, int, int ) { return true; }
bool SDL_SetWindowFullscreen( SDL_Window*, bool ) { return true; }
bool SDL_SyncWindow( SDL_Window* ) { return true; }

bool SDL_GetWindowSize( SDL_Window*, int* w, int* h ) {
    if ( w ) *w = WOLF_WIDTH;
    if ( h ) *h = WOLF_HEIGHT;
    return true;
}

SDL_Renderer* SDL_CreateRenderer( SDL_Window*, const char* ) { return &the_renderer; }
void SDL_DestroyRenderer( SDL_Renderer* ) {}
bool SDL_SetRenderVSync( SDL_Renderer*, int ) { return true; }
bool SDL_SetRenderLogicalPresentation( SDL_Renderer*, int, int, SDL_RendererLogicalPresentation ) { return true; }
bool SDL_RenderClear( SDL_Renderer* ) { return true; }
bool SDL_RenderTexture( SDL_Renderer*, SDL_Texture*, const SDL_FRect*, const SDL_FRect* ) { return true; }

bool SDL_RenderPresent( SDL_Renderer* ) {
    wolf_yield();
    return true;
}

SDL_Texture* SDL_CreateTexture( SDL_Renderer*, SDL_PixelFormat, SDL_TextureAccess, int, int ) { return &the_texture; }
void SDL_DestroyTexture( SDL_Texture* ) {}
bool SDL_SetTextureScaleMode( SDL_Texture*, SDL_ScaleMode ) { return true; }

bool SDL_UpdateTexture( SDL_Texture*, const SDL_Rect*, const void* pixels, int pitch ) {
    wolf_present( static_cast<const uint16_t*>( pixels ), pitch / 2 );
    return true;
}

// ---- Surfaces: 8-bit with a palette, and RGB565 ----------------------------

SDL_Surface* SDL_CreateSurface( int w, int h, SDL_PixelFormat format ) {
    auto* s = static_cast<SDL_Surface*>( std::calloc( 1, sizeof( SDL_Surface ) ) );
    s->format = format;
    s->w = w;
    s->h = h;
    s->pitch = w * SDL_BYTESPERPIXEL( format );
    s->pixels = std::calloc( size_t( h ), size_t( s->pitch ) );
    s->refcount = 1;
    return s;
}

SDL_Palette* SDL_CreatePalette( int colors ) {
    auto* p = static_cast<SDL_Palette*>( std::calloc( 1, sizeof( SDL_Palette ) ) );
    p->ncolors = colors;
    p->colors = static_cast<SDL_Color*>( std::calloc( size_t( colors ), sizeof( SDL_Color ) ) );
    p->refcount = 1;
    return p;
}

void SDL_DestroyPalette( SDL_Palette* p ) {
    if ( !p || --p->refcount > 0 ) return;
    std::free( p->colors );
    std::free( p );
}

bool SDL_SetPaletteColors( SDL_Palette* p, const SDL_Color* colors, int first, int count ) {
    std::memcpy( p->colors + first, colors, size_t( count ) * sizeof( SDL_Color ) );
    return true;
}

bool SDL_SetSurfacePalette( SDL_Surface* s, SDL_Palette* p ) {
    ++p->refcount;
    SDL_DestroyPalette( palette_of( s ) );
    s->reserved = p;
    return true;
}

void SDL_DestroySurface( SDL_Surface* s ) {
    if ( !s ) return;
    SDL_DestroyPalette( palette_of( s ) );
    std::free( s->pixels );
    std::free( s );
}

bool SDL_LockSurface( SDL_Surface* ) { return true; }
void SDL_UnlockSurface( SDL_Surface* ) {}

Uint32 SDL_MapSurfaceRGB( SDL_Surface* s, Uint8 r, Uint8 g, Uint8 b ) {
    // The engine asks this for the RGB565 screen only.
    return s->format == SDL_PIXELFORMAT_RGB565 ? rgb565( { r, g, b, 255 } ) : 0;
}

bool SDL_FillSurfaceRect( SDL_Surface* s, const SDL_Rect* area, Uint32 color ) {
    const SDL_Rect r = area ? *area : SDL_Rect{ 0, 0, s->w, s->h };

    for ( int y = r.y; y < r.y + r.h; ++y ) {
        auto* row = static_cast<uint8_t*>( s->pixels ) + y * s->pitch;
        for ( int x = r.x; x < r.x + r.w; ++x ) {
            if ( SDL_BYTESPERPIXEL( s->format ) == 1 ) row[x] = uint8_t( color );
            else reinterpret_cast<uint16_t*>( row )[x] = uint16_t( color );
        }
    }
    return true;
}

bool SDL_BlitSurface( SDL_Surface* from, const SDL_Rect* source, SDL_Surface* to, const SDL_Rect* target ) {
    SDL_Rect r = source ? *source : SDL_Rect{ 0, 0, from->w, from->h };
    const int tx = target ? target->x : 0, ty = target ? target->y : 0;
    if ( tx < 0 || ty < 0 || r.x < 0 || r.y < 0 ) return false;
    r.w = SDL_min( r.w, SDL_min( from->w - r.x, to->w - tx ) );
    r.h = SDL_min( r.h, SDL_min( from->h - r.y, to->h - ty ) );
    const int bytes = SDL_BYTESPERPIXEL( to->format );

    uint16_t lookup[256];
    const bool convert = from->format != to->format;
    if ( convert ) for ( int i = 0; i < 256; ++i ) lookup[i] = rgb565( palette_of( from )->colors[i] );

    for ( int y = 0; y < r.h; ++y ) {
        const auto* in = static_cast<const uint8_t*>( from->pixels ) + ( r.y + y ) * from->pitch;
        auto* out = static_cast<uint8_t*>( to->pixels ) + ( ty + y ) * to->pitch + tx * bytes;
        if ( !convert ) std::memmove( out, in + r.x * bytes, size_t( r.w * bytes ) );
        else for ( int x = 0; x < r.w; ++x ) reinterpret_cast<uint16_t*>( out )[x] = lookup[in[r.x + x]];
    }
    return true;
}

// Screenshots of the debug keys have nowhere to go here.
SDL_IOStream* SDL_IOFromFile( const char*, const char* ) { return nullptr; }
bool SDL_SaveBMP( SDL_Surface*, const char* ) { return false; }

// ---- Sound: pulled by the browser between two engine slices ----------------

SDL_Mutex* SDL_CreateMutex( void ) { return &the_mutex; }
void SDL_DestroyMutex( SDL_Mutex* ) {}
void SDL_LockMutex( SDL_Mutex* ) {}
void SDL_UnlockMutex( SDL_Mutex* ) {}

SDL_AudioStream* SDL_OpenAudioDeviceStream( SDL_AudioDeviceID, const SDL_AudioSpec*,
                                            SDL_AudioStreamCallback callback, void* user ) {
    the_stream = { callback, user, false };
    return &the_stream;
}

bool SDL_ResumeAudioStreamDevice( SDL_AudioStream* s ) { s->playing = true; return true; }
void SDL_DestroyAudioStream( SDL_AudioStream* s ) { s->playing = false; }

bool SDL_PutAudioStreamData( SDL_AudioStream*, const void* data, int length ) {
    length = SDL_min( length, audio_capacity - audio_bytes );
    std::memcpy( reinterpret_cast<uint8_t*>( audio_out ) + audio_bytes, data, size_t( length ) );
    audio_bytes += length;
    return true;
}

// Only used for the digitized effects: unsigned 8-bit mono to 16-bit stereo.
bool SDL_ConvertAudioSamples( const SDL_AudioSpec* from, const Uint8* data, int length,
                              const SDL_AudioSpec* to, Uint8** out, int* out_length ) {
    if ( from->format != SDL_AUDIO_U8 || from->channels != 1 ||
         to->format != SDL_AUDIO_S16 || to->channels != 2 ) return false;

    const int frames = int( int64_t( length ) * to->freq / from->freq );
    auto* samples = static_cast<int16_t*>( std::malloc( size_t( SDL_max( frames, 1 ) ) * 4 ) );

    for ( int i = 0; i < frames; ++i ) {
        const double at = double( i ) * from->freq / to->freq;
        const int n = int( at );
        const int a = data[n] - 128, b = data[SDL_min( n + 1, length - 1 )] - 128;
        samples[2 * i] = samples[2 * i + 1] = int16_t( ( a + ( b - a ) * ( at - n ) ) * 256 );
    }

    *out = reinterpret_cast<Uint8*>( samples );
    *out_length = frames * 4;
    return true;
}

} // extern "C"
