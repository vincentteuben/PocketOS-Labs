// Feed the real upstream vertex types through the unmodified RC1 FENIX.
#include "mesh_bridge.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <limits>

using namespace irr;

int main()
{
    video::S3DVertex quad[] = {
        {-1,-1,3,0,0,-1,video::SColor(255,255,255,255),0,1},
        { 1,-1,3,0,0,-1,video::SColor(255,255,255,255),1,1},
        { 1, 1,3,0,0,-1,video::SColor(255,255,255,255),1,0},
        {-1, 1,3,0,0,-1,video::SColor(255,255,255,255),0,0}
    };
    const u16 indices16[]={0,2,1,0,3,2};
    const u32 indices32[]={0,2,1,0,3,2};
    fenix::triangle_face_t faces[2]{};
    assert(stk_fenix::triangles(quad,4,indices16,6,faces,2));
    assert(faces[0].normal.z < 0 && faces[0].v1.tc.v == 0);
    assert(stk_fenix::triangles(quad,4,indices32,6,faces,2));
    video::S3DVertexTangents tangents[4]{};
    video::S3DVertex2TCoords dual[4]{};
    for (size_t i=0;i<4;++i) {
        static_cast<video::S3DVertex&>(tangents[i])=quad[i];
        static_cast<video::S3DVertex&>(dual[i])=quad[i];
    }
    assert(stk_fenix::triangles(tangents,4,indices16,6,faces,2));
    assert(stk_fenix::triangles(dual,4,indices32,6,faces,2));
    const u16 bad[]={0,2,4};
    assert(!stk_fenix::triangles(quad,4,bad,3,faces,2));
    assert(!stk_fenix::triangles(quad,4,indices16,5,faces,2));
    assert(!stk_fenix::triangles(quad,4,indices16,6,faces,1));
    quad[0].Pos.X=std::numeric_limits<float>::quiet_NaN();
    assert(!stk_fenix::triangles(quad,4,indices16,6,faces,2));
    quad[0].Pos.X=-1;

    constexpr int width=64;
    std::array<uint16_t,width*width> pixels{};
    std::array<float,width*width> depth{};
    const uint16_t red[]={0xf800}, green[]={0x07e0};
    fenix::surface_t surface{pixels.data(),pixels.size(),width,width,width};
    fenix::texture_t texture{red,1,1,1};
    fenix::config_t config{};
    config.flat_shading=false;
    config.backface_culling=false;
    fenix::camera_t camera{};
    camera.pos={0,0,0};
    fenix::model_t model{2,faces,{}};
    assert(fenix::fenix3d_render_model(config,surface,model,&texture,camera,depth.data(),depth.size()));
    assert(pixels[32*width+32]==0xf800);
    // A farther mesh must not overwrite the foreground.
    texture.data=green;
    config.clear_depth=false;
    model.trans.translate.z=1;
    assert(fenix::fenix3d_render_model(config,surface,model,&texture,camera,depth.data(),depth.size()));
    assert(pixels[32*width+32]==0xf800);
    model.trans.translate.z=-1;
    assert(fenix::fenix3d_render_model(config,surface,model,&texture,camera,depth.data(),depth.size()));
    assert(pixels[32*width+32]==0x07e0);

    // Check that the source UVs sample distinct texels, not a flat replacement.
    const uint16_t checker[]={0xf800,0xf800,0x001f,0x001f,
                              0xf800,0xf800,0x001f,0x001f,
                              0xf800,0xf800,0x001f,0x001f,
                              0xf800,0xf800,0x001f,0x001f};
    texture={checker,16,4,4};
    model.trans.translate.z=0;
    config.clear_depth=true;
    pixels.fill(0);
    assert(fenix::fenix3d_render_model(config,surface,model,&texture,camera,depth.data(),depth.size()));
    assert(pixels[32*width+24]==0xf800);
    assert(pixels[32*width+43]==0x001f);

    puts("PASS SuperTuxKart Irrlicht mesh ingress -> FENIX RGB565 (16/32-bit indices, UV, depth, rejected malformed input)");
}
