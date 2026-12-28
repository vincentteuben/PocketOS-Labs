"""Install the Labs FENIX driver only in a disposable pinned STK checkout."""
from pathlib import Path
import shutil
import sys

stk, labs, generated, gl = (Path(arg).resolve() for arg in sys.argv[1:])
driver = labs / "tools/supertuxkart/driver"
irr = stk / "lib/irrlicht"
nb = labs / "tools/neverball/fenix"

def edit(path, old, new):
    # Source files may be CRLF; do not rely on line-ending style.
    text = path.read_text()
    if text.count(old) != 1:
        raise RuntimeError(f"Unexpected upstream code at {path}: {old[:80]}")
    path.write_text(text.replace(old, new))

dst = irr / "source/Irrlicht"
for name in ("CFenixDriver.cpp", "CFenixDriver.h", "stk_adapter.h"):
    shutil.copyfile(driver / name, dst / name)
edit(dst / "CIrrDeviceSDL.cpp", '#include "CIrrDeviceSDL.h"',
     '#include "CIrrDeviceSDL.h"\n#include "CFenixDriver.h"')
edit(dst / "CIrrDeviceSDL.cpp", "case video::EDT_NULL:",
     """case video::EDT_SOFTWARE:
        VideoDriver = new video::CFenixDriver(FileSystem, CreationParams.WindowSize);
        break;

    case video::EDT_NULL:""")
path = stk / "src/graphics/irr_driver.cpp"
edit(path, """#if defined(USE_GLES2)
            driver_created = video::EDT_OGLES2;
#else
            driver_created = video::EDT_OPENGL;
#endif""", "            driver_created = video::EDT_SOFTWARE;")
# Fail closed: no directx/vulkan fallback or user-selected GPU backend.
edit(path, 'video::E_DRIVER_TYPE driver_created = video::EDT_NULL;',
     '''UserConfigParams::m_render_driver = "opengl";
        params.ForceLegacyDevice = true;
        video::E_DRIVER_TYPE driver_created = video::EDT_NULL;''')
# STK bypasses CNullDriver for some textures (fonts, materials and images).
path = stk / "lib/graphics_engine/src/ge_texture.cpp"
edit(path, '#include "ge_texture.hpp"', '#include "ge_texture.hpp"\n#include "../../irrlicht/source/Irrlicht/CFenixDriver.h"')
edit(path, "return new GEGLTexture(path, image_mani);", """return new GEGLTexture(path, image_mani);
    case video::EDT_SOFTWARE:
    {
        auto* img = getResizedImageFullPath(path.c_str(), {2048,2048}, nullptr, nullptr);
        if (img && image_mani) image_mani(img);
        auto* texture = new video::CFenixTexture(path.c_str(), img ? img->getDimension() : core::dimension2du(0,0), img);
        if (img) img->drop();
        return texture;
    }""")
edit(path, "return new GEGLTexture(img, name);", """return new GEGLTexture(img, name);
    case video::EDT_SOFTWARE:
    {
        auto* texture = new video::CFenixTexture(name.c_str(), img ? img->getDimension() : core::dimension2du(0,0), img);
        if (img) img->drop();
        return texture;
    }""")
edit(path, "return new GEGLTexture(name, size, single_channel);", """return new GEGLTexture(name, size, single_channel);
    case video::EDT_SOFTWARE:
        return new video::CFenixTexture(name.c_str(), {size,size});""")
# Shared CPU rasterizer, using its own prefixed entry points.
# GL4ES's header automatically mangles gl* on Emscripten. The adapter has
# its own nbgl* prefix: use a disposable header copy without that mangle.
# Never touch the accepted Neverball header or adapter.
headers = stk / "fenix-headers"
shutil.copytree(gl / "include", headers, dirs_exist_ok=True)
edit(headers / "GL/gl.h", '#if defined(USE_MGL_NAMESPACE)\n#include "gl_mangle.h"\n#endif',
     '// FENIX supplies its own prefixed GL declarations via gl_names.h.')
