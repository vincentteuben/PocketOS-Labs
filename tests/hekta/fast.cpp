//
//  HEKTA FAST - model, real KEHMRA curves and FENIX
//
// Includes
#include "../../src/apps/hekta/render.h"
#include "../../src/apps/hekta/examples.h"
#include "../../src/apps/hekta/studio_render.h"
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
    // Studio primitives, positive depth, real finish meshes and transactional import.
    {
        namespace c=hekta::cad;
        c::Doc project;
        for(int k=c::Point;k<=c::Circle;++k) {
            assert(c::add(project,c::shape(c::Kind(k),{0,0},{40,30}))==k);
        }
        assert(c::extrude(project,c::Guide)==-1);
        for(int k:{c::Point,c::Line,c::Triangle,c::Square,c::Rectangle,c::Circle})
            assert(c::extrude(project,k,40)>=0);
        c::Sketch loop{c::Loop,{{0,0},{35,0},{40,30},{0,30}},5};
        int index=c::add(project,loop);assert(index>=0&&c::extrude(project,index,40)>=0);
        assert(c::add(project,{c::Loop,{{0,0},{40,40},{0,40},{40,0}},5})==-1);
        auto& body=project.bodies[3]; // square
        assert(project.sketches[body.sketch].kind==c::Square);
        auto sharp=c::mesh(project.sketches[body.sketch],body);
        assert(sharp.base.size()+sharp.shell.size()==12);
        body.finish=c::Bevel;body.radius=4;
        auto bevel=c::mesh(project.sketches[body.sketch],body);
        assert(bevel.base.size()+bevel.shell.size()>12);
        body.finish=c::Round;
        auto rounded=c::mesh(project.sketches[body.sketch],body);
        assert(rounded.base.size()+rounded.shell.size()>bevel.base.size()+bevel.shell.size());
        for(const auto& t:rounded.shell)assert(std::abs(c::len3(t.normal)-1)<.001f);
        assert(c::edit_sketch(project.sketches[body.sketch],0,60));
        auto b=c::sketch_bounds(project.sketches[body.sketch]);assert(b.x1-b.x0==60&&b.y1-b.y0==60);
        body.material=c::Gold;
        c::Doc restored;assert(c::load(c::save(project),restored)&&c::save(restored)==c::save(project));
        const auto before=c::save(restored);
        for(auto bad:{"HEKTA 2\n999 0\n","HEKTA 2\n0 1\n0 20 0 0 0 0 0 0 0 0 0\n","HEKTA 2\n1 0\n7 5 4 0 0 10 10 0 10 10 0\n","HEKTA 2\n0 0\njunk"})
            assert(!c::load(bad,restored)&&c::save(restored)==before);
        auto dummy=c::dummy();assert(c::valid(dummy)&&dummy.sketches.size()==32&&dummy.bodies.size()==32);
        for(const auto& part:dummy.bodies){auto m=c::mesh(dummy.sketches[part.sketch],part);assert(!m.base.empty()&&!m.shell.empty());}
        assert(c::load(c::save(dummy),restored)&&c::save(dummy)==c::save(restored));
        hekta::studio::View view;assert(view.rebuild(dummy)&&view.triangles()>2000);
        std::array<uint16_t,c::MaterialCount> colors={0x7bef,0xffff,0x2965,0x259f,0x5d5f,0x18e3,0xfd24,0xf800,0x07e0,0xffff,0x259f,0xbe39,0x08c4,0xef9e};
        std::fill(pixels.begin(),pixels.end(),0xa55a);
        assert(view.draw(pixels.data(),W,H,S,true,-.32f,.18f,1,colors));
        bool picked=false;for(int y=H/4;y<3*H/4;y+=10)for(int x=W/4;x<3*W/4;x+=10)if(view.pick(x,y)>=0)picked=true;
        assert(picked);
        for(int y=0;y<H;++y)for(int x=W;x<S;++x)assert(pixels[y*S+x]==0xa55a);
        assert(pixels.back()==0xa55a);
        // Geometry, content and actual thumbnail rendering for every gallery card.
        assert(c::examples::COUNT==11);
        const size_t count[]={32,1,6,10,20,10,8,10,21,8,16};
        assert(dummy.bodies[0].material==c::Blue&&dummy.bodies[12].material==c::Blue);
        assert(dummy.bodies[15].material==c::Alloy&&dummy.bodies[23].material==c::Graphite);
        assert(dummy.bodies[25].material==c::Graphite&&dummy.bodies[26].material==c::Ivory);
        assert(dummy.bodies[25].z==-198&&dummy.bodies[26].z==-237);
        for(int i=0;i<c::examples::COUNT;++i){
            auto& e=c::examples::catalog[i];auto example=e.make();
            assert(c::valid(example)&&example.bodies.size()==count[i]);
            for(const auto& part:example.bodies){
                auto m=c::mesh(example.sketches[part.sketch],part);
                assert(!m.base.empty()&&!m.shell.empty());
                for(const auto& f:m.shell)assert(std::abs(c::len3(f.normal)-1)<.001f);
            }
            assert(c::load(c::save(example),restored)&&c::save(example)==c::save(restored));
            assert(view.rebuild(example)&&view.triangles()>0);
            std::fill(pixels.begin(),pixels.end(),0xa55a);
            assert(view.draw(pixels.data(),W,H,S,true,e.yaw,e.pitch,1,colors));
            bool visible=false;
            for(int y=H/4;y<3*H/4;y+=10)for(int x=W/4;x<3*W/4;x+=10)if(view.pick(x,y)>=0)visible=true;
            assert(visible);
            for(int y=0;y<H;++y)for(int x=W;x<S;++x)assert(pixels[y*S+x]==0xa55a);
            assert(pixels.back()==0xa55a);
            assert(c::edit_sketch(example.sketches[example.bodies[0].sketch],0,45));
            assert(c::valid(example));
            std::cout<<"HEKTA Example "<<e.name<<" - "<<count[i]<<" editable bodies PASS\n";
        }
        std::cout<<"HEKTA STUDIO FAST PASS: 11 examples, 32-part current dummy, real FENIX meshes, parametric edits, bounded file, picking and guards\n";
    }
    std::cout<<"HEKTA FAST PASS: parametric rebuild, project validation, original SVG curves, RGB565 guards, FENIX picking, adaptive texture cache\n";
}
