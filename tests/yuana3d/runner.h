//
//  PocketOS Labs - YUANA 3D - a player for the tests
//
//  Looks only at what a player can see: the things in front of her.
//

#pragma once

// Includes
#include "../../src/apps/yuana3d/game.h"
#include <cstdlib>

struct Runner {
    int favourite = 0; // -1, 0 or 1.
    bool mangoes = false; // Goes for every mango.

    yuana3d::Press look( const yuana3d::Game& game ) const {
        using namespace yuana3d;
        const int speed = speed_at( game.way );
        int32_t row = INT32_MAX;
        const Thing* mango = nullptr;
        for ( const Thing& t : game.things ) {
            if ( t.kind == Kind::None ) continue;
            if ( t.kind == Kind::Mango ) {
                if ( t.at > game.way - 200 && ( !mango || t.at < mango->at ) ) mango = &t;
            } else if ( t.at > game.way - 900 && t.at < row ) row = t.at; // Until it is behind her tail.
        }

        bool rock[3]{}, crab[3]{}, log = false, net = false;
        for ( const Thing& t : game.things ) {
            if ( t.at != row ) continue;
            if ( t.kind == Kind::Rock ) rock[t.lane + 1] = true;
            if ( t.kind == Kind::Crab ) crab[t.lane + 1] = true;
            log = log || t.kind == Kind::Log;
            net = net || t.kind == Kind::Net;
        }

        // First the way past the row, then what she likes.
        // A mango with time enough to come back comes before both.
        const bool first = mangoes && mango && mango->at < row - 24 * speed;
        int best = game.lane, least = 1000;
        for ( int lane = -1; lane <= 1; ++lane ) {
            int cost = std::abs( lane - favourite ) * 10 + std::abs( lane - game.lane );
            if ( rock[lane + 1] && !first ) cost += 500;
            if ( mangoes && mango && mango->at <= row + 3000 && mango->lane != lane ) cost += 100;
            if ( cost < least ) least = cost, best = lane;
        }

        Press press;
        press.left = best < game.lane;
        press.right = best > game.lane;
        const int32_t left = row - game.way;
        if ( ( log || crab[best + 1] ) && !game.in_air() && left <= 21 * speed ) press.jump = true;
        if ( net && !game.duck && left <= 14 * speed ) press.duck = true;
        return press;
    }
};
