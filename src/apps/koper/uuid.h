//
//  PocketOS Labs - RIZZISTA - new identities for things in a file
//

#pragma once

// Includes
#include <string>

namespace pocketos::koper {

// (middle) tells who made it: a person, or Auto with BY_AUTO of board.h.
std::string new_uuid( const std::string& middle = "-4xxx-" );

} // namespace pocketos::koper