p = irr / "CMakeLists.txt"
with p.open("a") as out:
    out.write(f'''
# PocketOS Labs overlay; use the existing FENIX CPU adapter.
target_sources(stkirrlicht PRIVATE
    source/Irrlicht/CFenixDriver.cpp
    "{driver}/stk_adapter.cpp"
    "{generated}/fenix3d.cpp")
target_include_directories(stkirrlicht PRIVATE "{driver}" "{nb}" "{generated}" "{headers}")
# The pinned Irrlicht CMakeLists sets -std=gnu++0x in CMAKE_CXX_FLAGS.
# A target CXX_STANDARD alone can be omitted by CMake when the compiler
# already defaults to C++17. Append the flag explicitly at source level.
set_source_files_properties(
    source/Irrlicht/CFenixDriver.cpp
    "{driver}/stk_adapter.cpp"
    "{generated}/fenix3d.cpp"
    PROPERTIES COMPILE_FLAGS "-std=c++17")
''')
# GE includes the driver header; avoid requiring C++17 in upstream GE.
h = dst / "CFenixDriver.h"
edit(h, "namespace irr::video {", "namespace irr { namespace video {")
edit(h, "} // namespace irr::video", "} } // namespace irr::video")
# No SDL GL window exists on FENIX; resolution is fixed by the page/SDL event.
edit(stk / "src/main.cpp", "SDL_Window* window = SDL_GL_GetCurrentWindow();",
     "SDL_Window* window = SDL_GetWindowFromID(1);")
# GL1RenderTarget can legitimately have no texture on allocation failure.
edit(stk / "src/graphics/render_target.cpp", "if (m_render_target_texture->getDriverType() == video::EDT_VULKAN)",
     "if (m_render_target_texture && m_render_target_texture->getDriverType() == video::EDT_VULKAN)")
# Hardware reporting must never dereference a nonexistent OpenGL context.
edit(stk / "src/graphics/irr_driver.cpp", "    *vendor   = (char*)glGetString(GL_VENDOR  );", '''    if (m_video_driver && m_video_driver->getDriverType() == video::EDT_SOFTWARE)
    {
        *vendor = "PocketOS Labs";
        *renderer = "FENIX CPU RGB565";
        *version = "Software renderer";
        return;
    }
    *vendor   = (char*)glGetString(GL_VENDOR  );''')
print("FENIX overlay installed; only the disposable upstream checkout changed")

# Read-only actual world telemetry, for an acceptance test that must prove
# player movement, not just a menu or pre-rendered scene.
world = stk / "src/modes/world.cpp"
edit(world, '#include "modes/world.hpp"', '#include "modes/world.hpp"\n#ifdef __EMSCRIPTEN__\n#include <emscripten.h>\n#endif')
edit(world, "        update(ticks);", """        update(ticks);
#ifdef __EMSCRIPTEN__
        if (getNumKarts() == 1 && Track::getCurrentTrack())
        {
            const auto* kart = getKart(0);
            const auto& xyz = kart->getXYZ();
            EM_ASM({
                const p = Module.stkRaceProof || (Module.stkRaceProof = {ticks:0});
                p.ticks += $0;
                p.x = $1; p.y = $2; p.z = $3; p.speed = $4;
                p.active = !!$5;
                p.track = UTF8ToString($6);
            }, ticks, double(xyz.getX()), double(xyz.getY()), double(xyz.getZ()),
               double(kart->getSpeed()), int(isActiveRacePhase()),
               Track::getCurrentTrack()->getIdent().c_str());
        }
#endif""")
# Pause the actual Emscripten loop and reset its time origin on resume;
# it must not fast-forward the simulation while Silk is in front.
edit(stk / "src/main_loop.hpp", "    void run();",
     "    void run();\n    void pocketosResetClock() { m_curr_time = m_prev_time = std::chrono::steady_clock::now(); }")
edit(stk / "src/main.cpp", '#include "main_loop.hpp"', '''#include "main_loop.hpp"
#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void stk_pocketos_pause()
{
    emscripten_pause_main_loop();
}
extern "C" EMSCRIPTEN_KEEPALIVE void stk_pocketos_resume()
{
    if (main_loop) main_loop->pocketosResetClock();
    emscripten_resume_main_loop();
}
#endif''')
