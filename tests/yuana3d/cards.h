//
//  PocketOS Labs - YUANA 3D, the promises as pictures
//
//  Every card is a piece of the track and what it looks like after some steps,
//  written by hand. design.cpp draws them in src/apps/yuana3d/design.svg and
//  drawings_test.cpp plays them, so a drawing cannot promise what the game does
//  not do.
//
//  One letter across is 1500 mm, and she runs to the right. From the side the
//  upper row is the air, above 1000 mm. From above the rows are the three lanes,
//  and her left hand is up.
//
//  @ she runs   j in the air   d ducks   x hurt a moment ago   o the run is over
//  k crab   r rock   l log   n net   m mango
//
//  A move is ten steps: - nothing, L R J D a press in the first of them.
//

#pragma once

namespace yuana3d_cards {

struct Frame { const char* moves; const char* caption; int hearts, mangoes; const char* rows[3]; };
struct Card { const char* promise; const char* title; Frame frames[3]; };

constexpr Card CARDS[] = {
    { "R2", "Eén keer drukken is één baan", {
        { "", "ze rent in het midden", 3, 0, { "      ", "@     ", "      " } },
        { "R", "een keer naar rechts", 3, 0, { "      ", "      ", " @    " } },
        { "RR", "verder kan niet", 3, 0, { "      ", "      ", "   @  " } } } },
    { "R2", "Om een kei loop je heen", {
        { "", "een kei op je baan", 3, 0, { "      ", "@  r  ", "      " } },
        { "L", "opzij", 3, 0, { " @    ", "   r  ", "      " } },
        { "---R", "er voorbij en terug", 3, 0, { "      ", "   r @", "      " } } } },
    { "R3", "Over een krab spring je heen", {
        { "", "daar zit er een", 3, 0, { "      ", "@ k   " } },
        { "J-", "erboven", 3, 0, { "  j   ", "  k   " } },
        { "---", "en weer op het zand", 3, 0, { "      ", "  k  @" } } } },
    { "R3", "Over een boomstam ook", {
        { "", "hij ligt over alle banen", 3, 0, { "      ", "@ l   " } },
        { "J-", "erboven", 3, 0, { "  j   ", "  l   " } },
        { "---", "en verder", 3, 0, { "      ", "  l  @" } } } },
    { "R3", "Een kei is te hoog", {
        { "", "springen helpt niet", 3, 0, { "  r   ", "@ r   " } },
        { "J", "ze springt toch", 3, 0, { " jr   ", "  r   " } },
        { "--", "au, een hart kwijt", 2, 0, { "  rx  ", "  r   " } } } },
    { "R4", "Omlaag in de lucht is een duik", {
        { "", "ze rent", 3, 0, { "      ", "@     " } },
        { "J-", "hoog in de lucht", 3, 0, { "  j   ", "      " } },
        { "D", "meteen weer laag", 3, 0, { "      ", "   d  " } } } },
    { "R5", "Onder een net duik je door", {
        { "", "een net over alle banen", 3, 0, { "  n   ", "@     " } },
        { "D-", "ze past eronder", 3, 0, { "  n   ", "  d   " } },
        { "---", "en staat weer op", 3, 0, { "  n   ", "     @" } } } },
    { "R5", "Rechtop past ze er niet onder", {
        { "", "niet gedoken", 3, 0, { "  n   ", "@     " } },
        { "--", "au", 2, 0, { "  n   ", "  x   " } } } },
    { "R6", "Na een botsing ben je even veilig", {
        { "", "twee keien", 3, 0, { "  r r ", "@ r r " } },
        { "---", "de eerste kost een hart", 2, 0, { "  r r ", "  rxr " } },
        { "--", "de tweede niet", 2, 0, { "  r r ", "  r rx" } } } },
    { "R7", "Op een krab stuiter je", {
        { "", "een krab verderop", 3, 0, { "      ", "@   k " } },
        { "J--", "ze komt erop neer", 3, 0, { "   j  ", "    k " } },
        { "--", "de krab is weg", 3, 0, { "     j", "      " } } } },
    { "R8", "Elke mango telt één keer", {
        { "", "drie op een rij", 3, 0, { "      ", "@ mmm " } },
        { "--", "de eerste", 3, 1, { "      ", "  @mm " } },
        { "---", "alle drie", 3, 3, { "      ", "     @" } } } },
    { "R8", "De 25e mango geeft een hart", {
        { "", "je hebt er 24", 2, 24, { "      ", "@ m   " } },
        { "--", "hap, een hart erbij", 3, 25, { "      ", "  @   " } } } },
    { "R9", "Zonder hart is het voorbij", {
        { "", "nog één hart", 1, 0, { "  n   ", "@     " } },
        { "--", "au", 0, 0, { "  n   ", "  o   " } },
        { "RJ-", "drukken doet niets meer", 0, 0, { "  n   ", "  o   " } } } },
};
constexpr int CARD_COUNT = int( sizeof( CARDS ) / sizeof( CARDS[0] ) );

} // namespace yuana3d_cards
