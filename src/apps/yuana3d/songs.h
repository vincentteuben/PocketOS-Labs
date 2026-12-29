//
//  PocketOS Labs - YUANA 3D - the songs of the levels
//
//  Songs for the drums and synths of RIDDIM, written as text: our own notes, no
//  recordings. The rules are M1 to M6 of doc/YUANA3D-CONTRACT.md.
//

#pragma once

// Includes
#include "../riddim_live/v2/song_store.h"
#include <cstdint>

namespace yuana3d {

constexpr int SONGS = 4; // The three free levels, then the run.
constexpr int SONG_PARTS = 6; // Of four bars each.

// One character is a sixteenth. Drums: o soft, x normal, X loud. Bass and pluck:
// 1 3 5 8 are notes of the chord. A dash holds the note. Shorter lines repeat.
struct Part {
    const char* name;
    const char* chords; // One for each bar.
    const char *kick, *snare, *hat, *shaker, *low, *high;
    const char *bass, *stab, *pluck;
    const char* lead[4]; // "e5:2 r" is an E of two sixteenths and a rest of one.
    bool fill; // The snare leads to the next part.
};

struct SongText {
    const char* title;
    int beats; // Per minute.
    int swing; // How much later each second sixteenth comes, in 1/24.
    const char* key; // Every note that the song may use.
    Part parts[SONG_PARTS];
    const char* order; // A number for each part, 0..5.
};

extern const SongText SONG_TEXTS[SONGS];

// Writes the song in an empty store. False when the text is wrong.
bool write_song( int number, riddim::v2::SongStore& out );

// 0..11, or -1. Goes past the letters it reads.
int read_note( const char*& text );

} // namespace yuana3d
