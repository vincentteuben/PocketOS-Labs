//
//  PocketOS Labs - virtual Radio target
//  The upstream radio.h byte contract is unchanged.
//
#include "radio.h"

extern "C" {
__attribute__( ( import_module( "rod_host" ), import_name( "radio_tx" ) ) ) int host_radio_tx( uint32_t );
__attribute__( ( import_module( "rod_host" ), import_name( "radio_rx" ) ) ) int host_radio_rx();
}

bool radio_tx( uint8_t byte ) {
    return host_radio_tx( byte ) == 1;
}

bool radio_rx( uint8_t& byte ) {
    const int value = host_radio_rx();
    if ( value < 0 || value > 255 ) return false;
    byte = uint8_t( value );
    return true;
}
