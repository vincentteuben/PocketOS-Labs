#include "CFenixDriver.h"
#include "adapter.h"
#include "stk_adapter.h"
#include <vector>
#include <cassert>
#include <cstdio>

int main()
{
    using namespace irr;
    auto* driver=new video::CFenixDriver(nullptr,{64,64});
    static const video::SColor red(255,255,0,0),green(255,0,255,0);
    video::S3DVertex vertices[]={
        {-1,-1,3,0,0,-1,red,0,0},
        {0,1,3,0,0,-1,red,.5f,1},
        {1,-1,3,0,0,-1,red,1,0}
    };
    const u16 indices[]={0,1,2};
    video::SMaterial m;
    m.BackfaceCulling=false;m.Lighting=false;
    driver->setMaterial(m);
    core::matrix4 p;
    p.buildProjectionMatrixPerspectiveFovLH(1.0f,1.0f,0.1f,100.f);
    driver->setTransform(video::ETS_PROJECTION,p);
    driver->beginScene(true,true,video::SColor(255,0,0,0),{},nullptr);
    driver->drawVertexPrimitiveList(vertices,3,indices,1,video::EVT_STANDARD,scene::EPT_TRIANGLES,video::EIT_16BIT);
    assert(nb_fenix_pixels()[32*64+32]==0xf800);
    driver->draw2DRectangle(green,{0,0,10,10},nullptr);
    assert(nb_fenix_pixels()[5*64+5]==0x07e0);
    const u16 bad[]={0,1,3};
    driver->drawVertexPrimitiveList(vertices,3,bad,1,video::EVT_STANDARD,scene::EPT_TRIANGLES,video::EIT_16BIT);
    assert(nb_fenix_pixels()[32*64+32]==0xf800);
    auto* tex=new video::CFenixTexture("font-atlas",{2,2});
    const u8 alpha[]={255,255,255,255};
    tex->updateTexture(const_cast<u8*>(alpha),video::ECF_R8,2,2,0,0);
    driver->draw2DImage(tex,{12,0}, {0,0,2,2},nullptr,video::SColor(255,255,255,255),true);
    assert(nb_fenix_pixels()[12]==0xffff);
    tex->drop();
    driver->endScene();
    assert(nb_fenix_frames()==1&&nb_fenix_triangles()>=3);
    auto* target=driver->addRenderTargetTexture({16,16},"minimap",video::ECF_A8R8G8B8,false);
    assert(target && target->isRenderTarget());
    assert(driver->setRenderTarget(target,true,true,video::SColor(0,0,0,0)));
    assert(driver->getCurrentRenderTargetSize()==core::dimension2du(16,16));
    driver->draw2DRectangle(green,{0,0,10,10},nullptr);
    assert(nb_fenix_pixels()[5*16+5]==0x07e0);
    assert(driver->setRenderTarget(nullptr,false,false,video::SColor(0)));
    assert(driver->getCurrentRenderTargetSize()==core::dimension2du(64,64));
    assert(nb_fenix_pixels()[32*64+32]==0xf800);
    auto* atlas=static_cast<const u32*>(target->lock(video::ETLM_READ_ONLY));
    assert(atlas[5*16+5]==0xff00ff00);
    assert(atlas[15*16+15]==0);
    target->unlock();
    // The main depth buffer must survive switching to the texture as well.
    for(auto& v:vertices){v.Pos.Z=5.f;v.Color=green;}
    driver->setMaterial(m);
    driver->drawVertexPrimitiveList(vertices,3,indices,1,video::EVT_STANDARD,scene::EPT_TRIANGLES,video::EIT_16BIT);
    assert(nb_fenix_pixels()[32*64+32]==0xf800);
    driver->draw2DImage(target,{16,16},{0,0,16,16},nullptr,video::SColor(255,255,255,255),true);
    assert(nb_fenix_pixels()[21*64+21]==0x07e0);
    assert(nb_fenix_frames()==1);
    puts("PASS offscreen FENIX target and preserved main framebuffer");
    // Use the real driver and repeat an identical draw on FAST -> QUALITY -> FAST.
    auto render=[&] {
        driver->beginScene(true,true,video::SColor(255,0,0,0),{},nullptr);
        driver->drawVertexPrimitiveList(vertices,3,indices,1,video::EVT_STANDARD,scene::EPT_TRIANGLES,video::EIT_16BIT);
        return std::vector<uint16_t>(nb_fenix_pixels(),nb_fenix_pixels()+64*64);
    };
    // Shared corners, facing, clipping and tint, with hand-written colors.
    {
        const video::SColor white(255,255,255,255),half(255,0,128,0);
        auto* blue=new video::CFenixTexture("blue",{1,1});
        u32 texel=0xff0000ff;
        blue->updateTexture(&texel,video::ECF_A8R8G8B8,1,1,0,0);
        auto quad=[&](float size,video::SColor c,bool flip,bool cull,video::ITexture* t) {
            video::S3DVertex q[]={{-size,-size,3,0,0,-1,c,0,0},{-size,size,3,0,0,-1,c,0,1},
                                  {size,size,3,0,0,-1,c,1,1},{size,-size,3,0,0,-1,c,1,0}};
            const u16 clockwise[]={0,1,2,0,2,3},reversed[]={0,2,1,0,3,2};
            video::SMaterial k;k.Lighting=false;k.BackfaceCulling=cull;k.setTexture(0,t);
            driver->setMaterial(k);
            driver->beginScene(true,true,video::SColor(255,255,0,0),{},nullptr);
            driver->drawVertexPrimitiveList(q,4,flip?reversed:clockwise,2,video::EVT_STANDARD,scene::EPT_TRIANGLES,video::EIT_16BIT);
        };
        const auto at=[&](int x,int y){return nb_fenix_pixels()[y*64+x];};
        quad(.8f,white,false,true,blue);          // front: plain copy of the texture
        assert(at(32,32)==0x001f&&at(20,40)==0x001f&&at(2,2)==0xf800);
        quad(.8f,white,true,true,blue);           // back: culled
        assert(at(32,32)==0xf800);
        quad(.8f,white,true,false,blue);          // back, culling off: visible
        assert(at(32,32)==0x001f);
        quad(9.f,white,false,true,blue);          // crosses every side: clipped, no holes
        for(int y=0;y<64;++y)for(int x=0;x<64;++x)assert(at(x,y)==0x001f);
        quad(9.f,half,false,true,nullptr);        // tinted: not a plain copy
        assert(at(32,32)==0x0400);
        blue->drop();
    }
    puts("PASS shared corners, early facing test, clipping and tint");
    for(auto& v:vertices)v.Pos.Z=3.f;
    vertices[0].Color=red;vertices[1].Color=green;vertices[2].Color=video::SColor(255,0,0,255);
    driver->setMaterial(m);
    auto original=render();
    stk_fenix_set_quality(1);
    auto smooth=render();
    assert(stk_fenix_quality_mode()==1&&stk_fenix_quality_stats().triangles>0);
    assert(original!=smooth);
    stk_fenix_set_quality(0);
    assert(render()==original);
    // Actual Irrlicht material: two texture layers with vertex-alpha blend.
    auto* a=new video::CFenixTexture("red-layer",{1,1});
    auto* b=new video::CFenixTexture("blue-layer",{1,1});
    u32 rp=0xffff0000,bp=0xff0000ff;
    a->updateTexture(&rp,video::ECF_A8R8G8B8,1,1,0,0);
    b->updateTexture(&bp,video::ECF_A8R8G8B8,1,1,0,0);
    m.MaterialType=video::EMT_SOLID_2_LAYER;m.setTexture(0,a);m.setTexture(1,b);
    for(auto& v:vertices)v.Color=video::SColor(128,255,255,255);
    driver->setMaterial(m);
    stk_fenix_set_quality(1);
    auto layers=render();
    auto mid=layers[32*64+32];
    assert((mid>>11)>10&&(mid>>11)<22&&(mid&31)>10&&(mid&31)<22);
    assert(stk_fenix_quality_stats().multitextured>0);
    m.setTexture(0,nullptr);m.setTexture(1,nullptr);m.MaterialType=video::EMT_SOLID;
    m.Lighting=true;driver->setMaterial(m);
    a->drop();b->drop();
    stk_fenix_set_quality(2);
    render();stk_fenix_quality_end();
    assert(stk_fenix_quality_stats().lit>0&&stk_fenix_quality_stats().casters>0&&stk_fenix_quality_stats().aa==1);
    render();
    assert(stk_fenix_quality_stats().receivers>0);
    puts("PASS actual STK driver FAST identity, Gouraud, two-layer material, shadow and AA profiles");
    // Thin foliage under the same sun stays readable on both billboard faces.
    auto* tree=new video::CFenixTexture("tree_test.png",{1,1});
    auto* stone=new video::CFenixTexture("stone_test.png",{1,1});
    u32 leaf=0xff70a040;
    tree->updateTexture(&leaf,video::ECF_A8R8G8B8,1,1,0,0);
    stone->updateTexture(&leaf,video::ECF_A8R8G8B8,1,1,0,0);
    m.MaterialType=video::EMT_TRANSPARENT_ALPHA_CHANNEL_REF;
    m.setTexture(0,tree);driver->setMaterial(m);
    for(auto& v:vertices){v.Color=video::SColor(255,255,255,255);v.Normal={.35f,-.85f,-.40f};}
    stk_fenix_set_quality(1);
    const auto back=render()[32*64+32];
    for(auto& v:vertices)v.Normal={-.35f,.85f,.40f};
    const auto front=render()[32*64+32];
    assert(front==back&&back!=0);
    for(auto& v:vertices)v.Normal={.35f,-.85f,-.40f};
    m.setTexture(0,stone);driver->setMaterial(m);
    const auto opaque_back=render()[32*64+32];
    assert(((back>>5)&63)>((opaque_back>>5)&63));
    m.setTexture(0,nullptr);driver->setMaterial(m);tree->drop();stone->drop();
    puts("PASS foliage two-sided diffuse, brighter shaded leaves and ordinary-material distinction");
    driver->drop();
    puts("PASS actual STK Irrlicht CNullDriver subclass, perspective, FENIX RGB565 and GUI");
}
