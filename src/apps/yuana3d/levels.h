//
//  PocketOS Labs - YUANA 3D - the free levels
//
//  Two maps on top of each other; the first row is the far side.
//  The ground: ~ water, 0-9 and a-f the height in steps of 500 mm.
//  The things: Y start, F lighthouse, C parasol, m mango, k crab, L liana,
//  p palm, c cactus, d divi-divi, r rock, b bush, h house.
//

#pragma once

namespace yuana3d {

constexpr int CELL = 2000, HEIGHT = 500;

// A bend of the slide: a cell and a height.
struct Bend { int column, row, height; };

struct Level {
    const char* name;
    const char* hint;
    int columns, rows, needed, look; // The colours of one of the places of the run.
    int turn; // Where she looks at the start, in eighths of a circle to the right.
    const char* ground[18];
    const char* things[18];
    Bend slide[8];
    int bends;
    // Mangoes over the slide, in tenths of its length.
    int slide_mangoes;
};

constexpr Level LEVELS[] = {
    { "Het strand", "Zoek mango's en ga naar de vuurtoren", 24, 14, 9, 0, 1, {
        "~~~~~~~~~~~~~~~~~~~~~~~~",
        "~~~0000000~~~~~~~00000~~",
        "~~000000000~~~~~0000000~",
        "~00001111000~~~00000000~",
        "~00011221100~~~00000000~",
        "~00012332100~~~00333300~",
        "~00012332100~0~00333300~",
        "~00011221100~~~00000000~",
        "~00001111000~~~~000000~~",
        "~0000000000000000000~~~~",
        "~00000000000000000000~~~",
        "~~000000000~~00000000~~~",
        "~~~0000000~~~~~00000~~~~",
        "~~~~~~~~~~~~~~~~~~~~~~~~" }, {
        "                        ",
        "    b   p               ",
        "   m    m        p F p  ",
        "  p                     ",
        "                  m     ",
        "      m            m b  ",
        "       m     m   m      ",
        "  b                     ",
        "           C     k      ",
        "  p    k      m   b     ",
        "    m      m     m      ",
        "    Y   p        p      ",
        "     b                  ",
        "                        " }, {}, 0, 0 },
    { "De glijbaan", "Klim naar boven en glij naar de overkant", 29, 16, 10, 1, 0, {
        "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~",
        "~~eeeeee~~~~~~~~~~~~~~~~~~~~~",
        "~0eeeeee0~~~~~~~~~~~~~~~~~~~~",
        "~0cccccc00~~~~~~~~~~~~~~~~~~~",
        "~0cccccc000~~~~~~~~~~~~~~~~~~",
        "~099999900000~~~~~~~~~~~~~~~~",
        "~0999999000000~~~~~~~~~~~~~~~",
        "~06666660000000~~~~~~~~~~~~~~",
        "~06666660000000~~~~~~~~~~~~~~",
        "~03333330000000~~~~~~~~~000~~",
        "~033333300000000~~~~~~~00000~",
        "~000000000000000~~~~~~000000~",
        "~000000000000000~~~~~~000000~",
        "~00000000000000~~~~~~~000000~",
        "~~000000000000~0~0~0~000000~~",
        "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~" }, {
        "                             ",
        "   m  d                      ",
        "                             ",
        "   m  m                      ",
        "  c                          ",
        "      m                      ",
        "   m    b                    ",
        "      m     c                ",
        "    k     m                  ",
        "   m                      d  ",
        "            k                ",
        "  c   m   C             F    ",
        "    Y                        ",
        "            d            m   ",
        "        m        m     c     ",
        "                             " },
        { { 7, 1, 14 }, { 12, 1, 11 }, { 16, 4, 9 }, { 12, 8, 6 }, { 15, 11, 3 }, { 19, 11, 2 } }, 6, 5 },
    { "De lianen", "Spring naar een liaan, zwaai en laat los", 31, 16, 9, 2, 2, {
        "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~",
        "~~~~~~~~~22222~~~~~~~~~~~~~~~~~",
        "~~~~~~~~~22222~~~~~~~~~~~~~~~~~",
        "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~",
        "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~",
        "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~",
        "~~222~~~~22222~~~2222~~~~~~222~",
        "~22222~~~22222~~~2222~~~~~~222~",
        "~22222~~~22222~~~2222~~~~~~222~",
        "~22222~~~22222~~~2222~~~~~~222~",
        "~22222~~~22222~~~2222~~~~~~222~",
        "~22222~~~22222~~~2222~~~~~~222~",
        "~~222~~~~~222~~~~2222~~~~~~222~",
        "~~~~~~~~~~~0~~~~~~~~~~~~~~~~~~~",
        "~~~~~~~~~~000~~~~~~~~~~~~~~~~~~",
        "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~" }, {
        "                               ",
        "         m p m                 ",
        "           m                   ",
        "                               ",
        "           L                   ",
        "                               ",
        "  p       b       p         p  ",
        "    m                          ",
        "  Y      m       C m           ",
        "       L       L      L  L  F  ",
        "  m          m                 ",
        "   b     p k      k         m  ",
        "           m      m            ",
        "                               ",
        "           m                   ",
        "                               " }, {}, 0, 0 },
};
constexpr int LEVEL_COUNT = int( sizeof( LEVELS ) / sizeof( LEVELS[0] ) );

} // namespace yuana3d
