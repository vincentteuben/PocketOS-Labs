//
//  PocketOS Labs - HELLYARD - everything FENIX reads its colours from
//
//  One big sheet: a small table of paints from dark to shining, the evening sky,
//  and every wall and floor of the arena, painted and lit piece by piece. As no
//  two pieces share their paint, an explosion can leave its soot on the wall.
//

#pragma once

// Includes
#include "pictures.h"
#include <memory>
#include <vector>

namespace hellyard {

enum Paint : uint8_t {
    Black, Rubber, Dark, Steel, SteelLight, Chrome, Gold, Brass, Wood, WoodLight, Olive, OliveLight, Orange, Red, RedDark, White, Cream,
    Violet, VioletLight, Yellow, Blue, BlueDark, Green, GreenDark, SkinBrown, SkinPink, Hair, Grey, GreyLight, Rust, Copper, Concrete, Tan,
    Glass, GlowCyan, GlowOrange, GlowRed, GlowGreen, GlowWhite, GlowYellow, GlowBlue, Ember, Haze, HazeDark,
    PAINTS
};
constexpr int SHADES = 64, SHADE_WHOLE = 36; // This row is the paint itself; above it shines.

struct Lamp { V3 at, light; };

// The time of the day in a field, and what shines there.
struct Air {
    V3 to_sun, sun; // At night that is the moon.
    V3 sky[4];      // From the horizon up.
    V3 glow;        // Around the sun, low above the ground.
    std::vector<Lamp> lamps;
    V3 sky_light( V3 way ) const; // What comes from the sky in that direction, without the sun.
    float strength() const { return std::min( 1.f, sun.x / 2.5f ); } // Of the sun, next to that of the evening.
};
const Air& air_of( int field );

// A flat piece of the arena with its own part of the sheet.
struct Piece {
    V3 corner, right, up, normal; // The whole width and height.
    int left, top, wide, high;    // On the sheet.
};

class Canvas {
public:
    static constexpr int WIDE = 2048, SKY_HIGH = 384, TEXELS = 32; // Texels in a metre.
    static constexpr float SKY_LOW = -.12f, SKY_TOP = 1.45f; // Radians.

    Canvas();
    ~Canvas();
    Canvas( Canvas&& );
    Canvas& operator=( Canvas&& );

    // Paints everything; takes about a second. The sky only when nothing better is there.
    void make( const Arena& arena, bool with_sky = true );
    const Air& air() const { return *air_; }
    // The same, one small piece for each call. Tells how much is done, of 100.
    int more( const Arena& arena, bool with_sky = true );
    // Or somebody else has a picture of it, this high and with this layout: where its rows from SHADES on go,
    // or null when it is of another arena.
    uint16_t* take( const Arena& arena, int high, uint32_t layout );
    // The same for what lies behind the wall: all around, from SKY_LOW to SKY_TOP. Null for a size that can not be.
    uint16_t* take_sky( int wide, int high );
    const Picture* dome() const { return dome_.pixels.empty() ? nullptr : &dome_; }
    // A number for where every piece lies, in the yard and on the sheet. Known once the painting has begun.
    uint32_t layout() const;
    bool made() const { return !first_.empty(); }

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
    struct Order { int solid, side; };
    void begin( const Arena& arena );
    void fill_air( const Rays& rays );
    void paints();
    void sky();
    void piece( const Arena& arena, const Rays& rays, Piece& piece, const Solid& solid, int side );

    const Air* air_ = &air_of( 0 );
    std::vector<uint16_t> sheet_, first_;
    Picture dome_;
    std::vector<Piece> pieces_;
    std::unique_ptr<Rays> rays_; // Only while painting.
    std::vector<Order> orders_;
    size_t painted_ = 0;
    std::vector<Light> lit_;
    bool dirty_ = false;
};

} // namespace hellyard
