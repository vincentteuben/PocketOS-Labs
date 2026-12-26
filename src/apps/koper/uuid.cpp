//
//  PocketOS Labs - RIZZISTA - new identities for things in a file
//

// Includes
#include "uuid.h"

#include <random>

namespace pocketos::koper {

std::string new_uuid( const std::string& middle ) {
    // Static, because the dice are too large for the stack of a small device.
    static std::random_device seed;
    static std::mt19937 dice( seed() );
    constexpr char DIGITS[] = "0123456789abcdef";
    std::string id = "xxxxxxxx-xxxx" + middle + "yxxx-xxxxxxxxxxxx";
    for ( char& c : id ) c = c == 'x' ? DIGITS[dice() % 16] : c == 'y' ? DIGITS[8 + dice() % 4] : c;
    return id;
}

} // namespace pocketos::koper
