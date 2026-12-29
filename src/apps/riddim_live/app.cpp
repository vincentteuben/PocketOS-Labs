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
#include <cstring>

namespace riddim_live {
namespace {

using namespace pocketos;
using namespace pocketos_app;
namespace v2 = riddim::v2;

constexpr int WIDTH = 960, HEIGHT = 540;
constexpr int TILE = 232, GAP = 6;
constexpr PocketOSTextSize SMALL = PocketOSTextSize::Small;
constexpr PocketOSTextSize NORMAL = PocketOSTextSize::Normal;

// The standalone studio remains 960x540. The shared 1280x720 Labs device
// scales native PocketGUI geometry as one canvas (not a second OS or renderer).
constexpr int geom( int n ) {
#ifdef POCKETOS_LABS_ALLINONE
    return n * 4 / 3;
#else
    return n;
#endif
}
constexpr int logical( int n ) {
#ifdef POCKETOS_LABS_ALLINONE
    return ( n * 3 + 2 ) / 4;
#else
    return n;
#endif
}
PocketGUIRect geometry( PocketGUIRect r ) {
    return { geom( r.x ), geom( r.y ), geom( r.x + r.w ) - geom( r.x ), geom( r.y + r.h ) - geom( r.y ) };
}


enum View { Synth, More, Presets, Pattern, Sampler, Keys, Mixer, Arrangement, Project, Advanced };
enum Action {
    Home, Play, BpmDown, BpmUp, Theme, WaveAChange, WaveBChange, FilterMode, Init, Audition,
    OpenMore, OpenPresets, OpenPattern, Close, Previous, Next, Add, Mute, PitchedMode,
    OpenAdvanced, OpenSample, OpenKeys, OpenMixer, OpenArrangement, OpenProject, BankSource,
    AddBank, AddSample, PatternPrevious, PatternNext, PatternNew, StepPrevious, StepNext, Record,
    SampleBuiltin, SampleLoad, SampleCapture, SampleNormalize, SampleMode, SampleSelect,
    KeyStepDown, KeyStepUp, VelocityDown, VelocityUp, LengthDown, LengthUp, OctaveDown, OctaveUp,
    Rest, ReleaseCell, ClearCell, MasterDown, MasterUp, MasterMute, OrderAdd, OrderRemove,
    OrderUp, OrderDown, RepeatDown, RepeatUp, SaveProject, LoadProject,
    TrackBase = 100, PresetBase = 200, MixerMute = 400, MixerSolo = 420, ExampleBase = 440, ProjectSlotBase = 450
};

struct Target { PocketGUIRect bounds; int action; };

Studio engine;
unsigned channel = 0, track_page = 0, preset_page = 0, bank_source = 0;
bool bank_add = false;
std::array<PocketGUIKnob, 8> extra_knobs;
PocketGUIPianoKeyboard keyboard;
PocketGUIWaveformView waveform;
PocketGUIDataGrid order_grid;
std::array<PocketGUILevelMeter, 4> meters;
std::array<WaveformPeak, 928> wave_bins{};
v2::PcmAsset wave_source{};
int16_t wave_gain = 0;
size_t wave_count = 0;
char extra_displays[8][24]{};
View mode = Arrangement, workspace = Pattern;
std::array<PocketGUIKnob, ParameterCount> knobs;
char displays[ParameterCount][24]{};
std::array<Target, 80> targets{};
unsigned target_count = 0;
bool configured = false;

constexpr const char* waves[] = { "SINE", "TRI", "SAW", "SQUARE" };
constexpr const char* preset_title[] = { "KICK", "CLAP", "OPEN HAT", "CLOSED HAT" };

uint16_t bg( PocketOSAppContext& c ) { return c.theme_color( BG0 ); }
uint16_t surface( PocketOSAppContext& c ) { return c.theme_color( BG1 ); }
uint16_t text( PocketOSAppContext& c ) { return c.theme_color( STD1 ); }
uint16_t accent( PocketOSAppContext& c ) { return c.theme_color( ACC1 ); }


void label( PocketOSAppContext& c, PocketGUIRect r, const char* words,
    PocketOSTextSize size = SMALL, bool center = false, uint16_t color = 0 ) {
    PocketGUILabel item( geometry( r ), words, size, color ? color : text( c ),
        center ? PocketGUITextAlign::Center : PocketGUITextAlign::Left );
    item.render( c );
}

void button( PocketOSAppContext& c, PocketGUIRect r, const char* words, int action, bool active = false ) {
    r = geometry( r );
    PocketGUIButton item( r, words );
    item.set_selected( active );
    item.render( c );

    if ( target_count < targets.size() ) targets[target_count++] = { r, action };
}

void panel( PocketOSAppContext& c, PocketGUIRect r, const char* title ) {
    const auto physical = geometry( r );
    c.gui_panel( physical.x, physical.y, physical.w, physical.h, geom( 8 ), true );
    label( c, { r.x + 10, r.y + 3, r.w - 20, 32 }, title, NORMAL );
}

void plot( PocketOSAppContext& c, PocketGUIRect r, const float* values, unsigned count ) {
    r = geometry( r );
    c.fill_rect( r.x, r.y, r.w, r.h, geom( 5 ), bg( c ) );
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

    keyboard.set_focused( true );
    keyboard.set_range( 60, 84 );
    keyboard.set_callback( []( void*, uint32_t token, uint8_t pitch, bool pressed ) {
        engine.key( channel, token, pitch, pressed );
    }, nullptr );
    waveform.set_callback( []( void*, WaveformRange r ) {
        engine.draft.sample.start_frame = r.start;
        engine.draft.sample.end_frame = r.end;
        engine.clampTrimGain();
        if ( engine.instrument( channel ).type == v2::InstrumentType::Sample ) engine.applySample( channel );
    }, nullptr );
    order_grid.set_focused( true );
    order_grid.set_source( []( void*, DataGridLabel kind, DataGridCell cell, char* out, size_t n ) {
        if ( kind == DataGridLabel::RowHeader ) { snprintf( out, n, "%02u", unsigned( cell.row + 1 ) ); return; }
        if ( kind == DataGridLabel::ColumnHeader ) { snprintf( out, n, "%s", cell.column ? "REPEATS" : "PATTERN" ); return; }
        v2::OrderEntry entry{}; v2::Pattern part{};
        if ( engine.song().orderAt( cell.row, entry ) != v2::Result::Ok ) return;
        if ( cell.column ) snprintf( out, n, "%u", unsigned( entry.repeats ) );
        else if ( v2::findPattern( engine.song(), entry.pattern, part ) == v2::Result::Ok ) snprintf( out, n, "%s", part.name.value );
    }, []( void*, DataGridAction, DataGridCell cell ) { engine.order_index = cell.row; }, nullptr );
    for ( auto& m : meters ) {
        m.configure( {}, 2 ); m.set_orientation( PocketGUIOrientation::Horizontal ); m.set_segmented( true );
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
    k.set_bounds( geometry( bounds ) );
    k.set_visible( true );
    k.set_domain_value( value );
    format( p, value, displays[p], sizeof( displays[p] ) );
    k.set_label( name ? name : controls[p].name, nullptr );
    k.render( c );
    // The muted theme token is intentionally subtle. Numeric editing needs
    // stronger contrast in the dark theme, so use a normal native label.
    const int th = logical( c.text_height( SMALL ) );
    label( c, { bounds.x, bounds.y + bounds.h - th - 3, bounds.w, th }, displays[p], SMALL, true );
}

void refresh_sample() {
    engine.sampleEditor( channel ); wave_count = 0; wave_source = {}; waveform.clear();
}

void change_view( View next ) {
    for ( auto& k : knobs ) k.cancel();
    for ( auto& k : extra_knobs ) k.cancel();
    keyboard.cancel(); waveform.cancel();
    if ( next == Sampler ) refresh_sample();
    if ( next == Presets ) preset_page = 0;
    mode = next;
    if ( next == Pattern || next == Synth ) workspace = next;
}

void select_channel( unsigned i ) {
    if ( i >= engine.count() ) return;
    channel = i;
    track_page = i / 4;
    sync_knobs();
    if ( mode == Sampler ) refresh_sample();
    else if ( ( mode == Synth || mode == Advanced ) && engine.instrument( channel ).type == v2::InstrumentType::Sample )
        change_view( Sampler );
}

void set_preset( int p ) {
    if ( bank_add ) {
        if ( !engine.add() ) return;
        select_channel( engine.count() - 1 ); bank_add = false;
    }
    engine.preset( channel, p );
    sync_knobs();
    change_view( Synth );
}


void header( PocketOSAppContext& c ) {
    button( c, { 8, 8, 66, 42 }, "HOME", Home );
    constexpr const char* titles[] = { "RIDDIM / SYNTH", "RIDDIM / MORE", "RIDDIM / BANK", "RIDDIM / PATTERN",
        "RIDDIM / SAMPLER", "RIDDIM / KEYS", "RIDDIM / MIXER", "RIDDIM / SONG", "RIDDIM / PROJECT", "RIDDIM / ADVANCED" };
    label( c, { 83, 8, 208, 42 }, titles[mode], NORMAL );
    if ( engine.playing() )
        label( c, { 253, 8, 42, 42 }, "LIVE", SMALL, true, c.rgb565( 0, 170, 80 ) );
    button( c, { 301, 8, 130, 42 }, engine.playing() ? "STOP" : ( mode == Arrangement || ( mode == Project && engine.song().orderCount() > 1 ) ) ? "PLAY SONG" : "PLAY", Play, engine.playing() );
    button( c, { 440, 8, 48, 42 }, "-", BpmDown );
    char bpm[24];
    snprintf( bpm, sizeof( bpm ), "%d BPM", engine.bpm() );
    label( c, { 488, 8, 101, 42 }, bpm, NORMAL, true );
    button( c, { 592, 8, 48, 42 }, "+", BpmUp );
    label( c, { 652, 8, 82, 20 }, "MASTER", SMALL );
    c.gui_progress( geom( 652 ), geom( 34 ), geom( 128 ), clamp( engine.master(), 0, 1 ), accent( c ) );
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
        c.fill_rect( geom( x ), geom( 58 ), geom( TILE ), geom( 78 ), geom( 7 ), i == channel ? accent( c ) : surface( c ) );
        const uint16_t ink = i == channel ? c.rgb565( 255, 255, 255 ) : text( c );
        label( c, { x + 8, 61, TILE - 16, 32 }, t.name(), NORMAL, false, ink );
        if ( target_count < targets.size() ) targets[target_count++] = { geometry( { x, 58, TILE, 36 } ), TrackBase + int( i ) };

        c.fill_rect( geom( x + 6 ), geom( 96 ), geom( TILE - 12 ), geom( 31 ), geom( 4 ), bg( c ) );

        for ( unsigned s = 0; s < STEPS; ++s ) {
            const int left = x + 9 + int( s ) * 13;
            const bool hit = t.steps & ( 1u << s );
            const bool head = engine.playing() && engine.step() == int( s );
            const uint16_t paint = hit ? accent( c ) : surface( c );
            c.fill_rect( geom( left ), geom( 100 ), geom( 11 ), geom( 23 ), geom( 1 ), paint );

            if ( head ) c.rect( geom( left ), geom( 100 ), geom( 11 ), geom( 23 ), c.rgb565( 255, 192, 65 ) );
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
        if ( ms < p[Attack] && p[Attack] > 0 ) return ms / p[Attack];
        const float d = p[Decay] > 0 ? std::max( 0.0f, 1 - ( ms - p[Attack] ) / p[Decay] ) : 0;
        return p[Sustain] + ( 1 - p[Sustain] ) * d * d;
    };

    for ( unsigned i = 0; i < 64; ++i ) {
        const float ms = end * i / 63;
        chart[i] = ms <= p[Gate] ? env( ms )
            : p[Release] > 0 ? env( p[Gate] ) * std::max( 0.0f, 1 - ( ms - p[Gate] ) / p[Release] ) : 0;
    }

    plot( c, { 16, 389, 280, 80 }, chart, 64 );
    constexpr Param bottom[] = { Attack, Decay, Sustain, Release, Drive, Level };

    for ( unsigned i = 0; i < 6; ++i )
        knob( c, bottom[i], { 309 + int( i ) * 106, 370, 102, 102 } );
}

void advanced( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, "MODULATION / VOICE / MIXER" );
    constexpr Param extra[] = { Detune, FMColor, LfoRate, LfoDepth, Bursts, BurstRate, Pan, Note, Gate, Highpass };
    for ( unsigned i = 0; i < 10; ++i )
        knob( c, extra[i], { 18 + int( i % 5 ) * 186, 183 + int( i / 5 ) * 121, 171, 118 } );
    button( c, { 18, 431, 205, 40 }, engine.track( channel ).patch[Pitched] ? "MIDI PITCH" : "FIXED PITCH", PitchedMode );
    button( c, { 233, 431, 172, 40 }, engine.track( channel ).muted ? "UNMUTE" : "MUTE", Mute );
    button( c, { 415, 431, 223, 40 }, "+ INSTRUMENT", Add );
    char info[40]; snprintf( info, sizeof info, "%u / %u TRACKS", engine.count(), unsigned( engine.song().limits().channels ) );
    label( c, { 649, 431, 295, 40 }, info, SMALL, true );
}

void menu( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, "WORKSPACES" );
    constexpr const char* names[] = { "ADVANCED", "BANK", "SAMPLER", "KEYS", "MIXER", "SONG", "PROJECT", "PATTERN" };
    constexpr Action actions[] = { OpenAdvanced, OpenPresets, OpenSample, OpenKeys, OpenMixer, OpenArrangement, OpenProject, Close };

