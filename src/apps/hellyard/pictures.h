//
//  PocketOS Labs - HELLYARD - what was made in Blender
//
//  The evening sky, the refinery behind the wall, the weapons and the two heroes. Blender worked out
//  the light on them once; here they only have to be drawn. `pictures.bin` holds them:
//  tools/blender makes the pictures, tools/pack_hellyard_pictures.py packs them.
//

#pragma once

// Includes
#include "space.h"
#include <cstddef>
#include <vector>

namespace hellyard {

struct Picture {
    int wide = 0, high = 0;
    std::vector<uint16_t> pixels; // RGB565, row after row from the top.
};

// Triangles that find their colours in a picture.
struct Skin {
    struct Corner { V3 at, normal; float u, v; };
    // cross( b - a, c - a ) points outward. What glows is as bright in the shade.
    struct Face { uint16_t a, b, c; bool glows; };
    std::vector<Corner> corners;
    std::vector<Face> faces;
    float reach = 0; // The corner furthest from the middle.
};

// Reads a baseline JPEG, in colour, whole or with colours at half size. False when it is anything else.
bool read_jpeg( const uint8_t* data, size_t size, Picture& picture );

struct Pictures {
    struct Model {
        Picture sheet, small; // The small one is for far away.
        std::vector<Skin> parts;
    };
    Picture sky, works;
    Skin works_shape;
    std::vector<Model> weapons; // As the weapons of the rules. The second part is the pump, the barrels or the warhead.
    enum HeroPart { Hips, Chest, Head, UpperArm, LowerArm, Hand, UpperLeg, LowerLeg, Boot, HERO_PARTS };
    std::vector<Model> heroes; // Their arms and legs are one metre long, as in Hero.

    // All of it, or nothing: false when something is missing or damaged. Then everything stays empty.
    bool read( const uint8_t* data, size_t size );
    bool there() const { return !sky.pixels.empty(); }
};

extern const uint64_t PICTURE_BANK[]; // pictures.bin, put into the program by tools/build_hellyard.py.
extern const size_t PICTURE_BANK_BYTES;

} // namespace hellyard
