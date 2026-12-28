//
//  PocketOS Labs - YUANA 3D, the promises of the free levels as pictures
//
//  Written by hand before the game was there. design.cpp draws them and
//  walk_drawings_test.cpp plays them.
//
//  One letter of the ground is a cell of two metres, seen from the side; the
//  letters are those of levels.h. Where she is stands in tenths of a metre,
//  and the game may differ from the drawing by at most eight of them.
//
//  A move is ten steps: > < the stick to the right or the left, / to the right
//  and away, - nothing. J is > with a jump in the first step, j a jump on the spot.
//
//  @ she walks   j in the air   s on the slide   h on a liana   x hurt a moment ago   w ready
//

#pragma once

namespace yuana3d_cards {

struct WalkFrame { const char* moves; const char* caption; int x, y; char mood; int hearts, mangoes; };
struct WalkCard {
    const char* promise; const char* title;
    const char* ground; const char* things;
    int needed;
    int slide[4]; // From column and height to column and height.
    bool above; // Seen from above; then y is the way to the far side.
    WalkFrame frames[3];
};

constexpr WalkCard WALK_CARDS[] = {
    { "W2", "Elke kant op, even snel", "00000", "     ", 0, {}, true, {
        { "", "je duwt de stick opzij", 10, 0, '@', 3, 0 },
        { ">>", "naar rechts", 29, 0, '@', 3, 0 },
        { "//", "schuin gaat even hard", 46, 14, '@', 3, 0 } } },
    { "W3", "Een trapje loop je op", "000123", "      ", 0, {}, false, {
        { "", "drie treden", 10, 0, '@', 3, 0 },
        { ">>>>>", "vanzelf omhoog", 65, 5, '@', 3, 0 },
        { ">>", "en verder", 89, 10, '@', 3, 0 } } },
    { "W3", "Anderhalve meter spring je op", "000333", "      ", 0, {}, false, {
        { "", "een muurtje", 30, 0, '@', 3, 0 },
        { ">J", "een aanloop en hup", 49, 13, 'j', 3, 0 },
        { ">>>", "erop", 85, 15, '@', 3, 0 } } },
    { "W3", "Een hogere muur houdt je tegen", "000444", "      ", 0, {}, false, {
        { "", "twee meter hoog", 30, 0, '@', 3, 0 },
        { ">J", "net niet", 49, 13, 'j', 3, 0 },
        { ">>>>>", "je staat ervoor", 57, 0, '@', 3, 0 } } },
    { "W4", "Water kost een hart", "000~~~", "      ", 0, {}, false, {
        { "", "hier begin je", 30, 0, '@', 3, 0 },
        { ">>>", "op het randje", 61, 0, '@', 3, 0 },
        { "--", "plons, en terug", 30, 0, 'x', 2, 0 } } },
    { "W5", "Een krab knijpt", "000000", "  k   ", 0, {}, false, {
        { "", "hij loopt heen en weer", 30, 0, '@', 3, 0 },
        { "----------", "daar komt hij", 30, 0, '@', 3, 0 },
        { "--", "au, een hart kwijt", 28, 0, 'x', 2, 0 } } },
    { "W5", "Spring erop en hij is weg", "000000", "   k  ", 0, {}, false, {
        { "", "een krab verderop", 30, 0, '@', 3, 0 },
        { ">J>>", "erboven", 73, 16, 'j', 3, 0 },
        { ">>", "je stuitert door", 97, 15, 'j', 3, 0 } } },
    { "W6", "Van de glijbaan ga je hard", "88~~~~~~0000", "            ", 0, { 1, 8, 5, 2 }, false, {
        { "", "bovenaan", 10, 40, '@', 3, 0 },
        { ">>>>", "steeds sneller", 68, 26, 's', 3, 0 },
        { ">>>", "en je vliegt door", 133, 12, 'j', 3, 0 } } },
    { "W7", "Aan een liaan zwaai je over", "22~~~2222", "   L     ", 0, {}, false, {
        { "", "te ver om te springen", 10, 10, '@', 3, 0 },
        { ">>J>>", "gegrepen", 64, 20, 'h', 3, 0 },
        { ">>J>>>", "los, aan de overkant", 146, 10, '@', 3, 0 } } },
    { "W8", "Met genoeg mango's gaat de deur open", "00000000", "  m   F ", 1, {}, false, {
        { "", "je hebt er een nodig", 10, 0, '@', 3, 0 },
        { ">>>>", "hap", 53, 0, '@', 3, 1 },
        { ">>>>>", "klaar", 107, 0, 'w', 3, 1 } } },
    { "W9", "Anders blijft hij dicht", "00000000", "  m   F ", 2, {}, false, {
        { "", "nu heb je er twee nodig", 10, 0, '@', 3, 0 },
        { ">>>>", "een is te weinig", 53, 0, '@', 3, 1 },
        { ">>>>>>>>", "eerst nog zoeken", 109, 0, '@', 3, 1 } } },
};
constexpr int WALK_CARD_COUNT = int( sizeof( WALK_CARDS ) / sizeof( WALK_CARDS[0] ) );

} // namespace yuana3d_cards