    for ( unsigned n = 0; n < 8; ++n )
        button( c, { 18 + int( n % 4 ) * 233, 190 + int( n / 4 ) * 102, 224, 82 }, names[n], actions[n] );

    button( c, { 18, 431, 188, 40 }, "ADD BANK", AddBank );
    button( c, { 216, 431, 189, 40 }, "ADD SAMPLE", AddSample );
    button( c, { 415, 431, 223, 40 }, "+ INSTRUMENT", Add );
    char info[48]; snprintf( info, sizeof info, "%u TRACKS", engine.count() );
    label( c, { 649, 431, 295, 40 }, info, SMALL, true );
}

unsigned bank_count() { return bank_source == 0 ? 132 : bank_source == 1 ? 128 : v2::preset_count; }
const char* bank_key() { return bank_source == 1 ? v2::mapped_bank_key : v2::local_bank_key; }

void presets( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, bank_add ? "ADD INSTRUMENT / BANK" : "INSTRUMENT BANK / SYNTH PATCHES" );
    button( c, { 596, 149, 346, 32 }, bank_source == 0 ? "SOURCE: LIVE FM" :
        bank_source == 1 ? "SOURCE: LEGACY GM" : "SOURCE: LEGACY LOCAL", BankSource );

    for ( unsigned n = 0; n < 8; ++n ) {
        const unsigned index = preset_page * 8 + n;
        if ( index >= bank_count() ) break;

        char name[68];
        bool active = false;
        if ( bank_source == 0 ) {
            if ( index < 4 ) snprintf( name, sizeof name, "%s", preset_title[index] );
            else snprintf( name, sizeof name, "%03u %s", index - 3, bank[index - 4].name );
            active = engine.track( channel ).preset == int( index );
        } else {
            v2::BankPatch b{}; b.bank.assign( bank_key() ); b.program = uint8_t( index );
            snprintf( name, sizeof name, "%03u %s", index + 1, v2::bankName( b ) );
            const auto inst = engine.instrument( channel );
            active = inst.type == v2::InstrumentType::Bank && v2::sameText( inst.bank.bank.value, bank_key() ) &&
                inst.bank.program == index;
        }
        button( c, { 18 + int( n % 2 ) * 465, 186 + int( n / 2 ) * 56, 455, 50 }, name,
            PresetBase + int( index ), active );
    }
    button( c, { 18, 430, 135, 40 }, "PREV", Previous );
    button( c, { 807, 430, 135, 40 }, "NEXT", Next );
    char page[40]; snprintf( page, sizeof page, "PAGE %u / %u", preset_page + 1, ( bank_count() + 7 ) / 8 );
    label( c, { 161, 430, 430, 40 }, page, SMALL, true );
    if ( bank_add ) label( c, { 591, 430, 210, 40 }, "ADD MODE", SMALL, true );
}

