//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - project files
//
//  The only door to the outside. Each host supplies these functions: the
//  browser hands over files the user picked, Linux uses one folder. A Tab5
//  host can later read the SD card in the same way.
//

#pragma once

// Includes
#include <cstdint>
#include <string>
#include <vector>

namespace pocketos::koper {

// Names without a folder, such as "amplifier.kicad_sch".
std::vector<std::string> project_files();
bool read_project_file( const std::string& name, std::string& content );

// True when the host has a file with this name that it did not hand over, so a new
// one with that name could not be stored.
bool host_keeps( const std::string& name );

// Changes each time the user supplies new files.
uint32_t project_revision();

// Asks the host for its file picker. False when the host has none.
bool request_files();

// Work goes on although nobody touches the screen: asks for the next picture.
void keep_awake();

// Hands over changed files to store. The answer can come later.
struct ProjectFile {
    std::string name;
    std::string content;
};

void save_files( std::vector<ProjectFile> files );

// Saved and Failed are told once. (message) says where the files are, or why
// they were not saved.
enum class SaveState : uint8_t { Idle, Busy, Saved, Failed };
SaveState save_state( std::string& message );

// The schematic and the board that come with the app, by the end of the name.
std::string example_file( const std::string& name );

} // namespace pocketos::koper
