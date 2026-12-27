//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS Labs - RIDDIM live PocketGUI workspace
//

// Includes
#include "app.h"
#include "apps/app_support.h"
#include "pocketos/gui.h"
#include <cstdio>

namespace riddim_live {
namespace {

using namespace pocketos;
using namespace pocketos_app;

constexpr int WIDTH = 960, HEIGHT = 540;
constexpr int TILE = 232, GAP = 6;
constexpr PocketOSTextSize SMALL = PocketOSTextSize::Small;
constexpr PocketOSTextSize NORMAL = PocketOSTextSize::Normal;

enum View { Synth, More, Presets, Pattern };
enum Action {
    Home, Play, BpmDown, BpmUp, Theme, WaveAChange, WaveBChange, FilterMode, Init, Audition,
    OpenMore, OpenPresets, OpenPattern, Close, Previous, Next, Add, Mute, PitchedMode,
    TrackBase = 100, PresetBase = 200
};

struct Target { PocketGUIRect bounds; int action; };

Engine engine;
unsigned channel = 0, track_page = 0, preset_page = 0;
View mode = Pattern, workspace = Pattern;
bool stream = false;
std::array<PocketGUIKnob, ParameterCount> knobs;
char displays[ParameterCount][24]{};
std::array<Target, 48> targets{};
unsigned target_count = 0;
bool configured = false;

constexpr const char* waves[] = { "SINE", "TRI", "SAW", "SQUARE" };
constexpr const char* preset_title[] = { "KICK", "CLAP", "OPEN HAT", "CLOSED HAT" };

uint16_t bg( PocketOSAppContext& c ) { return c.theme_color( BG0 ); }
uint16_t surface( PocketOSAppContext& c ) { return c.theme_color( BG1 ); }
uint16_t text( PocketOSAppContext& c ) { return c.theme_color( STD1 ); }
uint16_t accent( PocketOSAppContext& c ) { return c.theme_color( ACC1 ); }

void pcm( void*, int16_t* out, size_t frames ) { engine.render( out, frames ); }

void label( PocketOSAppContext& c, PocketGUIRect r, const char* words,
    PocketOSTextSize size = SMALL, bool center = false, uint16_t color = 0 ) {
    PocketGUILabel item( r, words, size, color ? color : text( c ),
        center ? PocketGUITextAlign::Center : PocketGUITextAlign::Left );
    item.render( c );
}

void button( PocketOSAppContext& c, PocketGUIRect r, const char* words, int action, bool active = false ) {
    PocketGUIButton item( r, words );
    item.set_selected( active );
    item.render( c );

    if ( target_count < targets.size() ) targets[target_count++] = { r, action };
}

void panel( PocketOSAppContext& c, PocketGUIRect r, const char* title ) {
    c.gui_panel( r.x, r.y, r.w, r.h, 8, true );
    label( c, { r.x + 10, r.y + 3, r.w - 20, 32 }, title, NORMAL );
}

void plot( PocketOSAppContext& c, PocketGUIRect r, const float* values, unsigned count ) {
    c.fill_rect( r.x, r.y, r.w, r.h, 5, bg( c ) );
    c.line( r.x + 4, r.y + r.h / 2, r.x + r.w - 5, r.y + r.h / 2, surface( c ) );

    for ( unsigned i = 1; i < count; ++i ) {
        const auto x = [&]( unsigned n ) { return r.x + 4 + int( n * unsigned( r.w - 9 ) / ( count - 1 ) ); };
        const auto y = [&]( unsigned n ) { return r.y + r.h - 5 - int( clamp( values[n], 0, 1 ) * ( r.h - 10 ) ); };
        c.ui_line( x( i - 1 ), y( i - 1 ), x( i ), y( i ), accent( c ) );
        c.ui_line( x( i - 1 ), y( i - 1 ) + 1, x( i ), y( i ) + 1, accent( c ) );
    }
}

void sync_knobs() {
    for ( unsigned i = 0; i < ParameterCount; ++i ) {
        auto& k = knobs[i];
        k.cancel();
        k.set_domain_value( engine.track( channel ).patch.v[i] );
    }
}

void configure() {
    if ( configured ) return;

    for ( unsigned i = 0; i < ParameterCount; ++i ) {
        const auto& spec = controls[i];
        knobs[i].configure( spec.min, spec.max, spec.step, spec.initial,
            i == Frequency || i == Cutoff ? KnobMapping::Logarithmic : KnobMapping::Linear );
        knobs[i].set_callback( []( PocketOSAppContext& c, float value, void* user ) {
            const auto param = Param( reinterpret_cast<uintptr_t>( user ) );
            engine.set( channel, param, value );
            c.invalidate();
        }, reinterpret_cast<void*>( uintptr_t( i ) ) );
    }

    configured = true;
    sync_knobs();
}

void format( Param p, float v, char* out, size_t size ) {
    if ( p == Frequency || p == Cutoff ) {
        if ( v >= 1000 ) snprintf( out, size, "%.1f kHz", double( v / 1000 ) );
        else snprintf( out, size, "%.0f Hz", double( v ) );
    } else if ( p == Attack || p == Decay || p == Release || p == PitchDecay || p == Gate )
        snprintf( out, size, "%.0f ms", double( v ) );
    else if ( p == Noise )
        snprintf( out, size, "%.1f%%", double( v * 100 ) );
    else if ( p == Sustain || p == Mix || p == Level || p == Resonance || p == FMColor || p == Highpass )
        snprintf( out, size, "%.0f%%", double( v * 100 ) );
    else if ( p == Pitch || p == LfoDepth )
        snprintf( out, size, "+%.1f st", double( v ) );
    else if ( p == Note || p == Bursts || p == Detune )
        snprintf( out, size, "%.0f", double( v ) );
    else snprintf( out, size, "%.2f", double( v ) );
}

void knob( PocketOSAppContext& c, Param p, PocketGUIRect bounds, const char* name = nullptr ) {
    auto& k = knobs[p];
    const float value = engine.track( channel ).patch[p];
    k.set_bounds( bounds );
    k.set_visible( true );
    k.set_domain_value( value );
    format( p, value, displays[p], sizeof( displays[p] ) );
    k.set_label( name ? name : controls[p].name, nullptr );
    k.render( c );
    // The muted theme token is intentionally subtle. Numeric editing needs
    // stronger contrast in the dark theme, so use a normal native label.
    const int th = c.text_height( SMALL );
    label( c, { bounds.x, bounds.y + bounds.h - th - 3, bounds.w, th }, displays[p], SMALL, true );
}

void change_view( View next ) {
    for ( auto& k : knobs ) k.cancel();
    mode = next;
    if ( next == Pattern || next == Synth ) workspace = next;
}

void select_channel( unsigned i ) {
    if ( i >= engine.count() ) return;
    channel = i;
    track_page = i / 4;
    sync_knobs();
}

void set_preset( int p ) {
    engine.preset( channel, p );
    sync_knobs();
    change_view( Synth );
}


void header( PocketOSAppContext& c ) {
    button( c, { 8, 8, 66, 42 }, "HOME", Home );
    constexpr const char* titles[] = { "RIDDIM / SYNTH", "RIDDIM / MORE", "RIDDIM / BANK", "RIDDIM / PATTERN" };
    label( c, { 83, 8, 208, 42 }, titles[mode], NORMAL );
    if ( engine.playing() )
        label( c, { 253, 8, 42, 42 }, "LIVE", SMALL, true, c.rgb565( 0, 170, 80 ) );
    button( c, { 301, 8, 130, 42 }, engine.playing() ? "STOP" : "PLAY", Play, engine.playing() );
    button( c, { 440, 8, 48, 42 }, "-", BpmDown );
    char bpm[24];
    snprintf( bpm, sizeof( bpm ), "%d BPM", engine.bpm() );
    label( c, { 488, 8, 101, 42 }, bpm, NORMAL, true );
    button( c, { 592, 8, 48, 42 }, "+", BpmUp );
    label( c, { 652, 8, 82, 20 }, "MASTER", SMALL );
    c.gui_progress( 652, 34, 128, engine.master(), accent( c ) );
    button( c, { 791, 8, 161, 42 }, c.service_bool( "THEME", "dark" ) ? "LIGHT" : "DARK", Theme );
}

void tracks( PocketOSAppContext& c ) {
    for ( unsigned n = 0; n < 4; ++n ) {
        const unsigned i = track_page * 4 + n;
        const int x = 8 + int( n ) * ( TILE + GAP );

        if ( i >= engine.count() ) {
            button( c, { x, 58, TILE, 78 }, "+ INSTRUMENT", Add );
            continue;
        }

        const auto& t = engine.track( i );
        c.fill_rect( x, 58, TILE, 78, 7, i == channel ? accent( c ) : surface( c ) );
        const uint16_t ink = i == channel ? c.rgb565( 255, 255, 255 ) : text( c );
        label( c, { x + 8, 61, TILE - 16, 32 }, t.name(), NORMAL, false, ink );
        if ( target_count < targets.size() ) targets[target_count++] = { { x, 58, TILE, 36 }, TrackBase + int( i ) };

        c.fill_rect( x + 6, 96, TILE - 12, 31, 4, bg( c ) );

        for ( unsigned s = 0; s < STEPS; ++s ) {
            const int left = x + 9 + int( s ) * 13;
            const bool hit = t.steps & ( 1u << s );
            const bool head = engine.playing() && engine.step() == int( s );
            const uint16_t paint = hit ? accent( c ) : surface( c );
            c.fill_rect( left, 100, 11, 23, 1, paint );

            if ( head ) c.rect( left, 100, 11, 23, c.rgb565( 255, 192, 65 ) );
        }
    }
}

void main_synth( PocketOSAppContext& c ) {
    const auto& p = engine.track( channel ).patch;
    constexpr int y = 144, h = 200;
    constexpr int x0 = 8, x1 = x0 + TILE + GAP, x2 = x1 + TILE + GAP, x3 = x2 + TILE + GAP;
    float chart[64]{};

    panel( c, { x0, y, TILE, h }, "OSC A" );
    button( c, { x0 + 115, y + 3, 110, 31 }, waves[unsigned( p[WaveA] )], WaveAChange );

    for ( unsigned i = 0; i < 64; ++i ) {
        const float ph = float( i ) / 63;
        const float m = p[FM] * sinf( 2 * PI * ph * p[Ratio] );
        chart[i] = .5f + .47f * oscillator( unsigned( p[WaveA] ), ph, .001f, m );
    }
    plot( c, { x0 + 8, y + 39, TILE - 16, 60 }, chart, 64 );
    knob( c, Frequency, { x0 + 8, y + 102, 102, 96 } );
    knob( c, Mix, { x0 + 121, y + 102, 103, 96 } );

    panel( c, { x1, y, TILE, h }, "OSC B / FM" );
    button( c, { x1 + 137, y + 3, 88, 31 }, waves[unsigned( p[WaveB] )], WaveBChange );

    for ( unsigned i = 0; i < 64; ++i )
        chart[i] = .5f + .47f * oscillator( unsigned( p[WaveB] ), fmodf( float( i ) * p[Ratio] / 63, 1 ), .001f );

    plot( c, { x1 + 8, y + 39, TILE - 16, 60 }, chart, 64 );
    knob( c, Ratio, { x1 + 8, y + 102, 102, 96 } );
    knob( c, FM, { x1 + 121, y + 102, 103, 96 } );

    panel( c, { x2, y, TILE, h }, "NOISE & PITCH" );

    for ( unsigned i = 0; i < 64; ++i )
        chart[i] = p[Pitch] / 48 * expf( -float( i ) * 300 / ( 63 * p[PitchDecay] ) );

    plot( c, { x2 + 8, y + 39, TILE - 16, 60 }, chart, 64 );
    knob( c, Pitch, { x2 + 4, y + 102, 74, 96 } );
    knob( c, PitchDecay, { x2 + 79, y + 102, 74, 96 }, "DECAY" );
    knob( c, Noise, { x2 + 154, y + 102, 74, 96 } );

    panel( c, { x3, y, TILE, h }, "FILTER" );
    button( c, { x3 + 151, y + 3, 74, 31 }, p[Highpass] > .5f ? "HP" : "LP", FilterMode );

    for ( unsigned i = 0; i < 64; ++i ) {
        const float hz = 60 * powf( 18000.0f / 60, float( i ) / 63 );
        const float r = hz / p[Cutoff], k = 2 - 1.9f * p[Resonance];
        const float response = 1 / sqrtf( ( 1 - r * r ) * ( 1 - r * r ) + k * k * r * r );
        chart[i] = clamp( response * ( p[Highpass] > .5f ? r * r : 1 ) * .8f, 0, 1 );
    }

    plot( c, { x3 + 8, y + 39, TILE - 16, 60 }, chart, 64 );
    knob( c, Cutoff, { x3 + 8, y + 102, 102, 96 } );
    knob( c, Resonance, { x3 + 121, y + 102, 103, 96 } );

    panel( c, { 8, 352, 944, 126 }, "AMP ENVELOPE" );
    const float end = p[Gate] + p[Release];
    const auto env = [&]( float ms ) {
        const float d = std::max( 0.0f, 1 - ( ms - p[Attack] ) / p[Decay] );
        return ms < p[Attack] ? ms / p[Attack] : p[Sustain] + ( 1 - p[Sustain] ) * d * d;
    };

    for ( unsigned i = 0; i < 64; ++i ) {
        const float ms = end * i / 63;
        chart[i] = ms <= p[Gate] ? env( ms )
            : env( p[Gate] ) * std::max( 0.0f, 1 - ( ms - p[Gate] ) / p[Release] );
    }

    plot( c, { 16, 389, 280, 80 }, chart, 64 );
    constexpr Param bottom[] = { Attack, Decay, Sustain, Release, Drive, Level };

    for ( unsigned i = 0; i < 6; ++i )
        knob( c, bottom[i], { 309 + int( i ) * 106, 370, 102, 102 } );
}

void more( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, "MODULATION / VOICE / MIXER" );
    constexpr Param extra[] = { Detune, FMColor, LfoRate, LfoDepth, Bursts, BurstRate, Pan, Note, Gate, Highpass };
    for ( unsigned i = 0; i < 10; ++i )
        knob( c, extra[i], { 18 + int( i % 5 ) * 186, 183 + int( i / 5 ) * 121, 171, 118 } );
    button( c, { 18, 431, 205, 40 }, engine.track( channel ).patch[Pitched] ? "MIDI PITCH" : "FIXED PITCH", PitchedMode );
    button( c, { 233, 431, 172, 40 }, engine.track( channel ).muted ? "UNMUTE" : "MUTE", Mute );
    button( c, { 415, 431, 223, 40 }, "+ INSTRUMENT", Add );
    const char* info = engine.count() == MAX_TRACKS ? "12 / 12 TRACKS" : "UP TO 12 TRACKS";
    label( c, { 649, 431, 295, 40 }, info, SMALL, true );
}

void presets( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, "INSTRUMENT BANK / SYNTH PATCHES" );