void pattern( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, "PATTERN / TAP STEPS" );

    for ( unsigned n = 0; n < 4; ++n ) {
        const unsigned i = track_page * 4 + n;
        if ( i >= engine.count() ) break;
        const int y = 184 + int( n ) * 59;
        const auto track = engine.track( i );
        button( c, { 18, y, 172, 52 }, track.name(), TrackBase + int( i ), i == channel );

        for ( unsigned s = 0; s < STEPS && engine.step_page + s < engine.pattern().steps; ++s ) {
            const int x = 192 + int( s ) * 46;
            char word[8];
            if ( track.releases & ( 1u << s ) ) snprintf( word, sizeof word, "OFF" );
            else snprintf( word, sizeof( word ), "%u", engine.step_page + s + 1 );
            PocketGUIButton b( geometry( { x, y, 42, 52 } ), word );
            b.set_selected( ( track.steps & ( 1u << s ) ) != 0 );
            b.render( c );
            if ( engine.playing() && engine.step() == int( s ) ) c.rect( geom( x ), geom( y ), geom( 42 ), geom( 52 ), c.rgb565( 255, 192, 65 ) );
        }
    }

    button( c, { 18, 430, 135, 40 }, "PREV", Previous );
    button( c, { 807, 430, 135, 40 }, "NEXT", Next );
    button( c, { 161, 430, 58, 40 }, "<", PatternPrevious );
    char part[72]; snprintf( part, sizeof part, "%s / %u STEPS", engine.pattern().name.value, engine.pattern().steps );
    label( c, { 225, 430, 256, 40 }, part, SMALL, true );
    button( c, { 487, 430, 60, 40 }, ">", PatternNext );
    button( c, { 553, 430, 97, 40 }, "NEW", PatternNew );
    button( c, { 656, 430, 145, 40 }, engine.recording() ? "REC ON" : "REC", Record, engine.recording() );
    if ( engine.pattern().steps > 16 ) {
        button( c, { 630, 149, 144, 32 }, "STEP PAGE -", StepPrevious );
        button( c, { 790, 149, 152, 32 }, "STEP PAGE +", StepNext );
    }
}

