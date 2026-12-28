#pragma once
#include "pocketos/app.h"
#include "physics.h"
namespace gravitom {
constexpr char SAVE_PATH[]="/gravitom.score";
PocketOSApp descriptor();
const Robot& robot();
int mode();
float camera();
float direction_yaw();
float direction_pitch();
int high_score();
}
