#include "fenix_quality.h"
#include "fenix3d.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace fenix;
    using namespace fenix::quality;
    const uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff};
    const uint8_t alphas[]={255,255,255,255};
    Image img{colors,alphas,2,2};
    auto center=bilinear(img,.5f,.5f,false,false);
    assert(std::abs(center.r-.5f)<.01f&&std::abs(center.g-.5f)<.01f&&std::abs(center.b-.5f)<.01f);
    assert(pack(bilinear(img,-2,-2,false,false))==0xf800);
    assert(pack(bilinear(img,.0f,.25f,true,false))==pack(mix(unpack(0xf800),unpack(0x07e0),.5f)));
    assert(pack(bilinear(img,1.0f,.25f,true,false))==pack(bilinear(img,0,.25f,true,false)));
    auto chain=mip_chain(img);
    assert(chain.size()==1&&chain[0].w==1&&chain[0].h==1);
    Texture tex{img,&chain,true,true};
    assert(pack(sample(tex,.1f,.1f,16))==chain[0].pixels[0]);
    const uint16_t npot[]={0xffff,0xffff,0xffff,0,0,0};
    auto odd=mip_chain({npot,nullptr,3,2});
    assert(odd[0].pixels.size()==1&&odd[0].pixels[0]==pack({.5f,.5f,.5f,1}));
    const uint8_t translucent[]={255,0,0,0};
    auto masked=mip_chain({colors,translucent,2,2});
    assert(masked[0].alpha[0]==64&&masked[0].pixels[0]==0xf800);
    auto mixed=combine({1,0,0,1},{0,0,1,1},Combine::Alpha,.5f);
    assert(std::abs(mixed.r-.5f)<.01f&&std::abs(mixed.b-.5f)<.01f);
    assert(pack(combine({1,1,1,1},{0,1,0,1},Combine::Modulate,1))==0x07e0);
    puts("PASS bilinear clamp/repeat seams, alpha-aware NPOT mipmaps, second-layer blending");

    ShadowMap map;
    map.begin({0,0,0},{0,1,0});
    assert(map.insert({-10,3,-10},{10,3,-10},{0,3,10}));
    assert(map.visibility({0,0,0})<.8f);
    assert(map.visibility({0,4,0})==1.f);
    assert(map.visibility({25,0,25})==1.f);
    map.begin({0,0,0},{0,1,0});
    assert(map.visibility({0,0,0})==1.f);
    puts("PASS directional shadow occluder, receiver and clear");

    constexpr int w=64,h=64;
    std::vector<uint16_t> fb(w*h);
    std::vector<float> z(w*h,std::numeric_limits<float>::max());
    surface_t surface{fb.data(),fb.size(),w,h,w};
    prepared_face_t face{{{{4,4,3},{0,0}},{{60,4,3},{1,0}},{{4,60,3},{0,1}}},65536,3,4,60};
    prepared_model_t model{&face,1,1,w,h};
    config_t cfg;
    cfg.clear_depth=false;cfg.material=true;cfg.blend=false;
    Triangle q;
    q.vertices[0].color={1,0,0,1};
    q.vertices[1].color={0,1,0,1};
    q.vertices[2].color={0,0,1,1};
    cfg.quality=&q;
    assert(fenix3d_render_prepared(cfg,surface,model,nullptr,z.data(),z.size()));
    const auto near_red=unpack(fb[9*w+9]),near_green=unpack(fb[8*w+48]),near_blue=unpack(fb[48*w+8]);
    assert(near_red.r>.7f&&near_green.g>.7f&&near_blue.b>.7f);
    assert(fb[50*w+50]==0);
    std::fill(z.begin(),z.end(),std::numeric_limits<float>::max());
    for(auto& a:q.vertices)a.color={1,1,1,1};
    q.fog=true;q.fog_start=0;q.fog_end=3;q.fog_max=1;q.fog_color={0,0,1,1};
    assert(fenix3d_render_prepared(cfg,surface,model,nullptr,z.data(),z.size()));
    assert(fb[9*w+9]==0x001f);
    puts("PASS real FENIX RGB565 Gouraud interpolation, coverage and fog");

    std::fill(fb.begin(),fb.end(),0);
    std::fill(z.begin(),z.end(),100.f);
    for(int y=0;y<h;++y)for(int x=0;x<w/2;++x){fb[y*w+x]=0xffff;z[y*w+x]=2.f;}
    edge_aa(fb.data(),z.data(),w,h);
    assert(fb[32*w+4]==0xffff&&fb[32*w+60]==0);
    assert(fb[32*w+31]!=0xffff&&fb[32*w+32]!=0);
    puts("PASS depth-aware edge AA (same RGB565 framebuffer)");
}
