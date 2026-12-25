//
//  PocketOS Labs - Koper - application
//

#pragma once

// Includes
#include "pocketos/app.h"

PocketOSApp pocket_os_koper_app();

namespace pocketos::koper {

// Extra input that PocketOS events do not carry: two fingers or a wheel.
void pinch( float factor, float x, float y );
void pan( float dx, float dy );

// The current touch became a pinch and must not press anything.
void ignore_touch();

} // namespace pocketos::koper
