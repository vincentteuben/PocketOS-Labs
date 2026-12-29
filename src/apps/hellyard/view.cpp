//
//  PocketOS Labs - HELLYARD - the fight as a picture
//

// Includes
#include "view.h"

namespace hellyard {

namespace {
constexpr float T = 1.f / 60, SMALL = .3f; // Your own weapon is drawn small and close, so that it never sticks into a wall.
constexpr V3 GRIP{ .2f, 1.27f, .22f }; // Where a hero holds his weapon.
}

void View::make( const Arena& arena, const void* pictures, size_t size ) {
    arena_ = &arena;
    if ( !read_ ) pictures_.read( static_cast<const uint8_t*>( pictures ), size ), read_ = true;
    canvas_.make( arena, !pictures_.there() || arena.field );
    shapes_.make();
}

int View::more( const Arena& arena ) {
    if ( !read_ ) return pictures_.read( reinterpret_cast<const uint8_t*>( PICTURE_BANK ), PICTURE_BANK_BYTES ), read_ = true, 0;
    return canvas_.more( arena, !pictures_.there() || arena.field );
}

void View::next( const Arena& arena ) { coming_arena_ = &arena, coming_ = std::make_unique<Canvas>(); }

int View::more_next() {
    if ( !coming_ ) return 100;
    const int done = coming_->more( *coming_arena_, !coming_->dome() && ( coming_arena_->field || !pictures_.there() ) );
    if ( done < 100 ) return done;
    canvas_ = std::move( *coming_ );
    coming_.reset();
    arena_ = coming_arena_;
    loose_.clear(), fire_.start();
    return 100;
}

void View::start( const Fight& fight, int me ) {
    me_ = me;
    fire_.over( *arena_ );
    canvas_.clean();
    fire_.start();
    loose_.clear();
    shake_ = hurt_ = 0;
    for ( int i = 0; i < 2; ++i ) bodies_[i] = {}, bodies_[i].at = metres( fight.fighters[size_t( i )].at ), bodies_[i].shown = fight.fighters[size_t( i )].weapon;
}

Painter::Shade View::shade_at( V3 at ) const { return { canvas_.light_at( at ), 0 }; }

Frame View::weapon_in_hand( const Fighter& f, const Body& b, float yaw, float pitch ) const {
    const V3 eye = metres( f.at ) + V3{ 0, float( EYES ) * .001f - b.land * .12f, 0 };
    const float walk = std::min( 1.f, b.speed / 7 ), sway = std::sin( b.stride ) * walk, bounce = std::fabs( std::cos( b.stride ) ) * walk;
    static constexpr V3 PLACES[WEAPONS]{ { .165f, -.19f, .30f }, { .19f, -.25f, .27f }, { .20f, -.23f, .36f }, { .17f, -.215f, .30f } };
    V3 at = PLACES[b.shown];
    at += V3{ sway * .012f - b.side * .008f, -bounce * .014f - b.land * .03f - b.change * .34f, -b.kick * ( b.shown == Rattler ? .018f : .085f ) };
    return look( eye, yaw, pitch ).sized( SMALL ) * look( at, -.055f + sway * .006f, .035f + b.kick * ( b.shown == Rattler ? .006f : .16f ) - b.change * .7f, b.side * -.03f );
}

void View::loosen( const Thing& thing, const Frame& at, V3 speed, float lasts, float size, bool burns ) {
    if ( loose_.size() >= 90 ) loose_.erase( loose_.begin() );
    loose_.push_back( { thing, at, speed, unit( V3{ dice() - .5f, dice() - .5f, dice() - .5f } ), ( dice() - .5f ) * 26, 0, lasts, size, std::max( .02f, thing.reach() * size * .4f ), burns } );
}

void View::blast( V3 at, int size ) {
    const float s = size ? 1.25f : 1.f;
    fire_.blast( at, s, {} );
    canvas_.scorch( at, 2.3f * s, uint32_t( int32_t( at.x * 71 + at.z * 13 ) ) );
    for ( int i = 0; i < ( size ? 14 : 8 ); ++i ) {
        const V3 way = unit( V3{ dice() - .5f, .25f + dice() * .8f, dice() - .5f } );
        loosen( shapes_.chunk[size ? ( i % 3 == 1 ? 2 : 0 ) : 1 + i % 2], look( at + way * .3f, dice() * 6 ), way * ( 5 + 9 * dice() ), 2.6f + 2 * dice(), .5f + .8f * dice(), i < 4 );
    }
    const float far = size_of( at - bodies_[me_].at );
    shake_ = std::max( shake_, hold( 1.25f - far / 17 ) * s );
}

void View::step( const Fight& fight, const Event* events, int count ) {
    time_ += T;
    shake_ *= .92f, hurt_ = std::max( 0.f, hurt_ - T * 2.2f );
    for ( int i = 0; i < 2; ++i ) {
        const Fighter& f = fight.fighters[size_t( i )];
        Body& b = bodies_[i];
        const V3 at = metres( f.at ), moved = at - b.at;
        b.at = at;
        const float fast = size_of( V3{ moved.x, 0, moved.z } ) * 60;
        const float yaw = float( f.yaw ) * RADIANS;
        if ( fast < 30 ) {
            b.speed = mix( b.speed, f.ground ? fast : fast * .2f, .2f );
            b.stride += b.speed * T * 1.55f;
            const float vx = moved.x * 60, vz = moved.z * 60;
            b.side = mix( b.side, ( vx * std::cos( yaw ) - vz * std::sin( yaw ) ) / 7.8f, .18f ), b.ahead = mix( b.ahead, ( vx * std::sin( yaw ) + vz * std::cos( yaw ) ) / 7.8f, .18f );
        }
        b.kick *= .84f, b.land *= .88f, b.flash = std::max( 0.f, b.flash - T * 7 );
        b.spin_speed *= .955f, b.spin += b.spin_speed * T;
        if ( b.shown != f.weapon ) {
            b.change += T * 9;
            if ( b.change >= 1 ) b.shown = f.weapon;
        } else b.change = std::max( 0.f, b.change - T * 6 );
    }
    for ( int i = 0; i < count; ++i ) {
        const Event& e = events[i];
        const V3 at = metres( e.at ), to = metres( e.to );
        Body& b = bodies_[e.who & 1];
        const Fighter& f = fight.fighters[e.who & 1];
        const float yaw = float( f.yaw ) * RADIANS, pitch = float( f.pitch ) * RADIANS;
        const bool own = e.who == me_;
        switch ( e.what ) {
        case What::Shot: {
            b.kick = 1;
            if ( e.kind == Rattler ) b.spin_speed = 34;
            if ( own && e.kind != Rattler ) shake_ = std::max( shake_, .1f );
            Frame w = own ? weapon_in_hand( f, b, yaw, pitch ) : look( {}, yaw, pitch );
            if ( !own ) w.at = look( metres( f.at ), yaw ).out( GRIP );
            const V3 muzzle = w.out( shapes_.muzzle[e.kind] );
            b.muzzle = muzzle;
            fire_.flash( muzzle, look( {}, yaw, pitch ).ahead, e.kind, own );
            if ( e.kind == Rattler || e.kind == Hailstorm ) {
                const float s = own ? SMALL : 1.f;
                const Frame body = look( {}, yaw, pitch );
                loosen( e.kind == Rattler ? shapes_.cartridge : shapes_.shell, { w.out( { .05f, .05f, .0f } ), body.right, body.up, body.ahead }, ( body.right * ( 2 + dice() ) + body.up * ( 1.6f + dice() ) ) * ( own ? .5f : 1.f ) + V3{ 0, .5f, 0 }, 1.3f, s * 1.3f );
            }
            break;
        }
        case What::Trail: fire_.trail( b.muzzle, to, e.kind ); break;
        case What::Impact:
            fire_.impact( at, to - at, e.kind );
            canvas_.hole( at, uint32_t( e.at.x * 3 + e.at.y * 5 + e.at.z ) );
            if ( e.kind == Bolt ) canvas_.scorch( at, .5f, uint32_t( e.at.x ) );
            break;
        case What::Blast: blast( at, e.kind ); break;
        case What::Hurt:
            b.flash = 1;
            if ( own ) hurt_ = std::max( hurt_, hold( .3f + float( e.much ) / 60 ) ), shake_ = std::max( shake_, hold( float( e.much ) / 130 ) );
            else fire_.hit( at, HERO_CARDS[heroes_[e.who & 1]].glow );
            break;
        case What::Out: {
            // His armour flies apart. Nothing more than that.
            using P = Pictures;
            const V3 push = to * ( 60 * .35f );
            static constexpr P::HeroPart PARTS[]{ P::Head, P::Chest, P::Hips, P::Boot, P::Boot, P::LowerArm, P::LowerArm, P::LowerLeg, P::LowerLeg, P::Hand };
            static constexpr float HIGH[]{ 1.7f, 1.1f, .9f, .1f, .1f, 1.2f, 1.2f, .5f, .5f, 1.2f };
            for ( int k = 0; k < 10; ++k ) {
                Frame place = look( at + V3{ ( dice() - .5f ) * .4f, HIGH[k], ( dice() - .5f ) * .4f }, yaw );
                if ( k > 4 && k < 9 ) place.ahead = place.ahead * .4f;
                loosen( part_of( e.who & 1, PARTS[k] ), place, push + V3{ ( dice() - .5f ) * 9, 3.5f + 5 * dice(), ( dice() - .5f ) * 9 }, 3 + dice(), 1, k < 3 );
            }
            loosen( weapon_of( f.weapon ), look( at + V3{ 0, 1.2f, 0 }, yaw ), push + V3{ ( dice() - .5f ) * 5, 5, ( dice() - .5f ) * 5 }, 3.5f, 1 );
            for ( int k = 0; k < 4; ++k ) fire_.hit( at + V3{ 0, .5f + .3f * float( k ), 0 }, HERO_CARDS[heroes_[e.who & 1]].glow );
            fire_.light( at + V3{ 0, 1, 0 }, HERO_CARDS[heroes_[e.who & 1]].glow * 1.5f, 7, 20 );
            break;
        }
        case What::Back: b = {}, b.at = at, b.shown = f.weapon, fire_.ring( at, HERO_CARDS[heroes_[e.who & 1]].glow * .7f, 1.5f ); break;
        case What::Took: fire_.ring( at, { .7f, 1.4f, .6f }, 1 ); break;
        case What::Padded: fire_.ring( at, { .3f, 1.5f, 1.8f }, 1.8f ); break;
        case What::Landed:
            b.land = hold( float( e.much ) / 260 );
            if ( e.much > 90 ) fire_.puff( at + V3{ 0, .06f, 0 }, .35f, .4f );
            break;
        case What::Started: start( fight, me_ ); break;
        default: break;
        }
    }
    for ( const Flying& f : fight.flying ) {
        if ( f.kind == Flies::Nothing ) continue;
        const V3 at = metres( f.at ), speed = metres( f.speed ) * 60;
        if ( f.kind == Flies::Rocket ) {
            const V3 way = unit( speed );
            fire_.burn( at - way * .32f, speed * .25f, .3f ), fire_.burn( at - way * .32f - speed * ( T * .5f ), speed * .25f, .3f );
            fire_.light( at, { 2.2f, 1.2f, .45f }, 5, 2 );
        } else fire_.fuse( at + V3{ 0, .14f, 0 } );
    }
    for ( int i = 0; i < arena_->barrel_count; ++i )
        if ( fight.barrels[size_t( i )].fuse > 0 ) fire_.burn( metres( arena_->barrels[i] ) + V3{ 0, 1, 0 }, { 0, 2, 0 }, .3f );
    if ( int( time_ * 60 ) % 3 == 0 && !arena_->field )
        for ( const V3& at : shapes_.flares ) fire_.flare( at + V3{ 0, pictures_.there() ? 1.1f : 0, 0 } ); // Those of the picture have a mouth.
    // Pieces fall, turn and lie still.
    for ( Loose& l : loose_ ) {
        l.age += T;
        const float low = l.reach + float( ground_under( *arena_, int( l.at.at.x * 1000 ), int( l.at.at.z * 1000 ) ) ) * .001f;
        if ( size_of( l.speed ) < .05f && l.at.at.y < low + .02f ) continue;
        l.speed.y -= 13 * T;
        const V3 next = l.at.at + l.speed * T;
        const auto spot = []( V3 v ) { return Spot{ int32_t( v.x * 1000 ), int32_t( v.y * 1000 ), int32_t( v.z * 1000 ) }; };
        if ( next.y < low ) {
            l.at.at = { next.x, low, next.z };
            l.speed = l.speed * V3{ .62f, -.36f, .62f }, l.turn *= .6f;
            if ( std::fabs( l.speed.y ) < .7f ) l.speed.y = 0, l.speed = l.speed * .7f, l.turn *= .5f;
        } else if ( first_solid( *arena_, spot( l.at.at ), spot( next ) ) != CLEAR ) {
            const V3 flat = l.at.at + V3{ l.speed.x * T, 0, l.speed.z * T };
            if ( first_solid( *arena_, spot( l.at.at ), spot( flat ) ) != CLEAR ) l.speed = l.speed * V3{ -.4f, .8f, -.4f };
            else l.speed = l.speed * V3{ .6f, -.35f, .6f }, l.turn *= .6f;
        } else l.at.at = next;
        const float c = std::cos( l.turn * T ), s = std::sin( l.turn * T );
        for ( V3* v : { &l.at.right, &l.at.up, &l.at.ahead } ) *v = *v * c + cross( l.axis, *v ) * s + l.axis * ( dot( l.axis, *v ) * ( 1 - c ) );
        if ( l.burns && l.age < 1.1f && dice() < .7f ) fire_.burn( l.at.at, l.speed * .1f, .2f * ( 1.2f - l.age ) );
    }
    loose_.erase( std::remove_if( loose_.begin(), loose_.end(), []( const Loose& l ) { return l.age >= l.lasts; } ), loose_.end() );
    fire_.step();
}

View::Thing View::part_of( int who, Pictures::HeroPart part ) const {
    if ( pictures_.there() ) return { pictures_.heroes[heroes_[who]], size_t( part ), true };
    static constexpr Mesh Hero::*PARTS[Pictures::HERO_PARTS]{ &Hero::hips, &Hero::chest, &Hero::head, &Hero::upper_arm, &Hero::lower_arm, &Hero::hand, &Hero::upper_leg, &Hero::lower_leg, &Hero::boot };
    return shapes_.hero[heroes_[who]].*PARTS[part];
}

View::Thing View::weapon_of( int kind ) const {
    if ( pictures_.there() ) return { pictures_.weapons[size_t( kind )], 0, false };
    return shapes_.weapon[kind];
}

void View::put( const Thing& thing, const Frame& at, const Painter::Shade& shade, float size ) {
    if ( thing.mesh ) return painter_.put( *thing.mesh, at, shade, size );
    painter_.put( *thing.skin, size_of( at.at - painter_.eye().at ) > ( thing.form ? 2.6f : 1.6f ) ? thing.model->small : thing.model->sheet, at, shade, size, thing.form );
}

void View::limb( const Thing& thing, V3 from, V3 to, V3 up, const Painter::Shade& shade ) {
    const V3 way = to - from, ahead = unit( way ), right = unit( cross( up, ahead ) );
    put( thing, { from, right, cross( ahead, right ), way }, shade );
}

// The knee or elbow between two ends.
static V3 joint( V3 a, V3& b, float first, float second, V3 bends ) {
    V3 way = b - a;
    float far = size_of( way );
    const float most = ( first + second ) * .999f;
    if ( far > most ) way = way * ( most / far ), b = a + way, far = most;
    const float along_it = ( first * first - second * second + far * far ) / ( 2 * far ), off = std::sqrt( std::max( 0.f, first * first - along_it * along_it ) );
    const V3 axis = way * ( 1 / far );
    return a + axis * along_it + unit( bends - axis * dot( bends, axis ) ) * off;
}

void View::weapon( const Frame& at, int kind, const Body& body, const Painter::Shade& shade, float pumped, float size ) {
    const Frame moved = at * ( kind == Hailstorm ? Frame{ { 0, 0, -.11f * pumped } } : kind == Rattler ? look( { 0, .03f, 0 }, 0, 0, body.spin ) : Frame{} );
    put( weapon_of( kind ), at, shade, size );
    if ( kind == Bolt || ( kind == Rocket && pumped > 0 ) ) return;
    if ( pictures_.there() ) put( { pictures_.weapons[size_t( kind )], 1, false }, moved, shade, size );
    else put( kind == Hailstorm ? shapes_.pump : kind == Rattler ? shapes_.barrels : shapes_.warhead, moved, shade, size );
}

// How far the pump is back, or for the Rocket whether it is still empty.
static float pumped( const Fighter& f, int shown ) {
    const float gone = float( WAITS[shown] - f.wait ) * T;
    if ( shown == Rocket ) return f.wait > 14 || !f.ammo[Rocket] ? 1.f : 0.f;
    if ( shown != Hailstorm || f.wait <= 0 ) return 0;
    return hold( ease( ( gone - .28f ) * 8 ) - ease( ( gone - .5f ) * 7 ) );
}

void View::hero( const Fight& fight, int who ) {
    const Fighter& f = fight.fighters[size_t( who )];
    if ( f.out > 0 ) return;
    const Body& b = bodies_[who];
    using P = Pictures;
    const auto part = [&]( P::HeroPart one ) { return part_of( who, one ); };
    const V3 at = metres( f.at );
    if ( !painter_.sees( at + V3{ 0, 1, 0 }, 1.7f ) ) return;
    const float yaw = float( f.yaw ) * RADIANS, pitch = float( f.pitch ) * RADIANS;
    Painter::Shade shade = shade_at( at + V3{ 0, 1, 0 } );
    shade.light.rest = shade.light.rest * 1.35f + V3{ .2f, .2f, .2f };
    if ( who == praised_ ) shade.light.sun = std::max( shade.light.sun, .45f );
    shade.more = b.flash * .5f + .06f + ( f.safe > 0 ? .25f + .2f * std::sin( time_ * 25 ) : 0 );
    const float walk = std::min( 1.f, b.speed / 6 ), air = f.ground ? 0.f : 1.f;
    const float low = b.land * .25f + walk * .05f, bounce = std::fabs( std::sin( b.stride ) ) * walk * .05f;
    const Frame root = look( at, yaw );
    const Frame hips = root * look( { 0, .93f - low + bounce, 0 }, b.side * .35f, 0, b.side * -.06f );
    const Frame chest = root * look( { 0, 1.02f - low + bounce, b.ahead * .03f }, std::sin( b.stride ) * walk * .09f, -b.ahead * .13f + pitch * .22f, b.side * -.09f );
    put( part( P::Hips ), hips, shade );
    put( part( P::Chest ), chest, shade );
    put( part( P::Head ), { chest.out( { 0, .665f, .015f } ), look( {}, yaw, pitch * .75f ).right, look( {}, yaw, pitch * .75f ).up, look( {}, yaw, pitch * .75f ).ahead }, shade );
    // Legs: each foot goes round, half a turn after the other.
    const V3 stride_way = V3{ b.side, 0, b.ahead };
    for ( const float x : { -1.f, 1.f } ) {
        const float t = b.stride + ( x > 0 ? 3.1415927f : 0 );
        V3 foot{ x * ( .13f + .03f * ( 1 - walk ) ), .092f, .03f + ( x > 0 ? -.1f : .08f ) * ( 1 - walk ) };
        foot += stride_way * ( std::cos( t ) * .42f * walk ) + V3{ 0, std::max( 0.f, std::sin( t ) ) * -0.f + std::max( 0.f, -std::sin( t ) ) * .26f * walk, 0 };
        if ( air > 0 ) foot = { x * .15f, .3f + ( x > 0 ? .14f : 0 ), x > 0 ? .12f : -.16f };
        V3 end = root.out( foot );
        const V3 hip = hips.out( { x * .105f, 0, 0 } ), knee = joint( hip, end, .43f, .425f, root.ahead + root.right * ( x * .15f ) );
        limb( part( P::UpperLeg ), hip, knee, root.ahead, shade );
        limb( part( P::LowerLeg ), knee, end, root.ahead, shade );
        put( part( P::Boot ), { end, root.right, look( {}, yaw, -hold( -std::sin( t ) ) * .5f * walk - air * .4f ).up, look( {}, yaw, -hold( -std::sin( t ) ) * .5f * walk - air * .4f ).ahead }, shade );
    }
    // The weapon, and his arms to it.
    const float pump = pumped( f, b.shown );
    Frame w = look( {}, yaw - .04f, pitch + b.kick * .12f - b.change * .8f );
    w.at = chest.out( { GRIP.x, GRIP.y - 1.02f, GRIP.z - b.kick * .06f } );
    weapon( w, b.shown, b, shade, pump );
    V3 right = w.out( { .0f, -.05f, -.03f } ), left = w.out( shapes_.left_hand[b.shown] + V3{ -.01f, 0, b.shown == Hailstorm ? -.11f * pump : 0 } );
    for ( const float x : { -1.f, 1.f } ) {
        V3 end = x > 0 ? right : left;
        const V3 shoulder = chest.out( { x * .235f, .4f, 0 } ), elbow = joint( shoulder, end, .3f, .3f, root.right * ( x * .8f ) - V3{ 0, 1, 0 } - root.ahead * .3f );
        limb( part( P::UpperArm ), shoulder, elbow, root.up, shade );
        limb( part( P::LowerArm ), elbow, end, root.up, shade );
        put( part( P::Hand ), { end, w.right, w.up, w.ahead }, shade );
    }
}

// Which pixels are his shows in the depth: they came closer while he was drawn.
void View::outline( const Fight& fight, int who ) {
    const Fighter& f = fight.fighters[size_t( who )];
    float x = 0, y = 0, far = 0;
    const V3 middle = metres( f.at ) + V3{ 0, 1, 0 };
    if ( f.out > 0 || !painter_.sees( middle, 1.7f ) ) return;
    if ( !painter_.find( middle, x, y, far ) || far < 1.5f ) return hero( fight, who );
    painter_.flush();
    const int line = std::max( 1, int( float( h_ ) / 400 * ( far > 9 ? 1.6f : 1.f ) + .4f ) ), reach = int( painter_.scale() / far * 1.6f ) + line + 1;
    const int left = std::max( line, int( x ) - reach ), right = std::min( w_ - line, int( x ) + reach ), top = std::max( line, int( y ) - reach ), low = std::min( h_ - line, int( y ) + reach );
    if ( left >= right || top >= low ) return hero( fight, who );
    before_ = depth_;
    hero( fight, who );
    painter_.flush();
    // Poison green: nothing else in the yard has that colour. Who just came back flickers.
    const int much = f.safe > 0 ? int( 8 + 7 * std::sin( time_ * 25 ) ) : 14;
    for ( int row = top; row < low; ++row )
        for ( int column = left; column < right; ++column ) {
            const size_t at = size_t( row ) * size_t( w_ ) + size_t( column );
            if ( depth_[at] < before_[at] || before_[at] < far - 1.2f ) continue; // Himself, or something in front of him.
            bool next = false;
            for ( int d = 1; d <= line && !next; ++d )
                for ( const size_t other : { at - size_t( d ), at + size_t( d ), at - size_t( d * w_ ), at + size_t( d * w_ ) } ) next = next || depth_[other] < before_[other];
            if ( !next ) continue;
            uint16_t& p = pixels_[at];
const int r = p >> 11, g = p >> 5 & 63, b = p & 31;
            p = uint16_t( ( r + ( ( 17 - r ) * much >> 4 ) ) << 11 | ( g + ( ( 63 - g ) * much >> 4 ) ) << 5 | ( b + ( ( 8 - b ) * much >> 4 ) ) );
        }
}

// Your own weapon, with the hands that hold it.
void View::hand( const Fight& fight, float yaw, float pitch ) {
    const Fighter& f = fight.fighters[size_t( me_ )];
    if ( f.out > 0 ) return;
    const Body& b = bodies_[me_];
    const Frame w = weapon_in_hand( f, b, yaw, pitch );
    Painter::Shade shade = shade_at( metres( f.at ) + V3{ 0, 1.4f, 0 } );
    shade.light.rest = shade.light.rest * 1.15f + V3{ .06f, .06f, .06f };
    shade.more = b.kick * ( b.shown == Rattler ? .12f : .2f );
    const float pump = pumped( f, b.shown );
    weapon( w, b.shown, b, shade, pump );
    const V3 left = shapes_.left_hand[b.shown] + V3{ -.012f, 0, b.shown == Hailstorm ? -.11f * pump : 0 };
    const auto arm = [&]( V3 hand_at, V3 elbow ) {
        put( part_of( me_, Pictures::Hand ), w * Frame{ hand_at }, shade, 1.05f );
        const V3 a = w.out( elbow ), c = w.out( hand_at );
        const V3 way = c - a, ahead = unit( way ), right = unit( cross( w.up, ahead ) );
        put( part_of( me_, Pictures::LowerArm ), { a, right * SMALL, cross( ahead, right ) * SMALL, way }, shade );
    };
    arm( left, left + V3{ -.17f, -.22f, -.22f } );
    arm( { .0f, -.05f, -.035f }, { .10f, -.24f, -.26f } );
}

void View::sky() {
    // The pictures in the program are of the refinery; another field brings its own, or it is painted.
    if ( const Picture* dome = canvas_.dome() ) return painter_.sky( *dome );
    if ( arena_->field || !pictures_.there() ) return painter_.sky();
    painter_.sky( pictures_.sky );
    painter_.behind( pictures_.works_shape, pictures_.works );
}

void View::scene( const Fight& fight, bool first_person ) {
    painter_.arena();
    if ( !pictures_.there() && !arena_->field ) painter_.put( shapes_.works, {}, { { .9f, { .42f, .34f, .46f } }, 0 } );
    for ( const Lamp& l : canvas_.air().lamps ) {
        // Against the nearest wall, shining away from it.
        painter_.put( shapes_.fixture, look( l.at, std::atan2( -l.at.x, -l.at.z ) ), shade_at( l.at ) );
    }
    for ( int i = 0; i < arena_->barrel_count; ++i )
        if ( fight.barrels[size_t( i )].gone <= 0 ) {
            const V3 at = metres( arena_->barrels[i] );
            Painter::Shade shade = shade_at( at + V3{ 0, .6f, 0 } );
            if ( fight.barrels[size_t( i )].fuse > 0 ) shade.more = .5f;
            painter_.put( shapes_.barrel, look( at, float( i ) * 1.7f ), shade );
        }
    for ( int i = 0; i < arena_->pad_count; ++i ) {
        const V3 at = metres( arena_->pads[i].at );
        painter_.put( shapes_.pad, look( at, 0 ), shade_at( at + V3{ 0, .3f, 0 } ) );
    }
    for ( int i = 0; i < arena_->store_count; ++i ) {
        const V3 at = metres( arena_->stores[i].at );
        painter_.put( shapes_.ring, look( at, 0 ), shade_at( at + V3{ 0, .2f, 0 } ), 1 );
        if ( fight.stores[size_t( i )] > 0 ) continue;
        Painter::Shade shade = shade_at( at + V3{ 0, .7f, 0 } );
        shade.more = .12f;
        painter_.put( shapes_.supply[size_t( arena_->stores[i].kind )], look( at + V3{ 0, .68f + .07f * std::sin( time_ * 2.4f + float( i ) ), 0 }, time_ * 1.6f + float( i ) ), shade, 1.25f );
    }
    for ( const Flying& f : fight.flying ) {
        if ( f.kind == Flies::Nothing ) continue;
        const V3 at = metres( f.at ), way = unit( metres( f.speed ) );
        if ( f.kind == Flies::Rocket ) painter_.put( shapes_.rocket, look( at, std::atan2( way.x, way.z ), std::asin( hold( way.y, -1, 1 ) ), time_ * 9 ), { { 1, { .6f, .6f, .6f } }, .15f }, 1.1f );
        else painter_.put( shapes_.stick, look( at, float( f.left ) * .15f, float( f.left ) * .23f ), shade_at( at ), 1.1f );
    }
    for ( const Loose& l : loose_ ) {
        const float left = l.lasts - l.age;
        put( l.thing, l.at, shade_at( l.at.at ), l.size * std::min( 1.f, left * 3 ) );
    }
    for ( int i = 0; i < 2; ++i )
        if ( !first_person ) hero( fight, i );
        else if ( i != me_ ) outline( fight, i );
}

void View::draw( uint16_t* pixels, int w, int h, const Fight& fight, uint16_t yaw_of, int16_t pitch_of ) {
    const Fighter& f = fight.fighters[size_t( me_ )];
    const Body& b = bodies_[me_];
    const float yaw = float( yaw_of ) * RADIANS, pitch = float( pitch_of ) * RADIANS, s = shake_ * shake_ * .055f + shake_ * .012f;
    Frame eye = look( metres( f.at ) + V3{ 0, float( EYES ) * .001f - b.land * .12f + std::fabs( std::cos( b.stride ) ) * std::min( 1.f, b.speed / 7 ) * .035f, 0 }, yaw + s * std::sin( time_ * 71 ), pitch + s * std::sin( time_ * 83 + 1 ), s * std::sin( time_ * 59 ) * .8f - b.side * .012f );
    const bool out = f.out > 0;
    if ( out ) eye = look( metres( f.at ) + V3{ 0, 2.6f, 0 } - look( {}, yaw ).ahead * 2.f, yaw, -.42f );
    depth_.resize( size_t( w ) * size_t( h ) );
    pixels_ = pixels, w_ = w, h_ = h;
    painter_.begin( pixels, depth_.data(), w, h, eye, w > h ? .72f : .62f, canvas_ );
    sky(); // It has no depth, so it goes before all else.
    if ( !out ) hand( fight, yaw, pitch );
    painter_.flush();
    scene( fight, true );
    painter_.flush();
    fire_.draw( pixels, depth_.data(), w, h, painter_ );
}

void View::draw_from( uint16_t* pixels, int w, int h, const Fight& fight, const Frame& eye, float zoom ) {
    depth_.resize( size_t( w ) * size_t( h ) );
    painter_.begin( pixels, depth_.data(), w, h, eye, zoom, canvas_ );
    sky();
    scene( fight, false );
    painter_.flush();
    fire_.draw( pixels, depth_.data(), w, h, painter_ );
}

} // namespace hellyard