void extra_knob( PocketOSAppContext& c, unsigned i, PocketGUIRect r, float value,
    float lo, float hi, float step, const char* name, const char* unit ) {
    auto& k = extra_knobs[i];
    if ( !k.dragging() ) {
        k.configure( lo, hi, step, value );
        k.set_domain_value( value );
    }
    k.set_bounds( geometry( r ) ); k.set_visible( true );
    snprintf( extra_displays[i], sizeof extra_displays[i], "%.1f%s", double( value ), unit );
    k.set_label( name, extra_displays[i] ); k.render( c );
}

void update_wave() {
    auto a = engine.draftAsset();
    if ( !a.samples || !a.frames ) { waveform.clear(); wave_count = 0; return; }
    const size_t n = std::min( size_t( a.frames ), wave_bins.size() );
    const auto gain = engine.draft.sample.gain_centidb;
    const bool changed = !wave_count || wave_count != n || wave_source.samples != a.samples || wave_source.frames != a.frames || wave_source.rate != a.rate;
    if ( !changed && gain == wave_gain ) return;
    if ( !build_waveform_peaks( a.samples, size_t( a.frames ) * a.channels, a.frames, a.channels, wave_bins.data(), n ) ) return;
    if ( gain ) {
        const float amplitude = v2::sampleAmplitude( gain );
        for ( size_t j = 0; j < n; ++j ) {
            wave_bins[j].low = v2::scaleSample( wave_bins[j].low, amplitude );
            wave_bins[j].high = v2::scaleSample( wave_bins[j].high, amplitude );
        }
    }
    if ( changed ) {
        waveform.set_data( wave_bins.data(), n, a.frames, a.rate );
        waveform.set_trim( { engine.draft.sample.start_frame, engine.draft.sample.end_frame } );
    }
    wave_count = n; wave_source = a; wave_gain = gain;
}
void sample_screen( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, engine.draft.name.value );
    button( c, { 18, 184, 210, 44 }, "BUILT-IN KICK", SampleBuiltin );
    button( c, { 238, 184, 250, 44 }, "LOAD WAV", SampleLoad );
    button( c, { 498, 184, 190, 44 }, engine.capturing ? "STOP REC" : "RECORD", SampleCapture, engine.capturing );
    button( c, { 698, 184, 244, 44 }, "NORMALIZE", SampleNormalize );
    waveform.set_bounds( geometry( { 18, 237, 924, 101 } ) ); update_wave(); waveform.render( c );
    label( c, { 18, 339, 924, 24 }, engine.status(), SMALL, true );
    const auto& p = engine.draft.sample;
    extra_knob( c, 0, { 18, 360, 184, 108 }, p.pitch_semitones, -24, 24, 1, "PITCH", " st" );
    extra_knob( c, 1, { 212, 360, 184, 108 }, p.gain_centidb / 100.f, -96, std::max( -95.9f, engine.safeGain() / 100.f ), .1f, "GAIN", " dB" );
    extra_knob( c, 2, { 406, 360, 184, 108 }, p.release_ms, 0, 5000, 10, "RELEASE", " ms" );
    button( c, { 600, 367, 342, 44 }, p.mode == v2::SampleMode::Loop ? "MODE: LOOP" : "MODE: ONE SHOT", SampleMode );
    button( c, { 600, 421, 342, 44 }, "SELECT SAMPLE", SampleSelect, true );
}

