//
//  PocketOS Labs - YUANA - a small brush
//
//  Soft shapes painted into a picture, once, when a level opens. While playing
//  the finished pictures are only copied. One unit is 1/48 of a tile.
//

#pragma once

// Includes
#include <cstdint>
#include <vector>

namespace yuana {

struct Color {
    uint8_t r = 0, g = 0, b = 0, a = 255;
};

constexpr Color hex( uint32_t rgb, int alpha = 255 ) {
    return { uint8_t( rgb >> 16 ), uint8_t( rgb >> 8 ), uint8_t( rgb ), uint8_t( alpha ) };
}

uint16_t rgb565( Color color );

struct Point {
    float x, y;
};

struct Shape {
    enum Type : uint8_t { Oval, Bone, Poly } type = Oval;
    float a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
    std::vector<Point> points;

    // Distance to the edge, negative inside.
    float distance( float x, float y ) const;
};

using Shapes = std::vector<Shape>;

Shape oval( float x, float y, float rx, float ry, float degrees = 0 );
// A round line from one circle to another.
Shape bone( float x0, float y0, float r0, float x1, float y1, float r1 );
Shape poly( std::vector<Point> points, float round = 0 );
// A round line through points, from thick to thin.
Shapes line( const std::vector<Point>& points, float first, float last );

struct Picture {
    int w = 0, h = 0;
    int left = 0, top = 0; // Where the corner is, seen from the place it is drawn at.
    std::vector<uint32_t> pixels; // Alpha, blue, green, red; colours already times alpha.
};

class Canvas {
public:
    // The part of the drawing plane to keep, in units.
    Canvas( float left, float top, float right, float bottom, float scale );

    void fill( const Shapes& shapes, Color color, float grow = 0, const Shapes* inside = nullptr );
    void fill( const Shapes& shapes, Color above, Color below, float grow = 0, const Shapes* inside = nullptr );

    Picture take();

private:
    Picture picture_;
    float left_, top_, scale_;
};

// Where the pictures go: RGB565, w * h.
struct Target {
    uint16_t* pixels;
    int w, h;
};

void draw( const Target& target, const Picture& picture, int x, int y, bool mirror = false, int alpha = 255 );

} // namespace yuana
