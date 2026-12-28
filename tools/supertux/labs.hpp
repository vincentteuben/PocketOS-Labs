// PocketOS Labs adapter for SuperTux. GPL-3.0-or-later, like the engine.
#pragma once

struct SDL_Renderer;

namespace pocketlabs {

constexpr int WIDTH = 640;
constexpr int HEIGHT = 480;

/** CPU renderer that draws into the RGB565 framebuffer. */
SDL_Renderer* create_renderer();

/** Show the finished framebuffer on the page. */
void present();

/** True while the PocketOS launcher is open. */
bool paused();

/** True once, on the first frame after the launcher closed. */
bool resumed();

bool has_touch();

/** False when this frame must be skipped to leave the browser time for input. */
bool frame_begin();
void frame_end();

/** Tell the page that a settings or progress file was written. */
void saved();

} // namespace pocketlabs