void keys_screen( PocketOSAppContext& c ) {
    char heading[96]; snprintf( heading, sizeof heading, "KEYBOARD / %s / STEP %02u", engine.channel( channel ).name.value, engine.edit_step + 1 );
    panel( c, { 8, 144, 944, 334 }, heading );
    button( c, { 18, 184, 90, 44 }, "STEP -", KeyStepDown );
    button( c, { 118, 184, 90, 44 }, "STEP +", KeyStepUp );
    button( c, { 218, 184, 44, 44 }, "-", VelocityDown );
    char val[24]; snprintf( val, sizeof val, "VEL %u", engine.velocity ); label( c, { 264, 184, 112, 44 }, val, SMALL, true );
    button( c, { 379, 184, 44, 44 }, "+", VelocityUp );
    button( c, { 433, 184, 44, 44 }, "-", LengthDown );
    snprintf( val, sizeof val, "LEN %u", engine.note_steps ); label( c, { 479, 184, 112, 44 }, val, SMALL, true );
    button( c, { 594, 184, 44, 44 }, "+", LengthUp );
    button( c, { 648, 184, 294, 44 }, engine.recording() ? "REC ON" : "REC", Record, engine.recording() );
    keyboard.set_bounds( geometry( { 18, 238, 924, 171 } ) ); keyboard.render( c );
    constexpr const char* names[] = { "OCTAVE -", "OCTAVE +", "REST", "OFF", "CLEAR CELL", "DONE" };
    constexpr Action actions[] = { OctaveDown, OctaveUp, Rest, ReleaseCell, ClearCell, Close };
    for ( unsigned i = 0; i < 6; ++i ) button( c, { 18 + int( i ) * 155, 420, 149, 44 }, names[i], actions[i] );
}

void mixer_screen( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, "MIXER / LIVE CHANNEL LEVELS" );
    for ( unsigned n = 0; n < 4; ++n ) {
        const unsigned idx = track_page * 4 + n;
        if ( idx >= engine.count() ) break;
        const int x = 18 + int( n ) * 233;
        const auto ch = engine.channel( idx );
        label( c, { x, 185, 225, 28 }, ch.name.value, SMALL, true );
        extra_knob( c, n * 2, { x, 216, 110, 106 }, ch.mix.gain_centidb / 100.f, -96, 12, .5f, "GAIN", " dB" );
        extra_knob( c, n * 2 + 1, { x + 113, 216, 110, 106 }, ch.mix.pan_permille / 10.f, -100, 100, 1, "PAN", "%" );
        auto& m = meters[n]; m.set_bounds( geometry( { x, 325, 225, 37 } ) );
        const auto l = engine.channelLevel( idx );
        if ( l.available ) {
            m.update( 0, l.peak_left_centidbfs, l.clipped, c.millis() );
            m.update( 1, l.peak_right_centidbfs, l.clipped, c.millis() );
        } else { m.unavailable( 0 ); m.unavailable( 1 ); }
        m.render( c );
        button( c, { x, 368, 109, 43 }, ch.mix.mute ? "MUTED" : "MUTE", MixerMute + int( idx ), ch.mix.mute );
        button( c, { x + 114, 368, 109, 43 }, ch.mix.solo ? "SOLO ON" : "SOLO", MixerSolo + int( idx ), ch.mix.solo );
    }
    button( c, { 18, 430, 145, 40 }, "< CHANNEL", Previous );
    button( c, { 173, 430, 145, 40 }, "CHANNEL >", Next );
    button( c, { 328, 430, 145, 40 }, "MASTER -", MasterDown );
    button( c, { 483, 430, 145, 40 }, "MASTER +", MasterUp );
    button( c, { 638, 430, 304, 40 }, engine.song().master().mute ? "MASTER MUTED" : "MASTER MUTE", MasterMute, engine.song().master().mute );
}

void arrangement_screen( PocketOSAppContext& c ) {
    char title[80]; snprintf( title, sizeof title, "SONG / %s", engine.song().name().value );
    panel( c, { 8, 144, 944, 334 }, title );
    button( c, { 18, 184, 150, 44 }, "PATTERN -", PatternPrevious );
    label( c, { 178, 184, 294, 44 }, engine.pattern().name.value, NORMAL, true );
    button( c, { 482, 184, 150, 44 }, "PATTERN +", PatternNext );
    button( c, { 642, 184, 300, 44 }, "NEW PATTERN", PatternNew );
    order_grid.set_bounds( geometry( { 18, 237, 924, 132 } ) );
    order_grid.set_geometry( geom( 390 ), geom( 40 ), geom( 75 ), geom( 28 ) );
    if ( order_grid.model().rows() != engine.song().orderCount() || order_grid.model().columns() != 2 )
        order_grid.model().dimensions( uint32_t( engine.song().orderCount() ), 2 );
    if ( engine.song().orderCount() && order_grid.model().selection().row != engine.order_index )
        order_grid.model().select( { engine.order_index, 0 } );
    order_grid.render( c );
    label( c, { 18, 371, 924, 40 }, "PLAY SONG / START FIRST ENTRY / END AFTER LAST REPEAT", SMALL, true );
    constexpr const char* names[] = { "ADD PATTERN", "REMOVE", "MOVE UP", "MOVE DOWN", "REPEATS -", "REPEATS +" };
    constexpr Action actions[] = { OrderAdd, OrderRemove, OrderUp, OrderDown, RepeatDown, RepeatUp };
    for ( unsigned i = 0; i < 6; ++i ) button( c, { 18 + int( i ) * 155, 430, 149, 40 }, names[i], actions[i] );
}

