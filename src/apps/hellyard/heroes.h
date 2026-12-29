//
//  PocketOS Labs - HELLYARD - who can fight
//
//  A hero is a face, a voice and a colour. The rules do not know them: everybody is
//  as big, as fast and as strong as everybody else (rule H1).
//

#pragma once

// Includes
#include "space.h"

namespace hellyard {

enum HeroName : uint8_t { Wrecker, Hangman, Banshee, Anvil, HEROES };

struct HeroCard {
    const char *name, *itself, *him, *his_story;
    uint32_t colour; // Of his name.
    V3 glow; // Of what flies off him.
};

constexpr HeroCard HERO_CARDS[HEROES]{
    { "WRECKER", "HIMSELF", "HIM", "Breaks everything. Fixes nothing.", 0xff5a3c, { .4f, .9f, 2.4f } },
    { "HANGMAN", "HIMSELF", "HIM", "Polite. Patient. Last thing you see.", 0xffc24a, { 2.4f, 1.1f, .3f } },
    { "BANSHEE", "HERSELF", "HER", "If you hear her scream, you missed.", 0xc79bff, { 1.5f, .5f, 2.6f } },
    { "ANVIL", "HIMSELF", "HIM", "Older than your excuses. Harder too.", 0xe0b060, { 2.4f, 1.4f, .4f } },
};

} // namespace hellyard
