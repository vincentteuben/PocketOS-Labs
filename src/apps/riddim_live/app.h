//
//  PocketOS Labs - RIDDIM live app entry
//

#pragma once

// Includes
#include "pocketos/app.h"
#include "synth.h"

namespace riddim_live {

PocketOSApp descriptor();

// Read-only diagnostics used by the virtual device and FAST.
const Engine& state();
unsigned selected();
int view();
bool attached();

} // namespace riddim_live