void project_screen( PocketOSAppContext& c ) {
    panel( c, { 8, 144, 944, 334 }, "PROJECT / FACTORY SONGS" );
    for ( unsigned i = 0; i < factory::Count; ++i ) {
        button( c, { 18 + int( i % 3 ) * 309, 179 + int( i / 3 ) * 44, 302, 40 },
            factory::songs[i].button, ExampleBase + int( i ),
            std::strcmp( engine.song().name().value, factory::songs[i].title ) == 0 );
    }
    char info[100]; snprintf( info, sizeof info, "%s / %d BPM / %u TRACKS / %u PATTERNS",
        engine.song().name().value, engine.bpm(), engine.count(), unsigned( engine.song().patternCount() ) );
    label( c, { 18, 269, 924, 40 }, info, NORMAL, true );
    label( c, { 18, 311, 180, 43 }, "LOCAL SAVE SLOT", SMALL );
    for ( unsigned i = 0; i < factory::Count; ++i ) {
        char word[8]; snprintf( word, sizeof word, "%u", i + 1 );
        button( c, { 200 + int( i ) * 124, 311, 118, 43 }, word, ProjectSlotBase + int( i ), engine.project_slot == i );
    }
    char save[32], load[32];
    snprintf( save, sizeof save, "SAVE SLOT %u", engine.project_slot + 1 );
    snprintf( load, sizeof load, "OPEN SLOT %u", engine.project_slot + 1 );
    button( c, { 18, 363, 455, 78 }, save, SaveProject, true );
    button( c, { 485, 363, 455, 78 }, load, LoadProject );
    label( c, { 18, 442, 924, 30 }, engine.status(), SMALL, true );
}

void footer( PocketOSAppContext& c ) {
    button( c, { 8, 486, 260, 46 }, "BANK", OpenPresets, mode == Presets );
    button( c, { 278, 486, 136, 46 }, mode == More ? "BACK" : "MORE", OpenMore, mode == More );
    button( c, { 424, 486, 144, 46 }, mode == Pattern ? engine.instrument( channel ).type == v2::InstrumentType::Sample ? "SAMPLE" : "SYNTH" : "PATTERN", OpenPattern, mode == Pattern );
    button( c, { 578, 486, 120, 46 }, "INIT", Init );
    button( c, { 708, 486, 244, 46 }, "AUDITION", Audition, true );
}


void init( PocketOSAppContext& c ) {
    configure();
    engine.begin( c );
}

void exit( PocketOSAppContext& c ) {
    // Preserve the project but detach synchronously when leaving the app.
    engine.leave( c );
    for ( auto& k : knobs ) k.cancel();
    for ( auto& k : extra_knobs ) k.cancel();
    keyboard.cancel(); waveform.cancel();
}

