//
//  HEKTA - virtual physical display and touch contract bridge
//
#pragma once

// Includes
#include <cstdint>

namespace hekta_host {
constexpr int WIDTH=1280, HEIGHT=800;
bool start();
void step( uint32_t now );
void touch( int x, int y, bool down );
void key( uint16_t code );
void keyboard( bool available );
void refresh();
const uint16_t* pixels();
uint32_t frames();
bool editing();
} // namespace hekta_host
