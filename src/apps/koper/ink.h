//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - ink
//
//  Draws one layer of a board into a mask and lays it over a picture. Copper
//  is full of overlapping shapes; in a mask they become one, so a half
//  transparent layer has the same colour everywhere.
//
//     shapes -> mask (how much of each pixel is covered) -> picture, RGB565
//

#pragma once

// Includes
#include "schematic.h"

#include <cstdint>
#include <string>
#include <vector>

namespace pocketos::koper {

// The colour between two others; (part) is 0 to 255.
uint16_t mix( uint16_t under, uint16_t over, int part );

// All places are in pixels.
class Ink {
public:
    void resize( int width, int height );
    int width() const { return width_; }
    int height() const { return height_; }

    void clear(); // The mask.
    void stroke( Point a, Point b, float width );
    void begin_area();
    void corner( Point p );
    void close_loop(); // The next corner begins another outline of the same area.
    void end_area( bool holes = false ); // With (holes) an outline inside another takes away.

    // One line in the system font. (at) is its middle, (angle) goes to the left.
    void text( const std::string& value, Point at, float height, float width, float angle, bool mirrored, float weight );

    // Takes away what (stroke) covers.
    void hole( Point a, Point b, float width );

    // Lays the mask over the picture; (strength) is 0 to 255. Where (below) has
    // nothing, (other) is the colour.
    void lay( std::vector<uint16_t>& picture, uint16_t color, int strength ) const;
    void lay( std::vector<uint16_t>& picture, uint16_t color, uint16_t other, const std::vector<uint8_t>& below, int strength ) const;

    const std::vector<uint8_t>& mask() const { return mask_; }

private:
    template <typename Use> void each_pixel( Point a, Point b, float width, Use use );
    void cover( int x, int y, float amount );
    void grow( int x0, int y0, int x1, int y1 );

    int width_ = 0;
    int height_ = 0;
    std::vector<uint8_t> mask_;
    std::vector<float> sums_;      // For an area: the change of the cover along a row.
    int used_x0_ = 0, used_y0_ = 0, used_x1_ = 0, used_y1_ = 0; // Where the mask has something.
    int area_x0_ = 0, area_y0_ = 0, area_x1_ = 0, area_y1_ = 0;
    Point first_, last_;
    bool open_ = false;
    void edge( Point a, Point b );
};

} // namespace pocketos::koper
