//
//  PocketOS Labs - YUANA 3D - the app
//
//  Rules A1..A6 of doc/YUANA3D-CONTRACT.md.
//
//      Touch, Keyboard, Gamepad  ->  presses  ->  Game  ->  View (FENIX) -> screen
//                                                  |
//                                                  +--->  Sound of YUANA -> PCM16
//

#pragma once

// Includes
#include "game.h"
#include "walk.h"
#include "pocketos/app.h"
#include "pocketos/contracts/Gamepad.h"
#include "pocketos/contracts/Keyboard.h"
#include "pocketos/contracts/Touch.h"

namespace yuana3d {

PocketOSApp descriptor();

// The target hands over what it has; null means "not there". Without Touch the
// app uses the one finger of the PocketOS INPUT service.
void connect( const Touch* touch, Keyboard* keyboard, const Gamepad* gamepad );

// Pauses a running game, for example when the window is no longer visible.
void pause();

// Is this place part of the game now? Then the finger does not work PocketOS itself.
bool is_control( int x, int y );

enum class Screen : uint8_t { Title, Play, Paused, Over, WrongSize, Choose, Walk, Ready };

constexpr int GAMES = LEVEL_COUNT + 1; // The run is the last level.

struct Record {
    uint32_t metres = 0, mangoes = 0, runs = 0;
    // The best of each free level; no seconds means not finished yet.
    // Of the run only the time counts; its mangoes are above.
    struct Best { uint8_t mangoes = 0; uint16_t seconds = 0; } levels[GAMES];
};

// For the target and the tests.
Screen screen();
Game& game();
Walk& walk();
float view_turned(), view_tilted(); // Of the camera in a level.
int level(); // Counts from 0.
bool roaming(); // In a free level, also while it is paused or over.
const Record& record();
bool save_failed();
int sounding_song(); // The number of the level whose song plays, or -1 for the band.

constexpr const char* SAVE_FILE = "apps/yuana3d.save";
constexpr size_t SAVE_BYTES = 16 + 3 * GAMES;
constexpr size_t OLD_SAVE_BYTES[]{ 16, 16 + 3 * 3 }; // Version 1 knew only the run, version 2 three levels.

} // namespace yuana3d
