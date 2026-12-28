//
//  PocketOS Labs - YUANA - the levels
//
//  Rules L1 to L5 of doc/YUANA-CONTRACT.md.
//

#pragma once

// Includes
#include "game.h"

namespace yuana {

constexpr int LEVELS = 13; // Four regions of three, and the last one.
constexpr int REGIONS = 4;
constexpr int FLOWERS = 3;

const Level& level( int number );

} // namespace yuana
