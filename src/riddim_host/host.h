//
//  PocketOS Labs - RIDDIM virtual device
//

#pragma once

// Includes
#include <cstddef>
#include <cstdint>

namespace riddim_host {
constexpr int WIDTH = 960, HEIGHT = 540;
constexpr size_t BLOCK = 256;

bool start();
void step( uint32_t now );
void touch( int x, int y, bool down );
void cancel();
const uint16_t* pixels();
uint32_t frames();
const int16_t* pull();
bool ready();
} // namespace riddim_host
