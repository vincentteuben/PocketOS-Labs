//
//  PocketOS Labs - RIDDIM virtual device
//

#pragma once

// Includes
#include <cstddef>
#include <cstdint>

namespace riddim_host {
constexpr int WIDTH = 960, HEIGHT = 540;
constexpr size_t BLOCK = 256;

// Six bounded project slots and one staged sample path are exposed.
// These bounds also apply to files copied from and to the browser.
enum class FileSlot : unsigned { Project = 0, Sample = 1, Project2, Project3, Project4, Project5, Project6 };
constexpr size_t PROJECT_CAPACITY = 512 * 1024;
constexpr size_t SAMPLE_CAPACITY = 66048;
constexpr size_t CAPTURE_BLOCK = 4096;

bool start();
void step( uint32_t now );
void touch( int x, int y, bool down );
void cancel();
const uint16_t* pixels();
uint32_t frames();
const int16_t* pull();
bool ready();

bool write_file( FileSlot slot, const void* data, size_t size );
const uint8_t* file_data( FileSlot slot );
size_t file_size( FileSlot slot );
size_t file_capacity( FileSlot slot );
uint32_t file_revision( FileSlot slot );

// Browser permission and native callback attachment are separate. A native
// Record action must attach before the host accepts any captured samples.
void capture_enable( bool enabled );
bool capture_enabled();
bool capture_active();
uint32_t capture_frames();
bool capture_feed( const int16_t* samples, size_t frames, uint32_t rate );
} // namespace riddim_host
