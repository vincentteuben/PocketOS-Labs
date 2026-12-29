//
//  PocketOS Labs - HELLYARD - the fight as a picture
//
//  Looks at a fight and at what happened in it, and never changes it (rule P3).
//

#pragma once

// Includes
#include "fire.h"
#include "heroes.h"

namespace hellyard {

class View {
public:
    // About a second, once. Without good pictures it paints its own (rule P8).
    void make( const Arena& arena, const void* pictures = PICTURE_BANK, size_t size = PICTURE_BANK_BYTES );
    const Pictures& pictures() const { return pictures_; }
    uint16_t* take( const Arena& arena, int high, uint32_t layout ) { return canvas_.take( arena, high, layout ); }
    int more( const Arena& arena ); // A small part of make(), of 100.
    bool made() const { return canvas_.made(); }

    // Another field. The old one stays to be seen until the new one is ready; begin a fight in it at once then.
    void next( const Arena& arena );
    uint16_t* take_next( int high, uint32_t layout ) { return coming_ ? coming_->take( *coming_arena_, high, layout ) : nullptr; }
    uint16_t* take_sky( int wide, int high ) { return coming_ ? coming_->take_sky( wide, high ) : nullptr; }
    void forget() { coming_.reset(); }
    int more_next(); // A small part of it, of 100. At 100 it is there.
    void start( const Fight& fight, int me ); // A new fight: clean walls.

    void cast( int first, int second ) { heroes_[0] = uint8_t( first % HEROES ), heroes_[1] = uint8_t( second % HEROES ); } // Who they are.
    int hero_of( int who ) const { return heroes_[who & 1]; }

    // Once for every step of the fight, with what is new in it.
    void step( const Fight& fight, const Event* events, int count );
    // From the eyes of `me`, who looks there, or from somewhere else.
    void draw( uint16_t* pixels, int w, int h, const Fight& fight, uint16_t yaw, int16_t pitch );
    void draw_from( uint16_t* pixels, int w, int h, const Fight& fight, const Frame& eye, float zoom = .75f );

    Canvas& canvas() { return canvas_; }
    Flames& fire() { return fire_; }
    void praise( int who ) { praised_ = who; } // Puts him in the light; -1 is nobody.
    float hurt() const { return hurt_; } // From 1 to 0 after a hit, for the edge of the screen.
    size_t triangles() const { return painter_.triangles(); }

private:
    struct Body { // What the fight does not know: how he walks.
        float stride = 0, speed = 0, lean = 0, kick = 0, land = 0, spin = 0, spin_speed = 0, change = 0, side = 0, ahead = 0, flash = 0;
        uint8_t shown = 0;
        V3 at, muzzle;
    };
    // One thing to draw: as Blender made it, or as the game makes it itself.
    struct Thing {
        Thing( const Mesh& m ) : mesh( &m ) {}
        Thing( const Pictures::Model& m, size_t part, bool turns ) : skin( &m.parts[part] ), model( &m ), form( turns ) {}
        float reach() const { return mesh ? mesh->reach : skin->reach; }
        const Mesh* mesh = nullptr;
        const Skin* skin = nullptr;
        const Pictures::Model* model = nullptr;
        bool form = false; // It turns around in the light.
    };
    struct Loose { Thing thing; Frame at; V3 speed, axis; float turn, age, lasts, size, reach; bool burns; };

    void sky(); // And the refinery behind the wall.
    void scene( const Fight& fight, bool first_person );
    void outline( const Fight& fight, int who ); // Draws him with a line of light around him.
    void hero( const Fight& fight, int who );
    void weapon( const Frame& at, int kind, const Body& body, const Painter::Shade& shade, float pumped, float size = 1 );
    void hand( const Fight& fight, float yaw, float pitch );
    Thing part_of( int who, Pictures::HeroPart part ) const;
    Thing weapon_of( int kind ) const;
    void put( const Thing& thing, const Frame& at, const Painter::Shade& shade, float size = 1 );
    void limb( const Thing& thing, V3 from, V3 to, V3 up, const Painter::Shade& shade );
    void loosen( const Thing& thing, const Frame& at, V3 speed, float lasts, float size, bool burns = false );
    void blast( V3 at, int size );
    Painter::Shade shade_at( V3 at ) const;
    Frame weapon_in_hand( const Fighter& f, const Body& body, float yaw, float pitch ) const;
    float dice() { return float( scramble( ++dice_ ) >> 8 ) / 16777216; }

    const Arena *arena_ = nullptr, *coming_arena_ = nullptr;
    Canvas canvas_;
    std::unique_ptr<Canvas> coming_;
    Shapes shapes_;
    Pictures pictures_;
    bool read_ = false; // The pictures, good or not.
    Painter painter_;
    Flames fire_;
    std::vector<float> depth_, before_;
    uint16_t* pixels_ = nullptr;
    int w_ = 0, h_ = 0, praised_ = -1;
    std::vector<Loose> loose_;
    Body bodies_[2];
    int me_ = 0;
    uint8_t heroes_[2]{ Wrecker, Hangman };
    float shake_ = 0, hurt_ = 0, time_ = 0;
    uint32_t dice_ = 7;
};

} // namespace hellyard
