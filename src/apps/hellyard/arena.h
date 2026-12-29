//
//  PocketOS Labs - HELLYARD - the five fields
//
//  Rules A of doc/HELLYARD-CONTRACT.md. Only one half is written down; the other
//  half is the same, turned half around, so that nobody has the better side.
//

#pragma once

// Includes
#include "rules.h"

namespace hellyard {

constexpr int ARENA_HALF = 22000;

// The numbers go over the connection: a new one comes at the end.
enum FieldName { Refinery, GoldMill, DryDock, DeadHotel, OldTown, FIELDS };
constexpr const char* FIELD_NAMES[FIELDS]{ "HELLYARD", "GOLD MILL", "DRY DOCK", "DEAD HOTEL", "OLD TOWN" };
constexpr const char* FIELD_STORIES[FIELDS]{ "The old refinery. Everything burns.", "The gold is gone. The bodies are not.", "One ship. No way out.", "Check out is never.", "Lovely houses. Terrible neighbours." };

const Arena& field( int number ); // One that does not exist is the refinery.
inline const Arena& refinery() { return field( Refinery ); }
// The lowest floor at a place, in millimetres: the pool of the DEAD HOTEL is empty.
inline int ground_under( const Arena& arena, int x, int z ) { return arena.field == DeadHotel && x > -6800 && x < 6800 && z > -3800 && z < 3800 ? -1500 : 0; }

} // namespace hellyard
