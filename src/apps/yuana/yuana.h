//
//  PocketOS Labs - YUANA - the app
//
//  Rules A1..A6 of doc/YUANA-CONTRACT.md.
//
//      Touch, Keyboard, Gamepad  ->  buttons  ->  Game  ->  View   -> screen
//                                                  |
//                                                  +--->  Sound  -> PCM16
//

#pragma once

// Includes
#include "game.h"
#include "pocketos/app.h"
#include "pocketos/contracts/Gamepad.h"
#include "pocketos/contracts/Keyboard.h"
#include "pocketos/contracts/Touch.h"

namespace yuana {

PocketOSApp descriptor();

// The target hands over what it has; null means "not there". Without Touch the
// app uses the one finger of the PocketOS INPUT service.
void connect( const Touch* touch, Keyboard* keyboard, const Gamepad* gamepad );

// Pauses a running game, for example when the window is no longer visible.
void pause();
// The host supplies the standard Touch Deck, so do not paint duplicate buttons.
void external_touch_deck( bool enabled );

// Is this place one of the round buttons or the field around them? Then the
// finger belongs to the game and not to the swipes of PocketOS.
bool is_control( int x, int y );

enum class Screen : uint8_t { Loading, Title, Map, Play, Paused, Won, Lost, Ending, WrongSize };

// For the target and the tests.
Screen screen();
const Game& game();
int level_number();
unsigned saved_flowers( int number );
bool saved_gold( int number );
bool open_level( int number );
bool finished( int number );
bool save_failed();

constexpr const char* SAVE_FILE = "apps/yuana.save";
constexpr size_t SAVE_BYTES = 17;

} // namespace yuana