    for ( unsigned n = 0; n < 8; ++n ) {
        const unsigned index = preset_page * 8 + n;
        if ( index >= 132 ) break;
        char name[64];
        if ( index < 4 ) snprintf( name, sizeof( name ), "%s", preset_title[index] );
        else snprintf( name, sizeof( name ), "%03u %s", index - 3, bank[index - 4].name );
        button( c, { 18 + int( n % 2 ) * 465, 186 + int( n / 2 ) * 56, 455, 50 }, name,
            PresetBase + int( index ), engine.track( channel ).preset == int( index ) );
    }

    button( c, { 18, 430, 135, 40 }, "PREV", Previous );
    button( c, { 807, 430, 135, 40 }, "NEXT", Next );
    char page[40];
    snprintf( page, sizeof( page ), "PAGE %u / 17", preset_page + 1 );
    label( c, { 161, 430, 640, 40 }, page, SMALL, true );
}

void pattern( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, "PATTERN / TAP STEPS" );

    for ( unsigned n = 0; n < 4; ++n ) {
        const unsigned i = track_page * 4 + n;
        if ( i >= engine.count() ) break;
        const int y = 184 + int( n ) * 59;
        label( c, { 18, y, 172, 52 }, engine.track( i ).name(), SMALL );

        for ( unsigned s = 0; s < STEPS; ++s ) {
            const int x = 192 + int( s ) * 46;
            char word[8];
            snprintf( word, sizeof( word ), "%u", s + 1 );
            PocketGUIButton b( { x, y, 42, 52 }, word );
            b.set_selected( ( engine.track( i ).steps & ( 1u << s ) ) != 0 );
            b.render( c );
            if ( engine.playing() && engine.step() == int( s ) ) c.rect( x, y, 42, 52, c.rgb565( 255, 192, 65 ) );
        }
    }

    button( c, { 18, 430, 135, 40 }, "PREV", Previous );
    button( c, { 807, 430, 135, 40 }, "NEXT", Next );
    label( c, { 161, 430, 640, 40 }, "EDIT ANY STEP WHILE PLAYING", SMALL, true );
}

