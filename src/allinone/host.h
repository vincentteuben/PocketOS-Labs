#pragma once

// Single Core browser ABI. Shared RGB565 display, file store, and PCM contract.
#include <stddef.h>
#include <stdint.h>

extern "C" {
int allinone_start( uint32_t low, uint32_t high );
void allinone_step( uint32_t now );
int allinone_width();
int allinone_height();
int allinone_booted();
uint32_t allinone_boot_count();
const char* allinone_euid();
const char* allinone_active();
int allinone_app_count();
const char* allinone_app_id( int index );
int allinone_launch( const char* id );
void allinone_home();
void allinone_pulse();
int allinone_pulse_open();
int allinone_theme_dark();
int allinone_tile_x( int app_index );
int allinone_tile_y( int app_index );
int allinone_tile_page( int app_index );
int allinone_tile_page_x( int page );
int allinone_tile_page_y();
const uint16_t* allinone_pixels();
uint32_t allinone_frames();
void allinone_touch( int x, int y, int down );
void allinone_finger( uint32_t id, int x, int y, int down );
void allinone_cancel();
void allinone_axes( float x, float y, float lx, float ly );
void allinone_press( int key );
void allinone_key( int code );
void allinone_hid( int code, int down );
void allinone_pad( int there, uint32_t buttons, int x, int y );
void allinone_gamepad( int there, uint32_t buttons, int lx, int ly, int rx, int ry, int lt, int rt );
uint32_t allinone_doom_mask();
uint32_t allinone_guest_mask();
int allinone_game_ready();
int allinone_hellyard_screen();
uint32_t allinone_hellyard_steps();
void allinone_nav( int code );
void allinone_keyboard( int available );
int allinone_editing();
int allinone_external_id();
int allinone_external_frame( int id, const uint16_t* pixels, int width, int height );
void allinone_external_status( int id, const char* message );
const int16_t* allinone_audio();
int allinone_audio_frames();
int allinone_audio_rate();
int allinone_volume();
int allinone_brightness();
int allinone_capture_enable( int enabled );
int allinone_capture_active();
int allinone_capture_feed( const int16_t* samples, size_t frames, uint32_t rate );
int allinone_file_count();
const char* allinone_file_path( int index );
const uint8_t* allinone_file_data( int index );
size_t allinone_file_size( int index );
uint32_t allinone_file_revision( int index );
int allinone_file_write( const char* path, const void* data, size_t size );
int allinone_hekta_take_open();
int allinone_hekta_take_save();
int allinone_hekta_import( const char* data, int bytes );
const char* allinone_hekta_export();
void allinone_hekta_saved();
int allinone_riddim_project_slot();
void allinone_koper_clear();
int allinone_koper_add( const char* name, const char* contents, size_t size );
void allinone_koper_publish();
int allinone_koper_request();
int allinone_koper_unsaved();
int allinone_koper_take_save();
const char* allinone_koper_save_name( int index );
const char* allinone_koper_save_data( int index );
int allinone_koper_save_size( int index );
void allinone_koper_finish_save( int saved, const char* message );
void allinone_koper_pinch( float factor, float x, float y );
void allinone_koper_pan( float dx, float dy );
}
