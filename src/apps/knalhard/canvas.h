//
//  PocketOS Labs - KNALHARD - everything FENIX reads its colours from
//
//  One big sheet: a small table of paints from dark to shining, the evening sky,
//  and every wall and floor of the arena, painted and lit piece by piece. As no
//  two pieces share their paint, an explosion can leave its soot on the wall.
//

#pragma once

// Includes
#include "space.h"
#include <vector>

namespace knalhard {

enum Paint : uint8_t {
    Black, Rubber, Dark, Steel, SteelLight, Chrome, Gold, Brass, Wood, WoodLight, Olive, OliveLight, Orange, Red, RedDark, White, Cream,
    Violet, VioletLight, Yellow, Blue, BlueDark, Green, GreenDark, SkinBrown, SkinPink, Hair, Grey, GreyLight, Rust, Copper, Concrete, Tan,
    Glass, GlowCyan, GlowOrange, GlowRed, GlowGreen, GlowWhite, GlowYellow, GlowBlue, Ember, Haze, HazeDark,
    PAINTS
};
constexpr int SHADES = 64, SHADE_WHOLE = 36; // This row is the paint itself; above it shines.

constexpr V3 SUN_LIGHT{ 2.5f, 1.42f, .72f };
inline V3 to_sun() { return unit( { -.72f, .46f, .56f } ); }
V3 sky_light( V3 way ); // What comes from the sky in that direction, without the sun.

struct Lamp { V3 at, light; };
const std::vector<Lamp>& lamps();

// A flat piece of the arena with its own part of the sheet.
struct Piece {
    V3 corner, right, up, normal; // The whole width and height.
    int left, top, wide, high;    // On the sheet.
};

class Canvas {
public:
    static constexpr int WIDE = 2048, SKY_HIGH = 384, TEXELS = 22; // Texels in a metre.
    static constexpr float SKY_LOW = -.12f, SKY_TOP = 1.45f; // Radians.

    // Paints everything; takes about a second.
    void make( const Arena& arena );
    bool made() const { return !sheet_.empty(); }

    const uint16_t* sheet() const { return sheet_.data(); }
    int high() const { return int( sheet_.size() / WIDE ); }
    const std::vector<Piece>& pieces() const { return pieces_; }

    // Soot around a blast, and the hole of a bullet. clean() takes all of it away.
    void scorch( V3 at, float size, uint32_t seed );
    void hole( V3 at, uint32_t seed );
    void clean();

    // How light it is for something that moves: the sun (0 to 1) and the rest.
    struct Light { float sun; V3 rest; };
    Light light_at( V3 at ) const;

private:
    struct Rays;
    void paints();
    void sky();
    void piece( const Arena& arena, const Rays& rays, Piece& piece, const Solid& solid, int side );

    std::vector<uint16_t> sheet_, first_;
    std::vector<Piece> pieces_;
    std::vector<Light> air_;
    bool dirty_ = false;
};

} // namespace knalhard
