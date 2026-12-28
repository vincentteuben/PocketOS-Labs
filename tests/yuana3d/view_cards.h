//
//  PocketOS Labs - YUANA 3D, the promises of the camera as pictures
//
//  Written by hand before the camera could be steered. design.cpp draws them
//  and view_test.cpp plays them on a wide and empty beach.
//
//  A move is ten steps: q e turn to the left or the right, r f look from higher
//  or lower, ^ she walks away from where the level begins, - nothing.
//
//  From above the angle is where the camera looks: 0 is away, 90 to the right.
//  From aside it is how far the camera looks down. The game may differ by at
//  most eight degrees.
//

#pragma once

namespace yuana3d_cards {

struct ViewFrame { const char* moves; const char* caption; int angle; };
struct ViewCard { const char* promise; const char* title; bool above; ViewFrame frames[3]; };

constexpr ViewCard VIEW_CARDS[] = {
    { "V1", "Je draait de camera zelf", true, {
        { "", "achter haar", 0 }, { "eeee", "naar rechts", 103 }, { "qqqqqqqqqq", "helemaal rond", -155 } } },
    { "V1", "Ook van boven, tot een grens", false, {
        { "", "gewoon", 14 }, { "rrr", "van hoger", 48 }, { "rrrrrrrr", "hoger gaat niet", 63 } } },
    { "V2", "Hij blijft even staan, dan volgt hij weer", true, {
        { "ee", "jij draait", 52 }, { "^^^^^^^^^^", "twee tellen blijft dat zo", 52 }, { "^^^^^^^^^^^^", "daarna weer achter haar", 11 } } },
};
constexpr int VIEW_CARD_COUNT = int( sizeof( VIEW_CARDS ) / sizeof( VIEW_CARDS[0] ) );

} // namespace yuana3d_cards
