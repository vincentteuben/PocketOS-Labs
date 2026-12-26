//
//  PocketOS Labs - RIZZISTA - virtual device
//
//  A PocketOS screen in memory with one app on it. The browser and the Linux
//  program both use it; they only add a window, a finger and files.
//

#pragma once

// Includes
#include <cstdint>
#include <string>
#include <vector>

#include "../apps/koper/files.h"

namespace koper_host {

bool start( int width, int height );

// Runs one frame at (now) milliseconds. A quiet screen is not drawn again.
void step( uint32_t now );
void wake();

void touch( int x, int y, bool down );

// A second finger came down: the first one was not a tap.
void cancel_touch();

// A real keyboard: a letter, or a PocketOSTextKey. Only heard while the user
// edits a text. The first key puts the on-screen keyboard away.
void key( uint16_t code );
void has_keyboard( bool available );
bool editing();

// Ends the editing of a text without keeping it.
void cancel_edit();

// RGB565, width * height. The counter changes with each new picture.
const uint16_t* pixels();
uint32_t frames();

// Files the app may see. publish() tells the app that they are complete.
void clear_files();
void add_file( const std::string& name, std::string content );
void publish_files();

// Says whether a file is there that the app did not get. Without it there is none.
void look_for_files( bool ( *look )( const std::string& name ) );

// True once after the app asked for a file picker.
bool take_file_request();
void has_file_picker( bool available );

// True once after the app asked to store files. Answer with finish_save().
bool take_save( std::vector<pocketos::koper::ProjectFile>& files );
void finish_save( bool saved, const std::string& message );

} // namespace koper_host
