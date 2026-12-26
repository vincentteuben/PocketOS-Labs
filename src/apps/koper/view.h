//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - view of a sheet
//
//  Knows which part of the sheet is on the screen and draws it with the
//  public PocketOS drawing calls.
//

#pragma once

// Includes
#include "layout.h"
#include "schematic.h"
#include "pocketos/app.h"

namespace pocketos::koper {

struct Canvas {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

class View {
public:
    static constexpr float MIN_SCALE = 0.2f; // Pixels for one millimetre.
    static constexpr float MAX_SCALE = 60.0f;

    // How far the picture may grow, by hand and to fit, and the edge around it.
    void limit( float deepest, float fitted, float margin ) { max_scale_ = deepest, fitted_ = fitted, margin_ = margin; }
    void mirror() { goal_.x = -goal_.x, center_.x = -center_.x; } // Left becomes right.

    void resize( Canvas canvas ) { canvas_ = canvas; }
    const Canvas& canvas() const { return canvas_; }

    // (foot) is a strip of pixels below that stays free, for a card.
    void fit( const Box& box, bool at_once = false, int foot = 0 );
    void pan( float dx, float dy );
    void zoom( float factor, float x, float y );
    void look_at( Point place, float scale );

    // One animation step; true while the picture still moves.
    bool step( bool animated );

    float scale() const { return scale_; }
    float goal_scale() const { return goal_scale_; }
    Point to_sheet( float x, float y ) const;
    float screen_x( float x ) const { return float( canvas_.x ) + float( canvas_.w ) / 2 + ( x - center_.x ) * scale_; }
    float screen_y( float y ) const { return float( canvas_.y ) + float( canvas_.h ) / 2 + ( y - center_.y ) * scale_; }

    void draw( PocketOSAppContext& c, const Schematic& schematic, int selected ) const;
    void draw_marker( PocketOSAppContext& c, Point place, uint16_t color ) const;

    // For drawing: the edge of the page with dots every 2.54 mm, a line and a
    // box that stand out, and a part on its way to another place.
    void draw_paper( PocketOSAppContext& c, const Box& page ) const;
    void draw_line( PocketOSAppContext& c, Point a, Point b, uint16_t color, int width = 5 ) const { line( c, a, b, width, color ); }
    void draw_box( PocketOSAppContext& c, const Box& box, uint16_t color ) const;
    void draw_ghost( PocketOSAppContext& c, const Schematic& schematic, int symbol, Point shift, uint16_t color ) const;

private:
    void line( PocketOSAppContext& c, Point a, Point b, int width, uint16_t color ) const;
    void area( PocketOSAppContext& c, const std::vector<Point>& points, uint16_t color ) const;
    void text( PocketOSAppContext& c, const Text& text, uint16_t color, uint16_t faint ) const;

    Canvas canvas_;
    Point center_;
    Point goal_;
    float scale_ = 1;
    float goal_scale_ = 1;
    float max_scale_ = MAX_SCALE;
    float fitted_ = 16;
    float margin_ = 4;
};

} // namespace pocketos::koper
