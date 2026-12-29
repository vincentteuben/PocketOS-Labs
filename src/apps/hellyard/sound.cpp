//
//  PocketOS Labs - HELLYARD - everything you hear
//

// Includes
#include "sound.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace hellyard {

namespace {
constexpr int STEPS[89]{ 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
constexpr int INDEX[8]{ -1, -1, -1, -1, 2, 4, 6, 8 };
constexpr size_t HEAD = 8, ENTRY = 12;

uint32_t number( const uint8_t* p ) { return uint32_t( p[0] ) | uint32_t( p[1] ) << 8 | uint32_t( p[2] ) << 16 | uint32_t( p[3] ) << 24; }
Cue later( Cue first, int by ) { return Cue( int( first ) + by ); }

// Which line a hero has for what. One that is named twice is heard more often.
struct Lines { Cue first; int start[2], point[6], dynamite, wins, chosen; float grunts; };
constexpr Lines LINES[HEROES]{
    { Cue::Wrecker0, { 0, 6 }, { 1, 2, 3, 4, 5, 8 }, 7, 9, 0, 1.04f },
    { Cue::Hangman0, { 5, 5 }, { 0, 1, 2, 3, 5, 5 }, 4, 6, 5, .9f },
    { Cue::Banshee0, { 0, 1 }, { 2, 3, 4, 5, 6, 3 }, 7, 8, 9, 1 },
    { Cue::Anvil0, { 0, 1 }, { 2, 3, 4, 5, 6, 3 }, 7, 8, 9, .8f },
};
bool is_talk( Cue cue ) { return ( cue >= Cue::Wrecker0 && cue <= Cue::Hangman6 ) || ( cue >= Cue::Banshee0 && cue <= Cue::Anvil9 ); }
}

bool Sound::open( const uint8_t* bank, size_t size, int rate ) {
    bank_ = nullptr, rate_ = float( rate );
    const size_t count = size_t( Cue::CUES );
    if ( !bank || size < HEAD + count * ENTRY || std::memcmp( bank, "KNAL", 4 ) || number( bank + 4 ) != count ) return false;
    for ( size_t i = 0; i < count; ++i ) {
        const uint8_t* e = bank + HEAD + i * ENTRY;
        kept_[i] = { number( e ), number( e + 4 ), number( e + 8 ) };
        if ( kept_[i].offset > size || ( kept_[i].samples + 1 ) / 2 > size - kept_[i].offset || !kept_[i].samples || !kept_[i].rate ) return false;
    }
    bank_ = bank;
    return true;
}

void Sound::next( Voice& v ) {
    if ( v.done >= v.samples ) {
        if ( !v.loops ) {
            v.data = nullptr;
            return;
        }
        v.done = 0, v.value = v.index = 0;
    }
    const int code = v.data[v.done / 2] >> ( v.done & 1 ? 4 : 0 ) & 15, step = STEPS[v.index];
    int more = step >> 3;
    if ( code & 4 ) more += step;
    if ( code & 2 ) more += step >> 1;
    if ( code & 1 ) more += step >> 2;
    v.value = std::clamp( v.value + ( code & 8 ? -more : more ), -32768, 32767 );
    v.index = std::clamp( v.index + INDEX[code & 7], 0, 88 );
    v.before = v.now, v.now = v.value;
    ++v.done;
}

void Sound::play( Cue cue, float loud, float side, float speed, float dull ) {
    if ( !bank_ || loud < .012f ) return;
    // A free voice, or else the one that is furthest; never the music or a line.
    Voice* free = nullptr;
    for ( Voice& v : voices_ )
        if ( !v.data ) {
            free = &v;
            break;
        }
    if ( !free )
        for ( Voice& v : voices_ )
            if ( !v.loops && !v.talks && ( !free || float( v.done ) / float( v.samples ) > float( free->done ) / float( free->samples ) ) ) free = &v;
    if ( !free ) return;
    const Kept& k = kept_[size_t( cue )];
    *free = {};
    free->data = bank_ + k.offset, free->samples = k.samples, free->cue = cue, free->speed = speed * float( k.rate ) / rate_, free->dull = std::clamp( dull, 0.f, .95f );
    side = std::clamp( side, -1.f, 1.f );
    free->left = loud * std::sqrt( ( 1 - side * .8f ) * .5f ) * 1.414f, free->right = loud * std::sqrt( ( 1 + side * .8f ) * .5f ) * 1.414f;
    free->loops = cue == Cue::Music, free->talks = is_talk( cue );
    next( *free );
}

// `who` is one of the two that fight.
void Sound::say( int who, int line ) {
    for ( const Voice& v : voices_ )
        if ( v.data && v.talks ) return; // One at a time.
    last_line_[who & 1] = line;
    play( later( LINES[heroes_[who & 1]].first, line ), 1.05f );
}

Cue Sound::talks() const {
    for ( const Voice& v : voices_ )
        if ( v.data && v.talks ) return v.cue;
    return Cue::CUES;
}

void Sound::present( int hero ) {
    for ( Voice& v : voices_ )
        if ( v.talks ) v.data = nullptr;
    const Lines& lines = LINES[size_t( hero ) % HEROES];
    play( later( lines.first, lines.chosen ), 1.05f );
}

void Sound::place( Cue cue, float loud, Spot at, float speed ) {
    const float x = float( at.x ) * .001f - ear_x_, y = float( at.y ) * .001f - ear_y_, z = float( at.z ) * .001f - ear_z_, far = std::sqrt( x * x + y * y + z * z );
    const float side = ( x * right_x_ + z * right_z_ ) / ( far + 1.5f );
    play( cue, loud * std::min( 1.f, 6.5f / ( 3 + far ) ), side, speed, std::min( .8f, far / 60 ) );
}

void Sound::start( uint32_t seed, int me ) {
    me_ = me, dice_ = seed | 1, quiet_for_ = 0, rack_in_ = 0;
    strides_[0] = strides_[1] = 0;
    was_[0] = was_[1] = {};
    paused_ = false;
}
void Sound::stop() {
    for ( Voice& v : voices_ ) v.data = nullptr;
    music_now_ = 0;
}

void Sound::step_quiet() {
    if ( !bank_ ) return;
    bool plays = false;
    for ( const Voice& v : voices_ ) plays = plays || ( v.data && v.loops );
    if ( !plays ) play( Cue::Music );
}

void Sound::step( const Fight& fight, const Event* events, int count, uint16_t yaw ) {
    step_quiet();
    const Fighter& mine = fight.fighters[size_t( me_ )];
    const float turn = float( yaw ) * 6.2831853f / 65536;
    ear_x_ = float( mine.at.x ) * .001f, ear_y_ = float( mine.at.y + EYES ) * .001f, ear_z_ = float( mine.at.z ) * .001f;
    right_x_ = std::cos( turn ), right_z_ = -std::sin( turn );
    ++quiet_for_;
    if ( rack_in_ > 0 && --rack_in_ == 0 ) play( Cue::Rack, .6f, .2f );

    // Feet.
    for ( int i = 0; i < 2; ++i ) {
        const Fighter& f = fight.fighters[size_t( i )];
        const float x = float( f.at.x - was_[i].x ) * .001f, z = float( f.at.z - was_[i].z ) * .001f, moved = std::sqrt( x * x + z * z );
        was_[i] = f.at;
        if ( !f.ground || f.out > 0 || moved > .5f ) continue;
        strides_[i] += moved;
        if ( strides_[i] > 2.05f ) strides_[i] = 0, place( dice() < .5f ? Cue::Step0 : Cue::Step1, i == me_ ? .26f : .7f, f.at, .92f + .16f * dice() );
    }

    for ( int i = 0; i < count; ++i ) {
        const Event& e = events[i];
        const bool own = e.who == me_;
        const float own_loud = own ? .8f : 1.15f;
        switch ( e.what ) {
        case What::Shot:
            if ( e.kind == Hailstorm ) {
                place( dice() < .5f ? Cue::Shot0 : Cue::Shot1, own_loud, e.at, .96f + .08f * dice() );
                if ( own ) rack_in_ = 17;
            } else if ( e.kind == Rattler ) place( later( Cue::Mg0, int( dice() * 2.99f ) ), own_loud * .62f, e.at, .95f + .1f * dice() );
            else place( e.kind == Rocket ? Cue::Rocket : Cue::Rail, own_loud * .9f, e.at );
            break;
        case What::Impact:
            if ( dice() < .4f ) place( later( Cue::Ping0, int( dice() * 2.99f ) ), .5f, e.at, .85f + .35f * dice() );
            break;
        case What::Blast:
            place( e.kind ? ( dice() < .5f ? Cue::Drum0 : Cue::Drum1 ) : later( Cue::Blast0, int( dice() * 2.99f ) ), 1.7f, e.at, .92f + .14f * dice() );
            if ( e.kind ) place( Cue::Blast2, .9f, e.at, .85f );
            break;
        case What::Hurt:
            if ( e.much > 14 || dice() < .25f ) place( later( heroes_[e.who & 1] == Banshee ? Cue::Cry0 : Cue::Grunt0, int( dice() * 2.99f ) ), own ? .7f : 1.f, e.at, LINES[heroes_[e.who & 1]].grunts * ( .97f + .06f * dice() ) );
            break;
        case What::Took: place( Cue::Take, own ? .7f : .4f, e.at ); break;
        case What::Padded: place( Cue::Pad, 1, e.at ); break;
        case What::Landed:
            if ( e.much > 90 ) place( Cue::Step1, own ? .5f : .9f, e.at, .7f );
            break;
        case What::Empty:
            if ( own ) play( Cue::Rack, .4f, .2f, 1.6f );
            break;
        case What::Threw: place( Cue::Step0, .8f, e.at, 1.7f ); break;
        case What::Out:
            // Who made the point may say something; not every time.
            if ( talks_ && int( e.kind ) != int( e.who ) && ( quiet_for_ > 240 ) && dice() < .75f ) {
                const int who = e.who ^ 1;
                const int* const own_lines = LINES[heroes_[who & 1]].point;
                int line = own_lines[int( dice() * 5.99f )];
                if ( line == last_line_[who & 1] ) line = own_lines[int( dice() * 5.99f )];
                say( who, line ), quiet_for_ = 0;
            }
            break;
        case What::Started:
            if ( !talks_ ) break;
            say( me_, LINES[heroes_[me_ & 1]].start[dice() < .5f] ), quiet_for_ = 0;
            break;
        case What::Won:
            if ( talks_ ) say( e.who, LINES[heroes_[e.who & 1]].wins );
            break;
        default: break;
        }
    }
    // Dynamite at your feet.
    for ( const Flying& f : fight.flying )
        if ( talks_ && f.kind == Flies::Stick && f.left == 40 && quiet_for_ > 420 && mine.out <= 0 ) {
            const float x = float( f.at.x - mine.at.x ) * .001f, z = float( f.at.z - mine.at.z ) * .001f;
            if ( x * x + z * z < 12 ) say( me_, LINES[heroes_[me_ & 1]].dynamite ), quiet_for_ = 0;
        }
}

void Sound::render( int16_t* out, size_t frames ) {
    std::fill( out, out + frames * 2, int16_t( 0 ) );
    if ( !bank_ ) return;
    bool talks = false;
    for ( const Voice& v : voices_ ) talks = talks || ( v.data && v.talks );
    for ( size_t i = 0; i < frames; ++i ) {
        // The music goes back for a line, and stays when the game waits.
        duck_ += ( ( talks ? .42f : 1.f ) - duck_ ) * .00015f;
        music_now_ += ( music_goal_ * ( paused_ ? .4f : 1.f ) - music_now_ ) * .00008f;
        float left = 0, right = 0;
        for ( Voice& v : voices_ ) {
            if ( !v.data || ( paused_ && !v.loops ) ) continue;
            float s = ( float( v.before ) + float( v.now - v.before ) * v.at ) / 32768;
            v.low += ( s - v.low ) * ( 1 - v.dull );
            s = v.low;
            const float g = v.loops ? music_now_ * duck_ : 1;
            left += s * v.left * g, right += s * v.right * g;
            v.at += v.speed;
            while ( v.at >= 1 && v.data ) v.at -= 1, next( v );
        }
        // A loud moment is pressed down quickly and comes back slowly, so an explosion pushes the rest away.
        left *= .8f, right *= .8f;
        const float top = std::max( std::fabs( left ), std::fabs( right ) ), goal = top > .8f ? .8f / top : 1.f;
        press_ += ( goal - press_ ) * ( goal < press_ ? .03f : .00006f );
        left *= press_, right *= press_;
        const auto round_off = []( float s ) { return std::fabs( s ) < .7f ? s : std::copysign( .7f + .29f * std::tanh( ( std::fabs( s ) - .7f ) / .29f ), s ); };
        out[i * 2] = int16_t( round_off( left ) * 32000 ), out[i * 2 + 1] = int16_t( round_off( right ) * 32000 );
    }
}

} // namespace hellyard
