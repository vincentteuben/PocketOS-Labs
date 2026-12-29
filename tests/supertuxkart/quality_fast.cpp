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
    // Compare the optimized RGB565 sampler with the previous float sampler,
    // including negative/repeated UVs and non-power-of-two alpha textures.
    const uint16_t varied[]={0xf800,0x07e0,0x001f,0xffff,0x383a,0x87ce};
    const uint8_t varied_alpha[]={0,255,164,45,128,231};
    const Image npot_img{varied,varied_alpha,3,2};
    for(bool ru:{false,true})for(bool rv:{false,true})
        for(int i=-47;i<=47;++i)for(int j=-39;j<=39;++j) {
            const float u=i*.071f,v=j*.091f;
            const float x=(ru?u-std::floor(u):clamp(u))*3-.5f;
            const float y=(rv?v-std::floor(v):clamp(v))*2-.5f;
            const int ix=int(std::floor(x)),iy=int(std::floor(y));
            auto at=[&](int a,int b){return texel(npot_img,wrap(a,3,ru),wrap(b,2,rv));};
            auto expected=mix(mix(at(ix,iy),at(ix+1,iy),x-ix),
                mix(at(ix,iy+1),at(ix+1,iy+1),x-ix),y-iy);
            auto actual=bilinear(npot_img,u,v,ru,rv);
            assert(std::abs(actual.r-expected.r)<.00001f);
            assert(std::abs(actual.g-expected.g)<.00001f);
            assert(std::abs(actual.b-expected.b)<.00001f);
            assert(std::abs(actual.a-expected.a)<.00001f);
            assert(std::abs(alpha_bilinear({npot_img,nullptr,ru,rv},u,v)-expected.a)<.00001f);
        }
    assert(clamp(std::numeric_limits<float>::quiet_NaN())==0.f);
    puts("PASS bilinear clamp/repeat seams, alpha-aware NPOT mipmaps, second-layer blending");

    ShadowMap map;
    map.begin({0,0,0},{0,1,0});
    assert(map.insert({-10,3,-10},{10,3,-10},{0,3,10}));
    assert(map.visibility({0,0,0})<.8f);
    for(int x=-16;x<=16;++x)for(int z=-16;z<=16;++z) {
        const Vec3 point{float(x),0,float(z)};
        assert(map.visibility(point)==map.visibility_projected(map.project(point)));
    }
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
    auto expected=fb;
    const auto original=fb;
    auto luma=[](uint16_t p){return (p>>11)*2+((p>>5)&63)*3+(p&31);};
    for(int y=1;y<h-1;++y)for(int x=1;x<w-1;++x) {
        const size_t i=size_t(y)*w+x;
        const int dx=std::abs(luma(original[i-1])-luma(original[i+1]));
        const int dy=std::abs(luma(original[i-w])-luma(original[i+w]));
        if(std::max(dx,dy)<42)continue;
        const int step=dx>dy?1:w;
        if(std::abs(z[i-step]-z[i+step])<std::max(.08f,z[i]*.05f))continue;
        expected[i]=pack(mix(unpack(original[i]),mix(unpack(original[i-step]),unpack(original[i+step]),.5f),.30f));
    }
    edge_aa(fb.data(),z.data(),w,h);
    for(size_t i=0;i<fb.size();++i) {
        assert(std::abs(int(fb[i]>>11)-int(expected[i]>>11))<=1);
        assert(std::abs(int((fb[i]>>5)&63)-int((expected[i]>>5)&63))<=1);
        assert(std::abs(int(fb[i]&31)-int(expected[i]&31))<=1);
    }
    assert(fb[32*w+4]==0xffff&&fb[32*w+60]==0);
    assert(fb[32*w+31]!=0xffff&&fb[32*w+32]!=0);
    puts("PASS depth-aware edge AA (same RGB565 framebuffer)");
}