void update( PocketOSAppContext& c ) {
    if ( c.hidden() ) return;

    engine.service( c );
    target_count = 0;
    for ( auto& k : extra_knobs ) if ( !k.dragging() ) k.set_visible( false );
    for ( auto& k : knobs ) {
        if ( !k.dragging() ) k.set_visible( false );
    }

    c.clear( bg( c ) );
#ifdef POCKETOS_LABS_ALLINONE
    if ( c.width() != geom( WIDTH ) || c.height() != geom( HEIGHT ) ) {
#else
    if ( c.width() != WIDTH || c.height() != HEIGHT ) {
#endif
        c.center_text( "RIDDIM LAB / 960 x 540", c.height() / 2, NORMAL, text( c ) );
        return;
    }

    header( c );
    tracks( c );
    if ( mode == Synth ) main_synth( c );
    else if ( mode == More ) menu( c );
    else if ( mode == Advanced ) advanced( c );
    else if ( mode == Presets ) presets( c );
    else if ( mode == Sampler ) sample_screen( c );
    else if ( mode == Keys ) keys_screen( c );
    else if ( mode == Mixer ) mixer_screen( c );
    else if ( mode == Arrangement ) arrangement_screen( c );
    else if ( mode == Project ) project_screen( c );
    else pattern( c );
    footer( c );
}

bool action( PocketOSAppContext& c, int a ) {
    if ( a >= PresetBase && a < PresetBase + 132 ) {
        const unsigned p = unsigned( a - PresetBase );
        if ( bank_source == 0 ) set_preset( int( p ) );
        else {
            if ( bank_add ) {
                if ( !engine.add() ) return true;
                select_channel( engine.count() - 1 ); bank_add = false;
            }
            engine.legacyBank( channel, bank_key(), p );
            sync_knobs(); change_view( Synth );
        }
    } else if ( a >= ExampleBase && a < ExampleBase + factory::Count ) {
        if ( engine.loadExample( c, unsigned( a - ExampleBase ) ) ) {
            bank_add = false; select_channel( 0 ); change_view( engine.song().orderCount() > 1 ? Arrangement : Pattern );
        }
    } else if ( a >= ProjectSlotBase && a < ProjectSlotBase + factory::Count ) {
        engine.project_slot = unsigned( a - ProjectSlotBase );
    } else if ( a >= MixerMute && a < MixerMute + int( MAX_TRACKS ) ) engine.mute( unsigned( a - MixerMute ) );
    else if ( a >= MixerSolo && a < MixerSolo + int( MAX_TRACKS ) ) {
        const unsigned i = unsigned( a - MixerSolo ); auto m = engine.channel( i ).mix; m.solo = !m.solo; engine.mix( i, m );
    } else if ( a >= TrackBase && a < TrackBase + int( MAX_TRACKS ) ) select_channel( unsigned( a - TrackBase ) );
    else switch ( a ) {
    case Home: return c.launch_app( "LAUNCHER" );
    case Play: engine.play( c, mode == Arrangement || ( mode == Project && engine.song().orderCount() > 1 ) ); break;
    case BpmDown: engine.tempo( engine.bpm() - 1 ); break;
    case BpmUp: engine.tempo( engine.bpm() + 1 ); break;
    case Theme: c.service_set_bool( "THEME", "toggle", true ); break;
    case WaveAChange: engine.set( channel, WaveA, fmodf( engine.track( channel ).patch[WaveA] + 1, 4 ) ); break;
    case WaveBChange: engine.set( channel, WaveB, fmodf( engine.track( channel ).patch[WaveB] + 1, 4 ) ); break;
    case FilterMode: engine.set( channel, Highpass, engine.track( channel ).patch[Highpass] > .5f ? 0 : 1 ); break;
    case Init: bank_add = false; set_preset( -1 ); break;
    case Audition:
        if ( mode == Sampler ) engine.auditionSample( c );
        else engine.audition( c, channel );
        break;
    case OpenMore: change_view( mode == More ? workspace : More ); break;
    case OpenAdvanced:
        if ( engine.instrument( channel ).type == v2::InstrumentType::Sample ) change_view( Sampler );
        else change_view( Advanced );
        break;
    case OpenSample: change_view( Sampler ); break;
    case OpenKeys: change_view( Keys ); break;
    case OpenMixer: change_view( Mixer ); break;
    case OpenArrangement: change_view( Arrangement ); break;
    case OpenProject: change_view( Project ); break;
    case OpenPresets: bank_add = false; change_view( mode == Presets ? workspace : Presets ); break;
    case OpenPattern:
        if ( workspace == Pattern && mode == Pattern && engine.instrument( channel ).type == v2::InstrumentType::Sample )
            change_view( Sampler );
        else change_view( workspace == Pattern && mode == Pattern ? Synth : Pattern );
        break;
    case Close: change_view( Pattern ); break;
    case Previous:
        if ( mode == Presets ) { if ( preset_page ) --preset_page; }
        else if ( track_page ) select_channel( ( track_page - 1 ) * 4 );
        break;
    case Next:
        if ( mode == Presets ) { if ( ( preset_page + 1 ) * 8 < bank_count() ) ++preset_page; }
        else if ( ( track_page + 1 ) * 4 < engine.count() ) select_channel( ( track_page + 1 ) * 4 );
        break;
    case BankSource: bank_source = ( bank_source + 1 ) % 3; preset_page = 0; break;
    case Add:
        if ( engine.add() ) select_channel( engine.count() - 1 );
        break;
    case AddBank: bank_add = true; change_view( Presets ); break;
    case AddSample:
        if ( engine.add() ) { select_channel( engine.count() - 1 ); change_view( Sampler ); engine.applySample( channel ); }
        break;
    case Mute: engine.mute( channel ); break;
    case PitchedMode: engine.set( channel, Pitched, engine.track( channel ).patch[Pitched] ? 0 : 1 ); break;
    case PatternPrevious: engine.selectPattern( -1 ); break;
    case PatternNext: engine.selectPattern( 1 ); break;
    case PatternNew: engine.newPattern(); break;
    case StepPrevious: engine.moveStep( -16 ); break;
    case StepNext: engine.moveStep( 16 ); break;
    case Record: engine.record( c ); break;
    case SampleBuiltin: engine.selectSample( engine.kick_id ); wave_count = 0; break;
    case SampleLoad: engine.loadWav( c ); wave_count = 0; break;
    case SampleCapture: engine.capture( c ); wave_count = 0; break;
    case SampleNormalize: engine.normalize(); break;
    case SampleMode: engine.draft.sample.mode = engine.draft.sample.mode == v2::SampleMode::Loop ? v2::SampleMode::OneShot : v2::SampleMode::Loop; break;
    case SampleSelect: engine.applySample( channel ); break;
    case KeyStepDown: engine.moveStep( -1 ); break;
    case KeyStepUp: engine.moveStep( 1 ); break;
    case VelocityDown: engine.velocity = unsigned( std::max( 1, int( engine.velocity ) - 8 ) ); break;
    case VelocityUp: engine.velocity = std::min( 127u, engine.velocity + 8 ); break;
    case LengthDown: engine.note_steps = std::max( 1u, engine.note_steps - 1 ); break;
    case LengthUp: engine.note_steps = std::min( 256u, engine.note_steps + 1 ); break;
    case OctaveDown: case OctaveUp:
        engine.octave = unsigned( std::max( 0, std::min( 7, int( engine.octave ) + ( a == OctaveUp ? 1 : -1 ) ) ) );
        keyboard.set_range( 12 + engine.octave * 12, 36 + engine.octave * 12 ); break;
    case Rest: engine.rest(); break;
    case ReleaseCell: engine.releaseCell( channel ); break;
    case ClearCell: engine.erase( channel ); break;
    case MasterDown: case MasterUp: case MasterMute: {
        auto m = engine.song().master();
        if ( a == MasterMute ) m.mute = !m.mute;
        else m.gain_centidb = int16_t( std::max( -9600, std::min( 1200, int( m.gain_centidb ) + ( a == MasterUp ? 100 : -100 ) ) ) );
        engine.mixMaster( m ); break;
    }
    case OrderAdd: engine.orderAdd(); break;
    case OrderRemove: engine.orderRemove(); break;
    case OrderUp: engine.orderMove( -1 ); break;
    case OrderDown: engine.orderMove( 1 ); break;
    case RepeatDown: engine.repeat( -1 ); break;
    case RepeatUp: engine.repeat( 1 ); break;
    case SaveProject: engine.saveProject( c ); break;
    case LoadProject:
        if ( engine.loadProject( c ) ) { bank_add = false; select_channel( 0 ); change_view( Project ); }
        break;
    default: return false;
    }
    if ( mode == Sampler && ( a == SampleBuiltin || a == SampleLoad || a == SampleNormalize || a == SampleMode ) &&
        engine.instrument( channel ).type == v2::InstrumentType::Sample ) engine.applySample( channel );
    c.invalidate();
    return true;
}

void change_extra( unsigned i, float value ) {
    if ( mode == Sampler ) {
        auto& p = engine.draft.sample;
        if ( i == 0 ) p.pitch_semitones = int8_t( value );
        else if ( i == 1 ) p.gain_centidb = int16_t( value * 100 );
        else if ( i == 2 ) p.release_ms = uint16_t( value );
        engine.clampTrimGain();
        if ( engine.instrument( channel ).type == v2::InstrumentType::Sample ) engine.applySample( channel );
    } else if ( mode == Mixer ) {
        const unsigned n = track_page * 4 + i / 2;
        if ( n >= engine.count() ) return;
        auto m = engine.channel( n ).mix;
        if ( i % 2 ) m.pan_permille = int16_t( value * 10 );
        else m.gain_centidb = int16_t( value * 100 );
        engine.mix( n, m );
    }
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    // Persistent knobs own their drag. No UI action resets the audio clock.
    for ( auto& k : knobs )
        if ( k.dragging() && k.event( c, e ) ) return true;

    for ( auto& k : knobs )
        if ( k.visible() && k.event( c, e ) ) return true;

    for ( unsigned i = 0; i < extra_knobs.size(); ++i ) {
        auto& k = extra_knobs[i];
        if ( !k.visible() && !k.dragging() ) continue;
        const float before = k.domain_value();
        if ( k.event( c, e ) ) {
            if ( k.domain_value() != before ) change_extra( i, k.domain_value() );
            c.invalidate(); return true;
        }
    }
    if ( mode == Sampler && waveform.event( c, e ) ) { c.invalidate(); return true; }
    if ( mode == Keys && keyboard.event( c, e ) ) { c.invalidate(); return true; }
    if ( mode == Arrangement && order_grid.event( c, e ) ) { c.invalidate(); return true; }
    if ( e.type != PocketOSEventType::Tap ) return false;

    for ( unsigned i = 0; i < target_count; ++i ) {
        const auto& target = targets[i];
        PocketGUIButton hit( target.bounds, "" );
        if ( hit.event( c, e ) ) return action( c, target.action );
    }

    const int x = logical( e.x ), y = logical( e.y );
    if ( x >= 652 && x < 780 && y >= 8 && y < 51 ) {
        engine.master( float( x - 652 ) / 127 );
        c.invalidate();
        return true;
    }

    if ( mode == Pattern && y >= 184 && y < 420 && x >= 192 && x < 928 ) {
        const unsigned i = track_page * 4 + unsigned( y - 184 ) / 59;
        const unsigned s = unsigned( x - 192 ) / 46;
        if ( i < engine.count() ) select_channel( i );
        engine.toggle( i, s );
        c.invalidate();
        return true;
    }

    if ( y >= 96 && y < 127 && x >= 8 ) {
        const unsigned n = unsigned( x - 8 ) / ( TILE + GAP );
        const int cell = ( x - 8 ) % ( TILE + GAP ) - 9;
        if ( n < 4 && cell >= 0 && cell < 16 * 13 ) {
            engine.toggle( track_page * 4 + n, unsigned( cell ) / 13 );
            c.invalidate();
            return true;
        }
    }

    return false;
}

} // namespace


const Studio& state() { return engine; }
unsigned selected() { return channel; }
int view() { return int( mode ); }
bool attached() { return engine.attached(); }

PocketOSApp descriptor() {
    return make_descriptor( "RIDDIM", "Live synthesis and groovebox", pocket_os_app_icon( "AUDIO" ),
        init, update, exit, event, nullptr, 0, nullptr, 0, 0x2CBF, true, true,
        PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

} // namespace riddim_live
