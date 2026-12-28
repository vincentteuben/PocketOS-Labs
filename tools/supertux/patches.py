"""Checked changes to the pinned SuperTux engine.

Every replacement must match exactly once. When upstream differs, the build
stops instead of producing a game that was changed by accident.
"""


def replace(text, old, new):
    if text.count(old) != 1:
        raise RuntimeError(f"Upstream patch no longer matches: {old[:80]}")
    return text.replace(old, new)


def cut(text, start, end, new=""):
    """Replace everything from start up to (not including) end."""
    if text.count(start) != 1:
        raise RuntimeError(f"Upstream patch no longer matches: {start[:80]}")
    first = text.index(start)
    last = text.index(end, first)
    return text[:first] + new + text[last:]


def screen_manager(text):
    text = replace(text, '#include "supertux/screen_manager.hpp"',
                   '#include "supertux/screen_manager.hpp"\n#include "labs.hpp"')
    # HOME: no game step, no drawing and no time jump afterwards.
    text = replace(text, "void ScreenManager::loop_iter()\n{\n", """void ScreenManager::loop_iter()
{
  if (pocketlabs::paused()) return;
  if (pocketlabs::resumed()) { last_ticks = SDL_GetTicks(); elapsed_ticks = 0; }

""")
    # A browser may not sleep inside a frame; the next frame comes by itself.
    text = replace(text, "    SDL_Delay(ms_per_step - elapsed_ticks);\n", "")
    text = cut(text, "#ifdef EMSCRIPTEN\n  EM_ASM({\n    supertux2_syncfs();", "}\n\n#ifdef __EMSCRIPTEN__\nstatic void g_loop_iter")
    text = replace(text, "  screen_manager->loop_iter();\n", """  if (!pocketlabs::frame_begin()) return;
  screen_manager->loop_iter();
  pocketlabs::frame_end();
""")
    # Return to the browser normally: a simulated endless loop unwinds the
    # stack with an exception, which the engine's catch-all would swallow.
    return replace(text, "emscripten_set_main_loop(g_loop_iter, -1, 1);",
                   "emscripten_set_main_loop(g_loop_iter, 0, 0);")


def main(text):
    text = cut(text, "#ifdef EMSCRIPTEN\n  EM_ASM({\n    FS.mount(IDBFS", "  if (!PHYSFS_setWriteDir")
    # The data is one ZIP; PhysicsFS reads it directly.
    text = replace(text, "  if (!PHYSFS_mount(BUILD_CONFIG_DATA_DIR, nullptr, 1))",
                   '  if (!PHYSFS_mount("/supertux.zip", nullptr, 1))')
    # A level named at start-up is a path inside that ZIP.
    text = replace(text, "const std::string filename = FileSystem::basename(start_level);",
                   "const std::string filename = start_level;")
    text = replace(text, "      PHYSFS_mount(dir.c_str(), nullptr, true);\n", "")
    # The game keeps running after run() returns, so its texts must stay.
    return replace(text, "  g_dictionary_manager.reset();\n\n  return result;", "  return result;")


def video_system(text):
    text = replace(text, '#include "video/sdl/sdl_video_system.hpp"',
                   '#include "video/sdl/sdl_video_system.hpp"\n#include "labs.hpp"')
    return replace(text, "SDL_CreateRenderer(m_sdl_window.get(), -1, 0)", "pocketlabs::create_renderer()")


def screen_renderer(text):
    text = replace(text, '#include "video/sdl/sdl_screen_renderer.hpp"',
                   '#include "video/sdl/sdl_screen_renderer.hpp"\n#include "labs.hpp"')
    return replace(text, "  SDL_RenderPresent(m_renderer);", "  SDL_RenderPresent(m_renderer);\n  pocketlabs::present();")


def base_video(text):
    # The page scales the fixed framebuffer.
    return replace(text, "  flags |= SDL_WINDOW_RESIZABLE;\n", "")


def config(text):
    text = replace(text, '#include "supertux/gameconfig.hpp"', '#include "supertux/gameconfig.hpp"\n#include "labs.hpp"')
    text = replace(text, "window_size(1280, 800)", "window_size(pocketlabs::WIDTH, pocketlabs::HEIGHT)")
    text = replace(text, "window_resizable(true)", "window_resizable(false)")
    text = replace(text, "mobile_controls(true)", "mobile_controls(pocketlabs::has_touch())")
    text = cut(text, "#ifdef __EMSCRIPTEN__\n  EM_ASM({\n    supertux_loadFiles();", '  auto doc = ReaderDocument::from_file("config");')
    return replace(text, '  writer.end_list("supertux-config");\n', '  writer.end_list("supertux-config");\n  pocketlabs::saved();\n')


def savegame(text):
    text = replace(text, '#include "supertux/savegame.hpp"', '#include "supertux/savegame.hpp"\n#include "labs.hpp"')
    return replace(text, '  writer.end_list("supertux-savegame");\n', '  writer.end_list("supertux-savegame");\n  pocketlabs::saved();\n')


def main_menu(text):
    # Only offer what is in the box: no add-on server, editor or donations page.
    text = cut(text, "  // TODO: Manage to build OpenSSL", '  add_submenu(_("Options")')
    text = replace(text, '  add_entry(MNID_LEVELEDITOR, _("Level Editor"));\n', "")
    text = replace(text, '  add_entry(MNID_DONATE, _("Donate"));\n', "")
    text = replace(text, "      // World selection menu\n      MenuManager::instance().push_menu(MenuStorage::WORLDSET_MENU);\n",
                   '      GameManager::current()->start_worldmap(*World::from_directory("levels/world1"));\n')
    return text


def options_menu(text):
    text = cut(text, '    add_submenu(_("Language Packs")', '    add_submenu(_("Select Profile")')
    return cut(text, '  add_submenu(_("Integrations and presence")', "  add_hl();\n  add_back")


ENGINE = {
    "src/supertux/screen_manager.cpp": screen_manager,
    "src/supertux/main.cpp": main,
    "src/video/sdl/sdl_video_system.cpp": video_system,
    "src/video/sdl/sdl_screen_renderer.cpp": screen_renderer,
    "src/video/sdlbase_video_system.cpp": base_video,
    "src/supertux/gameconfig.cpp": config,
    "src/supertux/savegame.cpp": savegame,
    "src/supertux/menu/main_menu.cpp": main_menu,
    "src/supertux/menu/options_menu.cpp": options_menu,
}


def menu_level(text):
    """The title level is a template upstream; its big Christmas song is not shipped."""
    text = replace(text, "@LOGO_FILE@", "logo_final.sprite")
    # At 480 lines the logo would stick out above the screen.
    text = replace(text, "logo.set_pos(0, -171);", "logo.set_pos(0, -138);")
    return replace(text, '  settings.set_music(\\"music/misc/christmas_theme.music\\");\n', "")


def silk(text):
    """Reuse Labs' accepted Silk host with another tile."""
    text = replace(text, 'c.center_text("NEVERBALL"', 'c.center_text("SUPERTUX"')
    text = replace(text, 'std::memcpy(game.id,"NEVERBALL",10);', 'std::memcpy(game.id,"SUPERTUX",9);')
    text = replace(text, '"Neverball FENIX"', '"SuperTux"')
    text = replace(text, 'display_name="Neverball"', 'display_name="SuperTux"')
    return replace(text, 'std::strcmp(id,"NEVERBALL")', 'std::strcmp(id,"SUPERTUX")')
