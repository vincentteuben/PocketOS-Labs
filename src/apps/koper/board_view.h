//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - picture of a board
//
//  Draws the layers of a board over each other, as seen from the front or from
//  the back. The picture is kept until something about it changes.
//
//     background, board, copper from far to near, pads and vias, holes,
//     drawings, print, edge
//

#pragma once

// Includes
#include "board.h"
#include "ink.h"
#include "view.h"

#include <cstdint>
#include <vector>

namespace pocketos::koper {

// What stands out in the picture.
struct Spotlight {
    int part = NO_OWNER;
    int pad = -1;
    int net = NO_NET;
};

class BoardView {
public:
    View view; // Its places are those of the screen: from the back, left is right.

    void open( const Board& board );
    void change( const Board& board ); // The same board after a change.
    void resize( Canvas canvas );
    void fit( bool at_once = false, int foot = 0 );
    bool all_shown() const { return view.goal_scale() <= fitted_ * 1.01f; } // Nobody came closer since fit().

    bool back() const { return back_; }
    void flip();

    // The copper layer that lies over the others, or -1 for the near side.
    int upper = -1;

    // One entry for each layer of the board.
    std::vector<bool> visible;

    // The point of the board below a place on the screen.
    Point to_board( float x, float y ) const;
    Point on_screen( Point p ) const;

    void draw( PocketOSAppContext& c, const Board& board, const Spotlight& choice );

    static uint16_t color_of( const Board& board, int layer );

private:
    void render( PocketOSAppContext& c, const Board& board, const Spotlight& choice );
    void put( const Stroke& stroke, float grow = 0 );
    void put( const Board& board, const Fill& fill );
    void texts( const BoardLayer& layer );

    Box size_;
    float fitted_ = 0;
    bool back_ = false;
    Ink ink_;
    std::vector<uint16_t> picture_;
    std::vector<uint8_t> body_; // Where the board itself is.
    std::vector<float> drawn_;  // What the picture was made of.
};

} // namespace pocketos::koper