void footer( PocketOSAppContext& c ) {
    button( c, { 8, 486, 260, 46 }, "BANK", OpenPresets, mode == Presets );
    button( c, { 278, 486, 136, 46 }, mode == More ? "BACK" : "MORE", OpenMore, mode == More );
    button( c, { 424, 486, 144, 46 }, workspace == Pattern ? "SYNTH" : "PATTERN", OpenPattern, mode == Pattern );
    button( c, { 578, 486, 120, 46 }, "INIT", Init );
    button( c, { 708, 486, 244, 46 }, "AUDITION", Audition, true );
}


void init( PocketOSAppContext& c ) {
    configure();
    stream = c.stream_pcm( pcm, nullptr );
}

void exit( PocketOSAppContext& c ) {
    // Preserve the project but detach synchronously when leaving the app.
    engine.stop();
    c.stream_pcm( nullptr, nullptr );
    stream = false;
    for ( auto& k : knobs ) k.cancel();
}

void update( PocketOSAppContext& c ) {
    if ( c.hidden() ) return;

    target_count = 0;
    for ( auto& k : knobs ) {
        if ( !k.dragging() ) k.set_visible( false );
    }

    c.clear( bg( c ) );
    if ( c.width() != WIDTH || c.height() != HEIGHT ) {
        c.center_text( "RIDDIM LAB / 960 x 540", c.height() / 2, NORMAL, text( c ) );
        return;
    }

    header( c );
    tracks( c );
    if ( mode == Synth ) main_synth( c );
    else if ( mode == More ) more( c );
    else if ( mode == Presets ) presets( c );
    else pattern( c );
    footer( c );
}

