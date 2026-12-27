//
//  PocketOS Labs - RIDDIM live app entry
//

#pragma once

// Includes
#include "pocketos/app.h"
#include "studio.h"

namespace riddim_live {

PocketOSApp descriptor();

// Read-only diagnostics used by the virtual device and FAST.
const Studio& state();
unsigned selected();
int view();
bool attached();

} // namespace riddim_live
