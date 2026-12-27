#include "CFenixDriver.h"
#include "adapter.h"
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
    driver->drop();
    puts("PASS actual STK Irrlicht CNullDriver subclass, perspective, FENIX RGB565 and GUI");
}
