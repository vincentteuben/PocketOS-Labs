//
//  PocketOS Labs - RIZZISTA - application
//

#pragma once

// Includes
#include "pocketos/app.h"

#include <string>

PocketOSApp pocket_os_koper_app();

namespace pocketos::koper {

// What is on the screen, in words: for screen readers and for tests.
std::string situation();
void studio_request( int action );

// True when new files would push out changes. A host asks this before it
// takes files that the user did not choose with Open.
bool unsaved();

// A host that wants to stop asks here, and stops once it may.
void ask_to_close();
bool may_close();

// Tells the user that new files have to wait for the changes.
void refuse_files();

// Extra input that PocketOS events do not carry: two fingers or a wheel.
void pinch( float factor, float x, float y );
void pan( float dx, float dy );

// The current touch became a pinch and must not press anything.
void ignore_touch();

} // namespace pocketos::koper
