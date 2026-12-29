//
//  HEKTA - native PocketOS application and host file bridge
//
#pragma once

// Includes
#include "pocketos/app.h"
#include "model.h"

PocketOSApp pocket_os_hekta_app();

namespace hekta {
const Document& document();
bool import_document( const std::string& value );
std::string export_document();
bool take_open();
bool take_save();
void saved();
int stage();
int texture_resolution();
int selection();
float orbit_pitch();
float orbit_yaw();
} // namespace hekta
