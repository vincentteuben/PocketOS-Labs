//
//  HEKTA FAST - model, real KEHMRA curves and FENIX
//
// Includes
#include "../../src/apps/hekta/render.h"
#include <algorithm>
#include <cassert>
#include <iostream>

int main() {
    using namespace hekta;
    Document d;
    assert(d.width==40&&d.h()==40&&d.d()==40);
    d.extruded=true; d.material=Base; d.width=60;
    assert(d.h()==60&&d.d()==60&&d.volume()==216000);
    const auto m=mesh(d);
    assert(m.size()==12&&m[0].v0.pos.z==0&&m[2].v0.pos.z==60);
    assert(m[0].v0.tc.u==0&&m[0].v0.tc.v==0&&m[0].v2.tc.v==1);
    assert(m[0].normal.z==-1&&m[2].normal.z==1);
    Document other;
    assert(load(save(d),other)&&save(other)==save(d));
    const auto old=save(other);
    for(const char* x: {"", "HEKTA 2","HEKTA 1 1 1 1 -2 40 0 0 1 1 40 0",
        "HEKTA 1 0 1 1 40 40 0 0 1 1 40 0","HEKTA 1 1 1 1 40 40 0 0 1 1 40 9",
        "HEKTA 1 1 1 1 40 40 0 0 1 1 40 0 garbage"}) {
        assert(!load(x,other)&&save(other)==old);
    }
    float val=0;
    assert(parse_dimension("65.25",val)&&val==65.25f);
    assert(!parse_dimension("nan",val)&&!parse_dimension("1e99",val)&&!parse_dimension("48 mm",val));
    Renderer r;
    assert(!r.texture(0)&&!r.texture(3000)&&r.texture(64));
    assert(r.texels().size()==4096&&r.texels().front()==0xffff);
    assert(std::count(r.texels().begin(),r.texels().end(),uint16_t(0))>300);
    assert(r.texture(64)&&r.regenerations()==1);
    assert(r.texture(256)&&r.regenerations()==2);
    assert(r.texels().size()==65536&&r.texels().back()==0xffff);
    assert(std::count(r.texels().begin(),r.texels().end(),uint16_t(0))>4000);

    // Nonzero stride and guard padding: render never touches the sidebar.
    constexpr int W=480,H=360,S=W+23;
    std::vector<uint16_t> pixels(size_t(S)*H+8,0xa55a);
    assert(r.sketch(pixels.data(),W,H,d,3,true,S));
    for(int y=0;y<H;++y) for(int x=W;x<S;++x) assert(pixels[y*S+x]==0xa55a);
    assert(r.solid(pixels.data(),W,H,d,.42f,-.68f,1,Base,false,true,S));
    assert(r.texture_size()>=128);
    assert(r.pick(W/2,H/2)>=0);
    for(int y=0;y<H;++y) for(int x=W;x<S;++x) assert(pixels[y*S+x]==0xa55a);
    assert(pixels.back()==0xa55a);
    assert(std::count(pixels.begin(),pixels.end(),uint16_t(0xffff))>100);
    const int cache=r.texture_size(), runs=r.regenerations();
    assert(r.solid(pixels.data(),W,H,d,.42f,-.68f,1,Base,false,true,S));
    assert(r.texture_size()==cache&&r.regenerations()==runs);
    assert(r.solid(pixels.data(),W,H,d,.42f,-.68f,2,Base,false,true,S));
    assert(r.texture_size()>=cache);
    std::cout<<"HEKTA FAST PASS: parametric rebuild, project validation, original SVG curves, RGB565 guards, FENIX picking, adaptive texture cache\n";
}
