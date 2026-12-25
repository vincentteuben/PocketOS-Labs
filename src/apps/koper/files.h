//
//  #   #  ###  ####  ##### ####
//  #  #  #   # #   # #     #   #
//  ###   #   # ####  ####  ####
//  #  #  #   # #     #     #  #
//  #   #  ###  #     ##### #   #
//
//  PocketOS Labs - Koper - project files
//
//  The only door to the outside. Each host supplies these functions: the
//  browser hands over files the user picked, Linux reads one folder. A Tab5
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

// Changes each time the user supplies new files.
uint32_t project_revision();

// Asks the host for its file picker. False when the host has none.
bool request_files();

// The schematic that comes with the app.
std::string example_file();

} // namespace pocketos::koper
