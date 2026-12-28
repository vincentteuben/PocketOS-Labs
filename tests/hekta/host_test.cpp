//
//  HEKTA - actual PocketOS boot and touch acceptance
//
// Includes
#include "../../src/hekta_host/host.h"
#include "../../src/apps/hekta/hekta.h"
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
