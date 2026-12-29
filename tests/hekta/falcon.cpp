#include "../../src/apps/hekta/falcon.h"
#include <cassert>
#include <cstdio>

int main(){
    using namespace hekta::studio::falcon;
    Viewer viewer;
    constexpr int w=320,h=200,stride=w+8;
    std::vector<uint16_t> pixels(stride*h,0xf00d);
    auto draw=[&]{
        assert(viewer.draw(pixels.data(),w,h,stride));
        for(int y=0;y<h;y++)for(int x=w;x<stride;x++)assert(pixels[y*stride+x]==0xf00d);
    };
    draw();
    auto first=pixels;
    assert(viewer.ship.solid.size()>60000);
    viewer.camera.change(150,45,1);draw();assert(first!=pixels);
    auto turned=pixels;
    viewer.camera.change(0,0,1.6f);draw();assert(turned!=pixels);
    viewer.camera.change(0,0,100);assert(viewer.camera.zoom==5);
    viewer.camera.change(0,0,.001f);assert(viewer.camera.zoom==.45f);
    viewer.camera={};draw();assert(first==pixels);
    puts("Falcon FAST PASS: orbit, zoom, clamps, fit and stride");
}
