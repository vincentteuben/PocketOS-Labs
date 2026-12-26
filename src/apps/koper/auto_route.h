//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - all tracks at once
//
//  Draws every connection that is still open, on the front and the back. The
//  shortest go first. One that finds no way may go through others that were drawn
//  here; those then look for another way. What was on the board stays as it is.
//
//     Desk -> AutoRoute -> go_on() ... -> lines and drops -> BoardEdit::draw_all()
//

#pragma once

// Includes
#include "board_edit.h"

#include <memory>
#include <vector>

namespace pocketos::koper {

class AutoRoute {
public:
    // (width) of a track where there is room, and (thin) where that finds no way.
    // Below what the rules ask for it is made wider.
    // Every (variant) goes about it in another way; 0 is the plain one.
    AutoRoute( DeskPointer desk, float width, float thin, int variant = 0 );

    // Works for about this long. False when it is done.
    bool go_on( float seconds );
    bool busy() const { return !done_; }
    bool first() const { return turns_ < total(); } // Everything gets its first turn.

    // Enough: takes the best that it had.
    void stop();
    float spent() const { return spent_; } // Seconds of work.

    int total() const { return int( links_.size() ); }
    int made() const { return made_; }
    int skipped() const { return skipped_; } // Between inner layers, which this does not draw.

    // What is drawn at this moment. Never closer to anything than the rules allow.
    std::vector<NewTrack> tracks() const;
    std::vector<NewVia> vias() const;

private:
    struct Route {
        std::vector<NewTrack> tracks;
        std::vector<NewVia> vias;
        float cost = 0;
        bool empty() const { return tracks.empty(); }
    };
    struct Link {
        Airwire wire;
        uint64_t from = 0, to = 0; // Layers of its ends.
        float length = 0;
        float width = 0, thin = 0;
        int tries = 0;
        int moved = 0;             // How often it had to go for another one.
        Route route;
    };
    struct Look {
        bool through = false;    // May go through what was drawn here.
        bool everywhere = false; // Not only around the ends.
        bool fine = false;       // With small steps.
    };

    Route find( int link, float width, const Look& look, std::vector<int>& crossed );
    void lay( int link );
    void lift( int link );
    bool next();
    void keep_best();

    DeskPointer desk_;
    std::unique_ptr<Copper> copper_;
    int layers_[2] = { -1, -1 };
    float lean_[2][4] = {}; // What a step costs more, by layer and direction.
    std::vector<Link> links_;
    std::vector<int> queue_;
    std::vector<Route> best_;
    int made_ = 0, best_made_ = 0, skipped_ = 0, turns_ = 0;
    size_t polish_ = 0;
    bool done_ = false;
    float spent_ = 0;

    // Of the cells of one search, for both layers.
    std::vector<float> cost_, extra_, via_extra_;
    std::vector<int8_t> from_, state_, via_state_;
};

} // namespace pocketos::koper
