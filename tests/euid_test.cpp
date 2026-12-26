#include "../src/runtime/euid.h"
#include <cassert>
#if defined(__linux__)
#include "../src/runtime/linux_euid.h"
#endif
#include <cstring>

int main() {
    static_assert( !rod::valid_euid( 0 ) );
    static_assert( !rod::valid_euid( UINT64_MAX ) );
    static_assert( rod::valid_euid( 1 ) );
    static_assert( rod::euid_from_words( 0x76543210, 0xfedcba98 ) == 0xfedcba9876543210ULL );
    char text[24]{};
    rod::format_euid( 1, text );
    assert( !std::strcmp( text, "00:00:00:00:00:00:00:01" ) );
    rod::format_euid( 0x1337f74a49af754dULL, text );
    assert( !std::strcmp( text, "13:37:F7:4A:49:AF:75:4D" ) );
#if defined(__linux__)
    std::set<uint64_t> ids;
    for ( unsigned i = 0; i < 128; ++i ) {
        const auto id = rod::allocate_linux_euid();
        assert( rod::valid_euid( id ) && ids.insert( id ).second );
    }
#endif
    rod::format_euid( 0xfedcba9876543210ULL, text );
    assert( !std::strcmp( text, "FE:DC:BA:98:76:54:32:10" ) );
}
