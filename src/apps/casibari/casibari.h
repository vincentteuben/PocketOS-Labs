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

// Read-only, for the virtual device and the tests.
enum class View : uint8_t { Menu, Play };
const Game& game();
View view();
int level();
int selected();
uint32_t best_ticks( int level );

} // namespace casibari
