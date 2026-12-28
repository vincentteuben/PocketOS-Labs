//
//  PocketOS Labs - CASIBARI virtual device
//

#pragma once

// Includes
#include <cstddef>
#include <cstdint>

namespace casibari_host {

constexpr int WIDTH = 1280, HEIGHT = 720;
constexpr std::size_t BLOCK = 256, SAVE_CAPACITY = 512;

enum class Key : unsigned { Primary, Secondary, Reset };

bool start();
void step( uint32_t now );
int home_state(); // -1 during boot, 1 in Silk Launcher, 0 in the app.
bool toggle_home();
void touch( int x, int y, bool down );
void cancel();
void axes( float move_x, float move_y, float look_x, float look_y );
void press( Key key );
const uint16_t* pixels();
uint32_t frames();
const int16_t* pull();
bool ready();

// The one file of the game, kept by whoever hosts this device.
bool load_save( const void* data, std::size_t size );
const uint8_t* save_data();
std::size_t save_size();
uint32_t save_revision();

} // namespace casibari_host
