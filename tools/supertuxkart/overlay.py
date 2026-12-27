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
for name in ("CFenixDriver.cpp", "CFenixDriver.h"):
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
p = irr / "CMakeLists.txt"
with p.open("a") as out:
    out.write(f'''
# PocketOS Labs overlay; use the existing FENIX CPU adapter.
target_sources(stkirrlicht PRIVATE
    source/Irrlicht/CFenixDriver.cpp
    "{nb}/adapter.cpp"
    "{generated}/fenix3d.cpp")
target_include_directories(stkirrlicht PRIVATE "{nb}" "{generated}" "{gl}/include")
set_property(TARGET stkirrlicht PROPERTY CXX_STANDARD 17)
''')
# GE includes the driver header; avoid requiring C++17 in upstream GE.
h = dst / "CFenixDriver.h"
edit(h, "namespace irr::video {", "namespace irr { namespace video {")
edit(h, "} // namespace irr::video", "} } // namespace irr::video")
# No SDL GL window exists on FENIX; resolution is fixed by the page/SDL event.
edit(stk / "src/main.cpp", "SDL_Window* window = SDL_GL_GetCurrentWindow();",
     "SDL_Window* window = SDL_GetWindowFromID(1);")
print("FENIX overlay installed; only the disposable upstream checkout changed")
