// PocketOS Labs - reads and presets engine variables, nothing else.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "wl_def.h"
#include "bridge.h"

// The keys of the DOOM experiment. A saved configuration still wins, and
// the player can change them in the engine's own Control menu.
void wolf_set_default_keys() {
    buttonscan[bt_attack] = SDLK_SPACE;
    buttonscan[bt_use] = SDLK_E;
    buttonscan[bt_strafeleft] = SDLK_Q;
    buttonscan[bt_straferight] = SDLK_R;
}

bool wolf_playing() { return ingame && !menuactive && !demoplayback; }

bool wolf_menu() { return menuactive; }

void wolf_observe( int32_t* out ) {
    int open_doors = 0;
    for ( int i = 0; i < doornum; ++i ) open_doors += doorobjlist[i].action != dr_closed;

    out[0] = gamestate.mapon;
    out[1] = gamestate.health;
    out[2] = gamestate.ammo;
    out[3] = player ? player->x : 0;
    out[4] = player ? player->y : 0;
    out[5] = player ? player->angle : 0;
    out[6] = open_doors;
}
