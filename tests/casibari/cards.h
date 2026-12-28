//
//  PocketOS Labs - CASIBARI, the promises as pictures
//
//  Every card is a field and what it looks like after some ticks, written by
//  hand. design.cpp draws them in src/apps/casibari/design.svg and
//  casibari_test.cpp plays them, so a drawing cannot promise what the game
//  does not do. An exclamation mark is fire.
//

#pragma once

namespace casibari_cards {

struct Frame { const char* walk; const char* caption; const char* rows[5]; };
struct Card { const char* promise; const char* title; int needed; Frame frames[3]; };

constexpr Card CARDS[] = {
    { "1", "Groen eet je op", 1, {
        { "", "je loopt naar rechts", { "@..", "###" } },
        { "R", "een hap", { " @.", "###" } },
        { "R", "nog een hap", { "  @", "###" } } } },
    { "2", "Zonder steun valt een kei", 1, {
        { "", "niets eronder", { "O.@", " ..", " .." } },
        { "-", "hij wiebelt", { "O.@", " ..", " .." } },
        { "---", "en valt", { " .@", " ..", "O.." } } } },
    { "3", "Een kei rolt van een kei", 1, {
        { "", "een kei op een kei", { ".O @", ".O ." } },
        { "--", "hij rolt opzij", { ". O@", ".O ." } },
        { "----", "en valt ernaast", { ".  @", ".OO." } } } },
    { "4", "Een vallende kei is dodelijk", 1, {
        { "", "er zit lucht tussen", { ".O.", ". .", ".@." } },
        { "--", "hij komt eraan", { ". .", ".O.", ".@." } },
        { "-", "te laat", { ". .", "!!!", "!!!" } } } },
    { "4", "Een stille kei is veilig", 1, {
        { "", "hij rust op je hoofd", { ".O.", ".@." } },
        { "--------", "blijf je staan, dan gebeurt er niets", { ".O.", ".@." } } } },
    { "5", "Keien kun je duwen", 1, {
        { "", "loop ertegenaan", { "@O .", "####" } },
        { "R", "even leunen", { "@O .", "####" } },
        { "R", "hij schuift", { " @O.", "####" } } } },
    { "6", "Een knal is drie bij drie", 1, {
        { "", "het vat gaat vallen", { "#.b.#", "## X#", "##.##", "@...." } },
        { "---", "boem", { "#!!!#", "#!!X#", "#!!!#", "@...." } },
        { "----", "alleen de poort staat nog", { "#   #", "#  X#", "#   #", "@...." } } } },
    { "7", "Kruit steekt kruit aan", 1, {
        { "", "een vat boven een gat", { "b....", " bb.@" } },
        { "---", "het eerste landt", { "!!...", "!bb.@" } },
        { "----------", "en neemt de rest mee", { "    .", "    @" } } } },
    { "8", "Krabben volgen de wand", 1, {
        { "", "de krab begint hier", { "c  #@", "   #." } },
        { "----", "en loopt langs de kant", { "  c#@", "   #." } } } },
    { "9", "Een dwaallicht wordt goud", 9, {
        { "", "een kei boven een licht", { ".O...", ". ...", ". ...", ".w..@" } },
        { "---", "raak", { ". ...", "!!!..", "!!!..", "!!!.@" } },
        { "----", "negen klompjes", { ". ...", "***..", "***..", "***.@" } } } },
    { "10", "Een pijl laat je een kant op", 1, {
        { "", "twee pijlpoorten", { "@>.<.", "#####" } },
        { "R-", "met de pijl mee: erdoor", { " >@<.", "#####" } },
        { "RR", "tegen de pijl in: niet", { " >@<.", "#####" } } } },
    { "11", "Dynamiet geeft je zestien tikken", 1, {
        { "", "pak het op", { "@d.....", "#######" } },
        { "RBRRRR", "leg het neer en ren", { " B   @.", "#######" } },
        { "-----------", "boem", { "!!!  @.", "!!!####" } } } },
    { "15", "Een kompassteen draait het vallen om", 1, {
        { "", "de pijl wijst omhoog", { "  ..", "  ..", "O...", "@8.." } },
        { "R-", "pak hem", { "  ..", "O ..", " ...", " @.." } },
        { "-", "de kei valt omhoog", { "O ..", "  ..", " ...", " @.." } } } },
    { "15", "Ook opzij", 1, {
        { "", "de pijl wijst naar links", { ".  O", "@4.." } },
        { "R-", "de kei rolt weg", { ". O ", " @.." } },
        { "-", "tot het groen", { ".O  ", " @.." } } } },
    { "16", "Duwen kan alleen dwars", 1, {
        { "", "de pijl wijst links", { "@4.", "O..", " .." } },
        { "RLD", "leun omlaag", { "@ .", "O..", " .." } },
        { "D", "hij schuift omlaag", { "  .", "@..", "O.." } } } },
    { "17", "Met zware laarzen val je zelf", 1, {
        { "", "laarzen boven een gat", { "@g.", ".  ", ".  " } },
        { "R-", "je valt", { "  .", ".@ ", ".  " } },
        { "-", "en landt heel", { "  .", ".  ", ".@ " } } } },
    { "18", "Klimmen doe je door te eten", 1, {
        { "", "zwaar, met groen erboven", { ". .", ". .", "g@." } },
        { "LUU", "happend omhoog", { "@ .", "  .", "  ." } },
        { "--", "en weer naar beneden", { "  .", "  .", "@ ." } } } },
    { "19", "Een sleutel opent een slot", 1, {
        { "", "sleutel en slot", { "@kD*", "####" } },
        { "R", "sleutel gepakt", { " @D*", "####" } },
        { "RR", "slot open", { "   @", "####" } } } },
    { "12", "De poort opent bij genoeg goud", 1, {
        { "", "de poort is dicht", { "@*X", "###" } },
        { "R", "genoeg goud: open", { " @E", "###" } },
        { "R", "gehaald", { "  @", "###" } } } },
};

constexpr int CARD_COUNT = int( sizeof( CARDS ) / sizeof( CARDS[0] ) );

} // namespace casibari_cards
