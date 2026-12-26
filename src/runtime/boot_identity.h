//
//  PocketOS Labs - producer-owned boot identity in the frozen Core registry
//
#pragma once

#include "pocketos/internal.h"
#include "euid.h"

namespace rod {

inline bool publish_boot_identity( PocketOS& os, uint64_t euid, bool neith_ready = false ) {
    if ( !valid_euid( euid ) || !os.state_ ) return false;

    char text[24]{};
    format_euid( euid, text );
    auto& registry = os.state_->service_registry;
    const auto now = os.clock_millis();

    if ( !registry.set( "/IDENTITY/euid", PocketOSValue::string( text ), now ) ) return false;
    return !neith_ready || registry.set( "/NEITH/address", PocketOSValue::string( text ), now );
}

} // namespace rod
