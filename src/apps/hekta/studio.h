// HEKTA Studio - native PocketGUI workspace and file bridge.
#pragma once
#include "cad.h"
#include "pocketos/app.h"

namespace hekta::studio {
bool viewing_falcon();
void falcon_zoom(float ratio);
bool active();
void activate(bool enabled);
void update(PocketOSAppContext& c);
bool event(PocketOSAppContext& c,const PocketOSEvent& e);
const cad::Doc& document();
bool import_document(const std::string& data);
std::string export_document();
bool take_open();
bool take_save();
void saved();
int mode();
int selected();
size_t triangles();
int texture_size();
}
