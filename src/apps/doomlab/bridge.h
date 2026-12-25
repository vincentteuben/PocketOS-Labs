//
//  PocketOS Labs - engine bridge
//

#pragma once

// Includes
#include <array>
#include <cstddef>
#include <cstdint>
#include <sys/types.h>

namespace pocketos::labs {

constexpr int WIDTH = 320;
constexpr int HEIGHT = 200;
constexpr size_t PIXELS = WIDTH * HEIGHT;
constexpr int WORKER_FD = 198;

using Frame = std::array<uint16_t, PIXELS>;

enum Key : uint16_t {
    Up = 1u << 0, Down = 1u << 1, Left = 1u << 2, Right = 1u << 3,
    Fire = 1u << 4, Use = 1u << 5, Enter = 1u << 6, Menu = 1u << 7
};

constexpr uint16_t KEY_MASK = 0xff;

struct Rect {
    int x, y, w, h;

    bool contains( int px, int py ) const {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
};

struct Layout {
    Rect screen;
    std::array<Rect, 8> buttons;
};

Layout layout( int width, int height );
uint16_t hit_test( const Layout& geometry, int x, int y );
uint16_t rgb565( uint32_t argb );
bool render( const Frame& frame, uint16_t* output, int width, int height );

class Session {
public:
    Session() = default;
    ~Session();

    Session( const Session& ) = delete;
    Session& operator=( const Session& ) = delete;

    bool start( const char* engine, const char* wad );
    void stop();
    bool poll();
    bool input( uint16_t keys );

    bool running() const { return pid_ > 0; }
    bool has_frame() const { return has_frame_; }
    const Frame& frame() const { return frame_; }
    const char* status() const { return status_; }

private:
    void close_socket();
    void reap();

    int fd_ = -1;
    pid_t pid_ = -1;
    Frame frame_{};
    Frame scratch_{};
    bool has_frame_ = false;
    bool stopping_ = false;
    uint16_t last_keys_ = 0xffff;
    const char* status_ = "Select an engine and game data";
};

} // namespace pocketos::labs