bool action( PocketOSAppContext& c, int a ) {
    if ( a >= PresetBase && a < PresetBase + 132 ) set_preset( a - PresetBase );
    else if ( a >= TrackBase && a < TrackBase + int( MAX_TRACKS ) ) select_channel( unsigned( a - TrackBase ) );
    else switch ( a ) {
    case Home: return c.launch_app( "LAUNCHER" );
    case Play:
        if ( engine.playing() ) engine.stop();
        else {
            if ( !stream ) stream = c.stream_pcm( pcm, nullptr );
            if ( stream ) engine.start();
        }
        break;
    case BpmDown: engine.tempo( engine.bpm() - 1 ); break;
    case BpmUp: engine.tempo( engine.bpm() + 1 ); break;
    case Theme: c.service_set_bool( "THEME", "toggle", true ); break;
    case WaveAChange: engine.set( channel, WaveA, fmodf( engine.track( channel ).patch[WaveA] + 1, 4 ) ); break;
    case WaveBChange: engine.set( channel, WaveB, fmodf( engine.track( channel ).patch[WaveB] + 1, 4 ) ); break;
    case FilterMode: engine.set( channel, Highpass, engine.track( channel ).patch[Highpass] > .5f ? 0 : 1 ); break;
    case Init: set_preset( -1 ); break;
    case Audition:
        if ( !stream ) stream = c.stream_pcm( pcm, nullptr );
        if ( stream ) engine.trigger( channel );
        break;
    case OpenMore: change_view( mode == More ? workspace : More ); break;
    case OpenPresets: change_view( mode == Presets ? workspace : Presets ); break;
    case OpenPattern: change_view( workspace == Pattern ? Synth : Pattern ); break;
    case Close: change_view( Synth ); break;
    case Previous:
        if ( mode == Presets ) { if ( preset_page ) --preset_page; }
        else if ( track_page ) select_channel( ( track_page - 1 ) * 4 );
        break;
    case Next:
        if ( mode == Presets ) { if ( preset_page < 16 ) ++preset_page; }
        else if ( ( track_page + 1 ) * 4 < engine.count() ) select_channel( ( track_page + 1 ) * 4 );
        break;
    case Add:
        if ( engine.add() ) select_channel( engine.count() - 1 );
        break;
    case Mute: engine.mute( channel ); break;
    case PitchedMode: engine.set( channel, Pitched, engine.track( channel ).patch[Pitched] ? 0 : 1 ); break;
    default: return false;
    }
    c.invalidate();
    return true;
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    // Persistent knobs own their drag. No UI action resets the audio clock.
    for ( auto& k : knobs )
        if ( k.dragging() && k.event( c, e ) ) return true;

    for ( auto& k : knobs )
        if ( k.visible() && k.event( c, e ) ) return true;

    if ( e.type != PocketOSEventType::Tap ) return false;

    for ( unsigned i = 0; i < target_count; ++i ) {
        const auto& target = targets[i];
        PocketGUIButton hit( target.bounds, "" );
        if ( hit.event( c, e ) ) return action( c, target.action );
    }

    if ( e.x >= 652 && e.x < 780 && e.y >= 8 && e.y < 51 ) {
        engine.master( float( e.x - 652 ) / 127 );
        c.invalidate();
        return true;
    }

    if ( mode == Pattern && e.y >= 184 && e.y < 420 && e.x >= 192 && e.x < 928 ) {
        const unsigned i = track_page * 4 + unsigned( e.y - 184 ) / 59;
        const unsigned s = unsigned( e.x - 192 ) / 46;
        engine.toggle( i, s );
        c.invalidate();
        return true;
    }

    if ( e.y >= 96 && e.y < 127 && e.x >= 8 ) {
        const unsigned n = unsigned( e.x - 8 ) / ( TILE + GAP );
        const int cell = ( e.x - 8 ) % ( TILE + GAP ) - 9;
        if ( n < 4 && cell >= 0 && cell < 16 * 13 ) {
            engine.toggle( track_page * 4 + n, unsigned( cell ) / 13 );
            c.invalidate();
            return true;
        }
    }

    return false;
}

} // namespace


const Engine& state() { return engine; }
unsigned selected() { return channel; }
int view() { return int( mode ); }
bool attached() { return stream; }

PocketOSApp descriptor() {
    return make_descriptor( "RIDDIM", "Live synthesis and groovebox", pocket_os_app_icon( "AUDIO" ),
        init, update, exit, event, nullptr, 0, nullptr, 0, 0x2CBF, true, true );
}

} // namespace riddim_live
