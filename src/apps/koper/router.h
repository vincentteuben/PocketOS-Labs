//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - way for a track
//
//  Finds the way of one track from here to there on one layer, straight or at 45
//  degrees, around everything of another net. First the plain ways with one
//  corner, then a search on a fine grid of which the corners are taken out again.
//

#pragma once

// Includes
#include "copper.h"

#include <set>
#include <string>
#include <vector>

namespace pocketos::koper {

struct Way {
    std::vector<Point> points; // With both ends. Empty when there is none.
    std::string problem;       // What was in the way.
};

struct Trip {
    int net = NO_NET;
    Point from, to;
    int layer = 0;    // In Board::layers.
    float width = 0;
};

// Things in (ignored), by their place in the file, are about to go.
Way find_way( const Copper& copper, const Trip& trip, const std::set<size_t>& ignored = {} );

} // namespace pocketos::koper
