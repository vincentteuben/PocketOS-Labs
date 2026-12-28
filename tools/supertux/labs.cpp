// PocketOS Labs adapter for SuperTux. GPL-3.0-or-later, like the engine.
#include "labs.hpp"

#include <SDL.h>
#include <emscripten.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>

#include "object/player.hpp"
#include "supertux/game_session.hpp"
#include "supertux/globals.hpp"
#include "supertux/level.hpp"
#include "supertux/sector.hpp"
#include "worldmap/worldmap.hpp"

namespace {

std::array<uint16_t, pocketlabs::WIDTH * pocketlabs::HEIGHT> framebuffer{};
unsigned frames = 0;
bool is_paused = false;
bool was_resumed = false;
double frame_started = 0;
double frame_ended = 0;
double owed = 0;

} // namespace

EM_JS(void, labs_show, (const uint16_t* pixels, int width, int height), {
  if (!Module.labsScreen) {
    // Every RGB565 value has one ready-made RGBA value.
    const colours = new Uint32Array(65536);
    for (let i = 0; i < 65536; i++) {
      const r = Math.round((i >> 11) * 255 / 31);
      const g = Math.round((i >> 5 & 63) * 255 / 63);
      const b = Math.round((i & 31) * 255 / 31);
      colours[i] = (255 << 24 | b << 16 | g << 8 | r) >>> 0;
    }
    const context = Module.canvas.getContext('2d', {alpha: false});
    const image = context.createImageData(width, height);
    Module.labsScreen = {context, image, colours, out: new Uint32Array(image.data.buffer)};
  }
  const {context, image, colours, out} = Module.labsScreen;
  const start = pixels >>> 1;
  for (let i = 0; i < out.length; i++) out[i] = colours[HEAPU16[start + i]];
  context.putImageData(image, 0, 0);
});

EM_JS(void, labs_sound, (int on), {
  const audio = AL.currentCtx && AL.currentCtx.audioCtx;
  if (!audio) return;
  const change = on ? audio.resume() : audio.suspend();
  if (change) change.catch(() => {});
});

EM_JS(const char*, labs_sound_state, (), {
  const audio = AL.currentCtx && AL.currentCtx.audioCtx;
  return stringToNewUTF8(audio ? audio.state : 'none');
});

namespace pocketlabs {

SDL_Renderer* create_renderer()
{
  static SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormatFrom(
    framebuffer.data(), WIDTH, HEIGHT, 16, WIDTH * 2, SDL_PIXELFORMAT_RGB565);
  return surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
}

void present()
{
  ++frames;
  labs_show(framebuffer.data(), WIDTH, HEIGHT);
}

bool paused()
{
  return is_paused;
}

bool resumed()
{
  const bool result = was_resumed;
  was_resumed = false;
  return result;
}

bool has_touch()
{
  return EM_ASM_INT({ return navigator.maxTouchPoints > 0; }) != 0;
}

bool frame_begin()
{
  // On a slow device drawing can fill all the time, and then the browser
  // hands over touches many seconds late. Keep a sixth of the time free.
  constexpr double LONGEST_DEBT = 60;
  constexpr double SKIP_AT = 12;
  frame_started = emscripten_get_now();
  const double left = owed - 5 * (frame_started - frame_ended);
  if (left > SKIP_AT)
    return false;
  owed = std::clamp(left, 0.0, LONGEST_DEBT);
  return true;
}

void frame_end()
{
  frame_ended = emscripten_get_now();
  owed += frame_ended - frame_started;
}

void saved()
{
  // The file closes when the caller returns; read it after that.
  EM_ASM({ setTimeout(() => Module.labsSaved && Module.labsSaved(), 0); });
}

} // namespace pocketlabs

extern "C" {

EMSCRIPTEN_KEEPALIVE void labs_pause(int pause)
{
  was_resumed = is_paused && !pause;
  is_paused = pause != 0;
  labs_sound(!pause);
}

/** Read-only state for the browser acceptance test. */
EMSCRIPTEN_KEEPALIVE const char* labs_state()
{
  static std::string text;
  char* sound = const_cast<char*>(labs_sound_state());
  std::ostringstream out;
  out << "{\"frames\":" << frames
      << ",\"time\":" << g_game_time
      << ",\"sound\":\"" << sound << "\"";
  free(sound);
  auto* map = worldmap::WorldMap::current();
  auto* session = GameSession::current();
  if (map)
    out << ",\"map\":{\"solved\":" << map->solved_level_count()
        << ",\"levels\":" << map->level_count()
        << ",\"x\":" << map->get_tux_pos().x << ",\"y\":" << map->get_tux_pos().y << "}";
  if (session && Sector::current())
  {
    const Player& tux = Sector::current()->get_player();
    out << ",\"level\":\"" << session->get_current_level().m_filename << "\""
        << ",\"active\":" << (session->is_active() ? "true" : "false")
        << ",\"x\":" << tux.get_pos().x << ",\"y\":" << tux.get_pos().y
        << ",\"ground\":" << (tux.on_ground() ? "true" : "false")
        << ",\"dead\":" << (tux.is_dead() ? "true" : "false");
  }
  out << "}";
  text = out.str();
  return text.c_str();
}

/** Finish the current level the way the goal does. Only the test calls this. */
EMSCRIPTEN_KEEPALIVE void labs_finish_level()
{
  if (GameSession::current())
    GameSession::current()->finish(true);
}

}
