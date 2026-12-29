#pragma once
#include "pocketos/app.h"
#include "physics.h"
namespace gravitom {
constexpr char SAVE_PATH[]="/gravitom.score";
PocketOSApp descriptor();
const Robot& robot();
int mode();
float arena_animation_phase();
float camera();
float result_camera();
float camera_focus_error();
float overview_yaw();
float overview_tilt();
int aim_phase();
int selected_target();
float direction_yaw();
float direction_pitch();
int launch_force();
int high_score();
bool is_replay();
int replay_score();
unsigned record_celebrations();
}
