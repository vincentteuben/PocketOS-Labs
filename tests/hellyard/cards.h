//
//  PocketOS Labs - HELLYARD - the promises as drawings, before and after
//
//  Written by hand, before the code. design.cpp draws them, and drawings_test.cpp
//  replays each of them with the real rules.
//

#pragma once

// Includes
#include <cstdint>

namespace hellyard_cards {

// A map from above; a cell is one metre. A is Wrecker, B is Hangman, o a barrel, # a wall.
// A stands on the left and does something in the first step; B only stands there.
enum class Does : uint8_t { Shotgun, Minigun, Rocket, Bolt, Dynamite, OwnFeet, BothRocket, Nothing };

struct Moment {
    int steps; // After the start.
    const char* caption;
    int a, b; // Health; 0 is out.
    int a_points, b_points;
    int barrels; // Still there.
};

struct Card {
    const char* promise;
    const char* title;
    const char* rows[5];
    Does does;
    int armour; // Of B.
    Moment moments[3];
};

constexpr Card CARDS[]{
    { "W1", "Hailstorm: van dichtbij dodelijk", { "         ", "         ", "  A B    ", "         ", "         " }, Does::Shotgun, 0,
        { { 0, "twee meter ertussen", 100, 100, 0, 0, 0 }, { 1, "bijna alles raakt", 100, 10, 0, 0, 0 }, { 53, "het tweede schot", 100, 0, 1, 0, 0 } } },
    { "W3", "Rocket: vol raak", { "           ", "           ", " A       B ", "           ", "           " }, Does::Rocket, 0,
        { { 0, "vuur!", 100, 100, 0, 0, 0 }, { 8, "hij is onderweg", 100, 100, 0, 0, 0 }, { 20, "een punt voor Wrecker", 100, 0, 1, 0, 0 } } },
    { "W4", "Bolt: dwars door alles heen", { "           ", "           ", " A    oo B ", "           ", "           " }, Does::Bolt, 0,
        { { 0, "twee vaten ervoor", 100, 100, 0, 0, 2 }, { 1, "in een keer door", 100, 25, 0, 0, 2 }, { 16, "en de vaten ontploffen", 100, 0, 1, 0, 0 } } },
    { "W5", "Dynamiet: na anderhalve seconde", { "           ", "           ", " A      B  ", "           ", "           " }, Does::Dynamite, 0,
        { { 0, "gooien", 100, 100, 0, 0, 0 }, { 80, "de lont brandt nog", 100, 100, 0, 0, 0 }, { 92, "boem: een punt", 100, 0, 1, 0, 0 } } },
    { "W6", "Een muur beschermt helemaal", { "       #   ", "       #   ", " A     # B ", "       #   ", "       #   " }, Does::Rocket, 0,
        { { 0, "Hangman staat erachter", 100, 100, 0, 0, 0 }, { 6, "onderweg", 100, 100, 0, 0, 0 }, { 20, "Hangman heeft niets", 100, 100, 0, 0, 0 } } },
    { "W7", "Vaten steken elkaar aan", { "              ", "              ", " A     o  o o ", "              ", "              " }, Does::Minigun, 0,
        { { 0, "drie vaten op een rij", 100, -1, 0, 0, 3 }, { 20, "het eerste gaat", 100, -1, 0, 0, 2 }, { 40, "de rest volgt vanzelf", 100, -1, 0, 0, 0 } } },
    { "R4", "Een harnas vangt de helft op", { "           ", "           ", " A       B ", "           ", "           " }, Does::Bolt, 50,
        { { 0, "Hangman draagt 50 harnas", 100, 100, 0, 0, 0 }, { 1, "75 schade, 38 voelt hij", 100, 62, 0, 0, 0 }, { 92, "bij het tweede schot", 100, 0, 1, 0, 0 } } },
    { "R5", "Jezelf opblazen helpt de ander", { "           ", "           ", " A       B ", "           ", "           " }, Does::OwnFeet, 0,
        { { 0, "naar je eigen voeten", 100, 100, 0, 0, 0 }, { 6, "de helft van de schade", 45, 100, 0, 0, 0 }, { 130, "zo krijgt Hangman een punt", 0, 100, 0, 1, 0 } } },
    { "R7", "Samen raak telt allebei", { "           ", "           ", " A       B ", "           ", "           " }, Does::BothRocket, 0,
        { { 0, "ze schieten tegelijk", 100, 100, 0, 0, 0 }, { 8, "de pijlen vliegen", 100, 100, 0, 0, 0 }, { 20, "allebei een punt", 0, 0, 1, 1, 0 } } },
};
constexpr int CARD_COUNT = int( sizeof( CARDS ) / sizeof( CARDS[0] ) );

} // namespace hellyard_cards
