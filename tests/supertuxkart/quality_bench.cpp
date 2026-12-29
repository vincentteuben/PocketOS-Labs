// Fixed synthetic scene, identical input for baseline and candidate builds.
// Measures CPU rendering only, not STK simulation or browser presentation.
#include "fenix3d.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>

int main(int argc,char** argv)
{
    using namespace fenix;
    using namespace fenix::quality;
    const int frames=argc>1?std::max(5,std::atoi(argv[1])):60;
    constexpr int w=800,h=600,n=256;
    std::vector<uint16_t> fb(w*h),texels(n*n);
    std::vector<float> z(w*h);
    for(int y=0;y<n;++y)for(int x=0;x<n;++x)
        texels[y*n+x]=uint16_t(((x&31)<<11)|(((x+y)&63)<<5)|(y&31));
    Image im{texels.data(),nullptr,n,n};
    auto mips=mip_chain(im);
    Texture tex{im,&mips,true,true};
    texture_t fast_tex{texels.data(),texels.size(),n,n,nullptr,true,true};
    surface_t surface{fb.data(),fb.size(),w,h,w};
    prepared_face_t faces[]={
        {{{{0,0,20},{0,0}},{{800,0,20},{4,0}},{{0,600,4},{0,4}}},65536,3,0,600},
        {{{{800,0,20},{4,0}},{{800,600,4},{4,4}},{{0,600,4},{0,4}}},65536,3,0,600},
        {{{{200,170,2},{0,0}},{{610,180,2},{1,0}},{{400,500,2},{.5f,1}}},65536,3,170,500}
    };
    ShadowMap map;
    map.begin({0,0,0},{.35f,.85f,.4f});
    map.insert({-8,3,-8},{8,3,-8},{0,3,8});
    for(int mode=0;mode<3;++mode) {
        config_t cfg;
        cfg.material=true;cfg.blend=false;cfg.clear_depth=false;
        Triangle q;
        q.textures[0]=tex;q.shadow=&map;
        cfg.quality=mode?&q:nullptr;
        auto frame=[&]() {
            std::fill(z.begin(),z.end(),std::numeric_limits<float>::max());
            std::fill(fb.begin(),fb.end(),0);
            for(int i=0;i<3;++i) {
                for(int j=0;j<3;++j) {
                    const auto& p=faces[i].points[j].pos;
                    q.vertices[j].world={p.x/40-10,0,p.y/30-10};
                }
                prepared_model_t model{faces+i,1,1,w,h};
                if(!fenix3d_render_prepared(cfg,surface,model,&fast_tex,z.data(),z.size()))std::abort();
            }
            if(mode==2)edge_aa(fb.data(),z.data(),w,h);
        };
        for(int i=0;i<5;++i)frame();
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<frames;++i)frame();
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/frames;
        uint64_t hash=1469598103934665603ull;
        for(auto p:fb)hash=(hash^p)*1099511628211ull;
        std::printf("%s %.3f ms/frame %.2f FPS hash=%016llx\n",
                    mode==0?"FAST":mode==1?"QUALITY":"QUALITY+AA",ms,1000/ms,
                    static_cast<unsigned long long>(hash));
    }
}
