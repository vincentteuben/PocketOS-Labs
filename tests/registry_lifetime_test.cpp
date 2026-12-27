// PocketOS Labs - fixed snapshot regression (no compiler/host dependencies)
#include "../src/runtime/registry_lifetime.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main() {
    using rod::RegistryPreferences;
    const RegistryPreferences saved{ 1, 45, 0 };
    uint8_t bytes[RegistryPreferences::Bytes]{};
    saved.encode( bytes );
    RegistryPreferences loaded;
    assert( RegistryPreferences::decode( bytes, sizeof( bytes ), loaded ) );
    assert( loaded.theme == 1 && loaded.fps == 45 && loaded.animations == 0 );
    for ( unsigned i = 0; i < sizeof( bytes ); ++i ) {
        for ( unsigned bit = 0; bit < 8; ++bit ) {
            bytes[i] ^= uint8_t( 1u << bit );
            assert( !RegistryPreferences::decode( bytes, sizeof( bytes ), loaded ) );
            assert( loaded.theme == 1 && loaded.fps == 45 && loaded.animations == 0 );
            bytes[i] ^= uint8_t( 1u << bit );
        }
        assert( !RegistryPreferences::decode( bytes, i, loaded ) );
    }
    for ( const auto v : { RegistryPreferences{ 2, 45, 0 }, RegistryPreferences{ 1, 9, 0 },
             RegistryPreferences{ 1, 61, 0 }, RegistryPreferences{ 1, 45, 2 } } ) {
        v.encode( bytes );
        assert( !RegistryPreferences::decode( bytes, sizeof( bytes ), loaded ) );
    }
    puts( "PASS Registry snapshot: typed bounds, 96 single-bit corruptions, every truncation, no partial restore" );
}
