//
//  PocketOS Labs - CASIBARI app entry
//

#pragma once

// Includes
#include "pocketos/app.h"
#include "rules.h"

namespace casibari {

constexpr const char* SAVE_PATH = "apps/casibari.save";

PocketOSApp descriptor();

// The Hap button for a second thumb. PocketOS itself follows one finger, so a
// host with more fingers keeps this one apart and reports it here.
bool on_bite_button( int x, int y );
void bite_button( bool down );

// Read-only, for the virtual device and the tests.
enum class View : uint8_t { Menu, Play };
const Game& game();
View view();
int level();
int selected();
uint32_t best_ticks( int level );

} // namespace casibari
