//
//  PocketOS Labs - YUANA 3D - virtual device
//

#pragma once

// Includes
#include <cstddef>
#include <cstdint>

namespace yuana3d_host {

constexpr size_t BLOCK = 256; // Stereo frames per pull.
constexpr size_t FILE_CAPACITY = 64;

bool start( int w, int h );
void step( uint32_t now );
int home_state(); // -1 during boot, 1 in Silk Launcher, 0 in the app.
bool toggle_home();
int width();
int height();
const uint16_t* pixels();
uint32_t frames();
const int16_t* pull();

// Every finger has its own number until it is lifted.
void finger( uint32_t id, int x, int y, bool down );
// USB HID number of a key.
void key( uint16_t code, bool down );
// A gamepad: the bits of Gamepad::Button and the two sticks.
void pad( bool there, uint32_t buttons, int left_x, int left_y = 0, int right_x = 0, int right_y = 0 );
// All fingers and keys are gone, for example because the window lost them.
void let_go();

// The one file of the app. A size of zero is no file.
bool set_file( const void* data, size_t size );
const uint8_t* file_data();
size_t file_size();
// Where a written file really goes. False when that did not work; then the app hears it.
void set_store( bool ( *store )( const void* data, size_t size ) );

} // namespace yuana3d_host
