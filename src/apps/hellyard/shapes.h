//
//  PocketOS Labs - HELLYARD - everything that is not a wall
//
//  Heroes, weapons, barrels, supplies and the works behind the walls, built from
//  rounded boxes, turned profiles and plates. Our own designs; the drawings are in
//  design.svg. A corner knows which way the surface goes there, so that round
//  things look round.
//

#pragma once

// Includes
#include "canvas.h"
#include "heroes.h"
#include <vector>

namespace hellyard {

struct Mesh {
    struct Corner { V3 at, normal; };
    struct Face { uint32_t a, b, c; Paint paint; uint8_t shine; }; // Shine from 0 to 100.
    std::vector<Corner> corners;
    std::vector<Face> faces;
    float reach = 0; // The corner furthest from the middle.

    Paint paint = Grey; // For what is added next.
    int shine = 20;
    Mesh& with( Paint p, int s ) { return paint = p, shine = s, *this; }

    void box( V3 middle, V3 half, float round = 0 );
    struct Ring { float at, r; };
    // Turned around the line from a to b: rings of (part of the way, radius).
    void turned( V3 a, V3 b, const std::vector<Ring>& rings, int sides = 12 );
    void tube( V3 a, V3 b, float r0, float r1, int sides = 10 ) { turned( a, b, { { 0, r0 }, { 1, r1 } }, sides ); }
    void ball( V3 middle, V3 size, int sides = 12, int rings = 7 );
    // A bent pipe through points.
    void pipe( const std::vector<V3>& points, float r, int sides = 6 );
    void hoop( V3 middle, V3 axis, float r, float thick, int around = 16, int sides = 6 );
    // A flat shape without hollows: (z, y) points, thick in x, with rounded edges.
    struct Flat { float z, y; };
    void plate( const std::vector<Flat>& outline, float x0, float x1, float round = .006f );
    void spike( V3 from, V3 to, float r, int sides = 5 );
    void add( const Mesh& other, const Frame& at, V3 size = { 1, 1, 1 } );
    void done();

private:
    uint32_t corner( V3 at, V3 normal );
    void face( uint32_t a, uint32_t b, uint32_t c ) { faces.push_back( { a, b, c, paint, uint8_t( shine ) } ); }
    void quad( uint32_t a, uint32_t b, uint32_t c, uint32_t d ) { face( a, b, c ), face( a, c, d ); }
};

struct Hero {
    Mesh hips, chest, head, upper_arm, lower_arm, hand, upper_leg, lower_leg, boot;
};

struct Shapes {
    // In the hand: x right, y up, z where it shoots. The middle is the trigger hand.
    Mesh weapon[WEAPONS], pump, barrels, warhead;
    V3 muzzle[WEAPONS], left_hand[WEAPONS];
    Hero hero[HEROES];
    Mesh barrel, rocket, stick, shell, cartridge, chunk[3], pad;
    Mesh supply[6], ring;
    Mesh fixture, works; // Lamps, and the refinery behind the walls.
    std::vector<V3> flares; // Where gas burns on its chimneys.
    void make();
};

} // namespace hellyard
