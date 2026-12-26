#pragma once

// RIZZISTA Studio: presentation only. The Dushi project and board remain authoritative.
#include "widgets.h"

namespace pocketos::koper {

void enable_studio( bool enabled );
bool studio_enabled();
bool studio_wide( PocketOSAppContext& c );
int workspace_top( PocketOSAppContext& c );
int workspace_side( PocketOSAppContext& c );
Button studio_theme( PocketOSAppContext& c );
Button studio_3d( PocketOSAppContext& c );
void studio_bar( PocketOSAppContext& c, bool board );
void toggle_theme( PocketOSAppContext& c );
void studio_status( PocketOSAppContext& c, const char* text );
constexpr int STUDIO_TOOLS = 60;
constexpr int STUDIO_INSPECTOR = 290;
constexpr int STUDIO_STATUS = 30;

}
