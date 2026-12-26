//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - screen for a board
//
//     +---------------------------+---------+----+
//     | Back  title               |    size      |
//     |                           | Layers  |Open|
//     |          board            | F.Cu  o | -  |  the panel is beside a wide
//     |                           | B.Cu  o | Fit|  screen and over the foot of
//     |                           |---------| +  |  a tall one
//     |                           | U1      |Lay.|
//     |                           | ...     |Flip|
//     +---------------------------+---------+----+
//

#pragma once

// Includes
#include "board_view.h"
#include "widgets.h"

#include <memory>
#include <string>

namespace pocketos::koper {

class BoardScreen {
public:
    // What the app has to do after a touch.
    enum class Wish : uint8_t { None, Open, Back };

    // Null, or a readable reason why this is no board.
    const char* open( std::string content, std::string title );

    void draw( PocketOSAppContext& c );
    Wish event( PocketOSAppContext& c, const PocketOSEvent& e );

    // True when a key had a meaning here; the last event.
    bool used() const { return used_; }

    std::string situation() const;
    void zoom( float factor, float x, float y ) { picture_.view.zoom( factor, x, y ); }
    void pan( float dx, float dy ) { picture_.view.pan( dx, dy ); }

private:
    enum class Tool : uint8_t { Open, Minus, Fit, Plus, Layers, Flip };
    struct Row {
        std::string name;
        std::string value;
        bool whole = false; // Over the whole width of the panel.
    };

    Canvas area( PocketOSAppContext& c ) const;  // Of the picture.
    Canvas panel( PocketOSAppContext& c ) const; // Empty when it is closed.
    Canvas list( PocketOSAppContext& c ) const;  // The layers on the panel.
    std::vector<Row> properties() const;
    std::vector<Row> lines( PocketOSAppContext& c ) const;
    std::string size() const;
    bool incomplete() const;
    bool has_choice() const { return choice_.part != NO_OWNER || choice_.net != NO_NET; }

    void draw_panel( PocketOSAppContext& c );
    void draw_card( PocketOSAppContext& c );
    void press( PocketOSAppContext& c, int index );
    void tap( Point p );
    void scroll( PocketOSAppContext& c, float by );

    std::unique_ptr<Board> board_;
    std::string title_;
    BoardView picture_;
    std::vector<int> listed_; // The layers that have something on them.
    Spotlight choice_;
    int layers_open_ = -1;    // -1 until the first picture knows the screen.
    float scrolled_ = 0;
    int card_height_ = 0;
    bool information_ = false;
    bool fresh_ = true;       // The board still has to be fitted.
    bool used_ = false;
    enum class Drag : uint8_t { None, Picture, List } drag_ = Drag::None;
    int pressed_ = -1;
    uint32_t pressed_at_ = 0;
};

} // namespace pocketos::koper
