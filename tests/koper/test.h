//
//  PocketOS Labs - RIZZISTA - tests
//
//  What the test files share.
//

#pragma once

// Includes
#include "../../src/apps/koper/erc.h"
#include "../../src/apps/koper/project.h"

#include <filesystem>
#include <string>
#include <vector>

void expect( bool good, const char* what, int line );

#define EXPECT( condition ) expect( ( condition ), #condition, __LINE__ )

// A small sheet with the resistor "T:R" in its library.
std::string sheet( const std::string& content, const std::string& version = "20230121" );

// Files for a Project, without the app.
void give( const std::vector<pocketos::koper::ProjectFile>& files );
std::string text_of( const pocketos::koper::Project& project, const std::string& name );
std::string replaced( std::string text, const std::string& from, const std::string& to );

// The electrical check, one circuit for each rule.
void test_electrical();

// Boards: reading, refusals, drawing, and what a finger means.
void test_board();

// Drawing: known circuits, refusals, all file versions, and drawing at random.
void test_drawing();

// Writes drawings made at random, each with the connections it should have, so
// that KiCad can judge them.
int write_drawings( const std::filesystem::path& out, int number );

// Every layer of a board as a picture and all pads as text, for kicad_board_test.py.
int write_board( const char* file, float x, float y, float scale, int width, int height, const std::filesystem::path& out );
int write_board_box( const char* file ); // Where its edge begins, and its size.

// Drawing on a board: tracks, vias, moving parts, and at random.
void test_board_edit();
int auto_board( const char* file, const char* project, float seconds, const std::filesystem::path& out, int variants ); // All its connections again, and in other ways.
int edit_board( const char* file, const char* project, unsigned seed, int steps, const std::filesystem::path& out );

// A board from a schematic: packages, a new board, and one that follows a change.
void test_make_board();
int make_board_of( const std::string& first, const std::filesystem::path& out ); // Of the files that are given.

int check_board( const char* file, const char* project ); // (project) can be null.
