//
//  PocketOS Labs - KNALHARD - virtual device
//

#pragma once

// Includes
#include <cstddef>
#include <cstdint>

namespace knalhard_host {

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
void triggers( int left, int right ); // 0 to 65535.
// How far the mouse went since the last call, and its buttons.
void mouse( int x, int y, int wheel, bool left, bool right );

// Two players. `post` takes a packet to the other device; without it the game says that it can not.
void set_post( void ( *post )( const uint8_t* data, size_t size ) );
bool wants_link(); // The player looks for somebody, or plays with him.
void linked( int number ); // 0 and 1 are the two players, -1 when the other one is gone.
void packet( const uint8_t* data, size_t size ); // From the other device.

// All fingers and keys are gone, for example because the window lost them.
void let_go();

// The one file of the app. A size of zero is no file.
bool set_file( const void* data, size_t size );
const uint8_t* file_data();
size_t file_size();
// Where a written file really goes. False when that did not work; then the app hears it.
void set_store( bool ( *store )( const void* data, size_t size ) );

} // namespace knalhard_host
