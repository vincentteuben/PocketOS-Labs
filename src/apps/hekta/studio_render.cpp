// HEKTA Studio - actual FENIX multi-body rendering and depth selection.
#include "studio_render.h"
#include "graphics/rgb565_display.h"
#include "graphics/rasta/include/rasta.h"
#include <limits>

namespace hekta::studio {
using namespace cad;
using pocketos_graphics::RGB565Display;
using pocketos_graphics::native::Rasta;

bool View::rebuild(const Doc& doc) {
    if(!valid(doc))return false;
    batches_.clear();triangles_=0;
    V lo{LIMIT*4,LIMIT*4,LIMIT*4},hi{-LIMIT*4,-LIMIT*4,-LIMIT*4};
    auto append=[&](std::vector<Tri> source,int i,int material){
        if(source.empty())return;
        triangles_+=source.size();
        for(const auto& t:source)for(auto p:{t.v0.pos,t.v1.pos,t.v2.pos}){
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
        Batch b;b.source=std::move(source);b.body=i;b.material=material;
        b.transformed.resize(b.source.size());b.faces.resize(b.source.size());batches_.push_back(std::move(b));
    };
    for(size_t i=0;i<doc.bodies.size();++i) {
        const auto& b=doc.bodies[i];auto m=mesh(doc.sketches[b.sketch],b);
        if(b.material==Crown){append(std::move(m.base),int(i),Crown);append(std::move(m.shell),int(i),Surface);}
        else {m.shell.insert(m.shell.end(),m.base.begin(),m.base.end());append(std::move(m.shell),int(i),b.material);}
    }
    if(triangles_){
        center_={(lo.x+hi.x)/2,(lo.y+hi.y)/2,(lo.z+hi.z)/2};
        scale_=2.f/std::max({hi.x-lo.x,hi.y-lo.y,hi.z-lo.z,.1f});
    }else{center_={};scale_=1;}
    return true;
}

bool View::draw(uint16_t* pixels,int w,int h,int stride,bool dark,float yaw,float pitch,float zoom,
                const std::array<uint16_t,MaterialCount>& colors){
    RGB565Display display(pixels,size_t(stride)*h,w,h,stride);
    if(!display.valid())return false;
    Rasta raster(display);raster.clear(dark?0x10c4:0xf79e);
    for(int x=-w;x<2*w;x+=44){uint16_t color=dark?0x2947:0xdedc;raster.line(x,h-1,x+w,h/2,color);raster.line(x,h-1,x-w,h/2,color);}
    if(!triangles_)return true;
    fenix::camera_t cam{};cam.focal_length=126*zoom*std::min(1.f,float(w)/h);cam.pos.z=-5;
    fenix::config_t cfg{};cfg.backface_culling=false;cfg.ambient=.64f;cfg.light={-1,1,-2};
    depth_.resize(size_t(w)*h);
    int requested=64;bool textured=false;
    for(auto& batch:batches_){
        for(size_t i=0;i<batch.source.size();++i){
            auto t=batch.source[i];for(auto* p:{&t.v0,&t.v1,&t.v2}){p->pos=sub(p->pos,center_);p->pos={p->pos.x*scale_,p->pos.y*scale_,p->pos.z*scale_};}
            batch.transformed[i]=t;
        }
        batch.prepared={batch.faces.data(),batch.faces.size()};
        fenix::model_t model{uint32_t(batch.transformed.size()),batch.transformed.data(),{}};model.trans.rotate={pitch,yaw,0};
        cfg.flat_shading=batch.material!=Crown;
        if(!fenix::fenix3d_prepare_model(cfg,w,h,model,cam,batch.prepared))return false;
        if(batch.material==Crown){
            textured=true;
            float loX=1e9f,loY=1e9f,hiX=-1e9f,hiY=-1e9f;
            for(size_t i=0;i<batch.prepared.count;++i)for(unsigned j=0;j<batch.faces[i].count;++j){auto q=batch.faces[i].points[j].pos;loX=std::min(loX,q.x);loY=std::min(loY,q.y);hiX=std::max(hiX,q.x);hiY=std::max(hiY,q.y);}
            while(requested<std::max(hiX-loX,hiY-loY)&&requested<1024)requested*=2;
        }
    }
    if(textured&&!texture_.texture(requested))return false;
    const auto& texels=texture_.texels();int resolution=texture_.texture_size();
    const fenix::texture_t crown{texels.data(),texels.size(),resolution,resolution};
    bool first=true;
    for(auto& batch:batches_){
        cfg.clear_depth=first;first=false;cfg.flat_shading=batch.material!=Crown;
        const fenix::texture_t flat{&colors[batch.material],1,1,1};
        if(!fenix::fenix3d_render_prepared(cfg,{pixels,size_t(stride)*h,w,h,stride},batch.prepared,
            batch.material==Crown?&crown:&flat,depth_.data(),depth_.size()))return false;
    }
    return true;
}

int View::pick(float x,float y)const{
    if(!triangles_)return -1;
    int selected=-1;float near=0;
    auto edge=[](V a,V b,float px,float py){return (b.x-a.x)*(py-a.y)-(b.y-a.y)*(px-a.x);};
    for(auto& batch:batches_)for(size_t i=0;i<batch.prepared.count;++i){
        auto& f=batch.faces[i];
        for(unsigned j=1;j+1<f.count;++j){
            V a=f.points[0].pos,b=f.points[j].pos,c=f.points[j+1].pos;float area=edge(a,b,c.x,c.y);
            if(std::abs(area)<1e-6f)continue;
            float u=edge(b,c,x,y)/area,v=edge(c,a,x,y)/area,w=1-u-v;
            if(u<0||v<0||w<0)continue;
            float z=u/a.z+v/b.z+w/c.z;if(z>near){near=z;selected=batch.body;}
        }
    }
    return selected;
}
}
