//
//  HEKTA - actual PocketOS boot and touch acceptance
//
// Includes
#include "../../src/hekta_host/host.h"
#include "../../src/apps/hekta/hekta.h"
#include "../../src/apps/hekta/studio.h"
#include "../../src/apps/hekta/examples.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>

namespace {
uint32_t clock_ms=0;
void ticks( unsigned duration ) {
    for (unsigned end=clock_ms+duration;clock_ms<end;clock_ms+=34) hekta_host::step(clock_ms);
}
void tap(int x,int y) {
    hekta_host::touch(x,y,true); ticks(170);
    hekta_host::touch(x,y,false); ticks(400);
}
void drag(int x,int y,int dx,int dy) {
    hekta_host::touch(x,y,true); ticks(170);
    hekta_host::touch(x+dx,y+dy,true); ticks(170);
    hekta_host::touch(x+dx,y+dy,false); ticks(400);
}
void image(const char* path) {
    std::ofstream out(path,std::ios::binary);
    out<<"P6\n1280 800\n255\n";
    for(size_t i=0;i<1280*800;++i) {
        const auto v=hekta_host::pixels()[i];
        char rgb[]={char((v>>11)*255/31),char(((v>>5)&63)*255/63),char((v&31)*255/31)};
        out.write(rgb,3);
    }
}
}
int main(int argc,char** argv) {
    assert(hekta_host::start());
    ticks(6800);
    image("build/hekta/launcher.ppm");
    assert(hekta_host::frames()>0);
    if(argc>1) {
        int x=0,y=0;
        assert(std::sscanf(argv[1],"%d,%d",&x,&y)==2);
        tap(x,y); ticks(1200);
        namespace st=hekta::studio;
        namespace cad=hekta::cad;
        assert(st::active()&&st::document().sketches.empty());
        auto tool=[](int i){tap(8+i*97+45,89);};
        tool(1);tap(340,200);
        tool(2);drag(400,240,120,0);
        tool(3);drag(400,280,120,0);
        tool(4);drag(300,330,160,120);
        tool(5);drag(550,300,140,140);
        tool(6);drag(760,300,140,110);
        tool(7);drag(880,490,60,30);
        tool(8);tap(330,510);tap(450,510);tap(450,650);tap(330,650);tool(9);
        assert(st::document().sketches.size()==8);
        image("build/hekta/studio-sketch.ppm");
        tap(1138,486);assert(st::document().bodies.size()==1&&st::mode()==1);
        tap(1142,299);assert(st::document().bodies[0].finish==cad::Bevel);
        tap(1230,299);assert(st::document().bodies[0].finish==cad::Round);
        tap(1075,615);assert(st::document().bodies[0].material==cad::Gold);
        hekta_host::keyboard(true);ticks(100);tap(1138,205);assert(hekta_host::editing());
        hekta_host::key(256);ticks(80);hekta_host::key(256);ticks(80);
        hekta_host::key('3');ticks(80);hekta_host::key('5');ticks(80);hekta_host::key(257);ticks(150);
        assert(st::document().bodies[0].depth==35);
        auto drawing=hekta::export_document();
        tap(631,31);ticks(300);image("build/hekta/gallery.ppm");
        tap(1180,31);assert(hekta::export_document()==drawing); // Back preserves unsaved work.
        for(int i=1;i<cad::examples::COUNT;++i){
            tap(631,31);tap(16+(i%4)*312+150,72+(i/4)*230+90);
            assert(hekta::export_document()==cad::save(cad::examples::catalog[i].make()));
            assert(st::triangles()>0);
        }
        tap(1250,89);assert(hekta::export_document()==cad::save(cad::examples::catalog[9].make()));
        tap(631,31);tap(166,162);ticks(300);
        assert(st::document().sketches.size()==32&&st::document().bodies.size()==32&&st::triangles()>2000);
        image("build/hekta/studio-dummy.ppm");
        auto studio_save=hekta::export_document();
        assert(studio_save.rfind("HEKTA 2",0)==0&&hekta::import_document(studio_save));
        ticks(300);assert(st::document().bodies.size()==32);
        tap(1210,31);ticks(1500);tap(x,y);ticks(1000);
        assert(st::active()&&st::document().bodies.size()==32);
        std::cout<<"HEKTA STUDIO native touch, finish, palette, numeric edit, gallery thumbnails, every example, Back/Undo, dummy, reload and HOME PASS\n";
        tap(744,31);ticks(300);assert(!st::active());
        image("build/hekta/sketch.ppm");
        tap(12+3*110+52,89); ticks(100);
        image("build/hekta/extrude.ppm");
        std::cout<<"stage "<<hekta::stage()<<std::endl;
        assert(hekta::stage()==1);
        tap(1138,682);
        assert(hekta::document().extruded);
        tap(12+4*110+52,89);
        image("build/hekta/material.ppm");
        assert(hekta::stage()==3);
        tap(1138,682);
        assert(hekta::document().material==hekta::Base&&hekta::texture_resolution()>=64);
        image("build/hekta/crown.ppm");
        // Real Silk touch events must map to the native body-grab orbit.
        const auto yaw=hekta::orbit_yaw(), pitch=hekta::orbit_pitch();
        drag(620,400,60,0);
        const auto right=hekta::orbit_yaw();
        assert(right<yaw&&hekta::orbit_pitch()==pitch);
        drag(620,400,-60,0);
        const auto left=hekta::orbit_yaw();
        assert(left>right&&hekta::orbit_pitch()==pitch);
        drag(620,400,0,60);
        const auto down=hekta::orbit_pitch();
        assert(down<pitch&&hekta::orbit_yaw()==left);
        drag(620,400,0,-60);
        assert(hekta::orbit_pitch()>down&&hekta::orbit_yaw()==left);
        assert(hekta::stage()==2&&hekta::document().material==hekta::Base);
        tap(12+8*110+52,89); // Fit restores the original orbit.
        assert(hekta::orbit_yaw()==yaw&&hekta::orbit_pitch()==pitch);
        std::cout<<"HEKTA native direction regression PASS (left/right/up/down)\n";
        const auto saved=hekta::export_document();
        auto d=hekta::document();d.width=60;
        assert(hekta::import_document(hekta::save(d)));
        ticks(300);
        assert(hekta::document().volume()==216000&&hekta::document().material==hekta::Base);
        assert(hekta::import_document(saved)); ticks(200);
        tap(1210,31); ticks(1500);
        image("build/hekta/home.ppm");
        tap(x,y); ticks(1200);
        assert(hekta::document().material==hekta::Base);
        tap(12+7*110+52,89);
        assert(!hekta::document().sketch);
        hekta_host::touch(420,270,true); ticks(150);
        hekta_host::touch(620,470,true); ticks(200);
        hekta_host::touch(620,470,false); ticks(300);
        assert(hekta::document().sketch&&hekta::document().width>30);
        tap(1138,378); // Equal sides constraint.
        assert(hekta::document().equal);
        std::cout<<"HEKTA native PocketOS boot / touch / extrusion / material / save / reload / HOME PASS\n";
    }
}
