"""Add optional FENIX quality features to the disposable STK-only renderer.

The pinned PocketOS source and the shared Neverball adapter are not edited.
FAST keeps every pixel: its scan conversion only gains a copy for plain pixels.
"""
from pathlib import Path
import shutil
import sys

fenix, shared = (Path(arg).resolve() for arg in sys.argv[1:])
here = Path(__file__).parent

def edit(text, before, after):
    if text.count(before) != 1:
        raise RuntimeError(f"Unexpected pinned source: {before[:80]}")
    return text.replace(before, after)

h = fenix/"fenix3d.h"
s = h.read_text()
s = edit(s, "namespace fenix {", '#include "fenix_quality.h"\nnamespace fenix {')
s = edit(s, "float red=1,green=1,blue=1,opacity=1,alpha_cutoff=0;",
         "float red=1,green=1,blue=1,opacity=1,alpha_cutoff=0;\n    const quality::Triangle* quality=nullptr;")
h.write_text(s)
c = fenix/"fenix3d.cpp"
s = c.read_text()
s = edit(s, "    if(cfg.material){", '#include "quality_span.inc"\n    if(cfg.material){')
# FAST: an opaque, untinted pixel is a copy. Blending and tinting it gives
# the same RGB565 value, so only the arithmetic is skipped.
s = edit(s, "        const auto coord=[](float v,int size,bool repeat){",
         """        const bool copy=!cfg.blend&&light==65536&&cfg.red==1&&cfg.green==1&&cfg.blue==1;
        const auto coord=[](float v,int size,bool repeat){""")
s = edit(s, "                if(alpha<=cfg.alpha_cutoff)continue;\n                const auto lit",
         """                if(alpha<=cfg.alpha_cutoff)continue;
                if(copy){out[i]=raw;if(zs&&cfg.depth_write)zs[i]=z;continue;}
                const auto lit""")
c.write_text(s)
for name in ("fenix_quality.h","quality_span.inc"):
    shutil.copyfile(here/name,fenix/name)

# The shared adapter is copied, not modified. Reuse its homogeneous clipping,
# submission, GL-compatible input and RGB565 presentation for both profiles.
s = shared.read_text()
s = edit(s, '#include "adapter.h"', '#include "adapter.h"\n#include "stk_adapter.h"')
s = edit(s, "    std::vector<uint8_t> alpha;\n};", """    std::vector<uint8_t> alpha;
    std::vector<fenix::quality::Level> mips;
    bool mip_ready=false;
    fenix::quality::Texture quality_view() {
        fenix::quality::Image base{pixels.data(),alpha.empty()?nullptr:alpha.data(),w,h};
        if(!mip_ready){mips=fenix::quality::mip_chain(base);mip_ready=true;}
        return {base,&mips,u,v};
    }
};""")
s = edit(s, "unsigned frames=0,triangles=0,submitted=0;", """unsigned frames=0,triangles=0,submitted=0;
#include "quality_state.inc"
""")
s = edit(s, "struct Vertex { Vec p,t,c; };", "struct Vertex { Vec p,t,c,t2{},world{}; };")
s = edit(s, """    return {transform(m,read(vertices,i)), transform(tx.back(),read(uv,i)),
            enabled[GL_COLOR_ARRAY]?read(colors,i,tint):tint};""", """    Vertex out{transform(m,read(vertices,i)), transform(tx.back(),read(uv,i)),
            enabled[GL_COLOR_ARRAY]?read(colors,i,tint):tint};
    if(qdraw.enabled){
        out.world=transform(qworld,read(vertices,i));
        out.t2=transform(qtex2,read(quv2,i));
    }
    return out;""")
s = edit(s, "r.c[i]=a.c[i]+(b.c[i]-a.c[i])*k;", """r.c[i]=a.c[i]+(b.c[i]-a.c[i])*k;
        if(qdraw.enabled){r.t2[i]=a.t2[i]+(b.t2[i]-a.t2[i])*k;r.world[i]=a.world[i]+(b.world[i]-a.world[i])*k;}""")
s = edit(s, "    // Homogeneous clipping keeps off-screen and near-plane geometry bounded.", """    if(qdraw.enabled&&qdraw.cast_shadow) {
        auto it=textures.find(texture);
        fenix::quality::Texture cut{};
        if(enabled[GL_ALPHA_TEST]&&it!=textures.end())cut=it->second.quality_view();
        if(qnext.insert(world3(a.world),world3(b.world),world3(c.world),
            cut.base.pixels?&cut:nullptr,{a.t[0],a.t[1],b.t[0],b.t[1],c.t[0],c.t[1]}))++qstats.casters;
    }
    // Homogeneous clipping keeps off-screen and near-plane geometry bounded.""")
s = edit(s, "    cfg.show_textures=material!=nullptr;", """    cfg.show_textures=material!=nullptr;
    fenix::quality::Triangle quality;
    if(qdraw.enabled){
        quality.affine=!perspective;
        quality.soft_cutout=qdraw.soft_cutout;
        quality.combine=static_cast<fenix::quality::Combine>(qdraw.combine);
        if(material)quality.textures[0]=t->second.quality_view();
        auto t2=textures.find(qdraw.texture2);
        if(t2!=textures.end()){
            quality.textures[1]=t2->second.quality_view();
            quality.textures[1].repeat_u=qdraw.repeat2u;
            quality.textures[1].repeat_v=qdraw.repeat2v;
        }
        quality.shadow=qdraw.receive_shadow&&qprev.ready?&qprev:nullptr;
        quality.shadow_weight=qdraw.shadow_weight;
        quality.fog=qdraw.fog&&perspective;
        quality.fog_start=qdraw.fog_start;quality.fog_end=qdraw.fog_end;
        quality.fog_color={qdraw.fog_color[0],qdraw.fog_color[1],qdraw.fog_color[2],1};
        cfg.quality=&quality;
    }""")
s = edit(s, "        fenix::prepared_model_t model{&face,1,1,width,height};", """        if(qdraw.enabled){
            const Vertex* points[]={&x[0],&x[i],&x[i+1]};
            for(int j=0;j<3;++j) {
                const auto& v=*points[j];
                quality.vertices[j]={{v.c[0],v.c[1],v.c[2],v.c[3]},v.t2[0],v.t2[1],world3(v.world)};
            }
            ++qstats.triangles;
            if(quality.textures[0].base.pixels)++qstats.filtered;
            if(quality.textures[1].base.pixels)++qstats.multitextured;
            if(quality.shadow)++qstats.receivers;
            if(quality.fog)++qstats.fogged;
            if(qdraw.lit)++qstats.lit;
        }
        fenix::prepared_model_t model{&face,1,1,width,height};""")
s = edit(s, "    auto& t=textures[texture];t.w=w;t.h=h;t.pixels.resize(size_t(w)*h);t.alpha.clear();",
         "    auto& t=textures[texture];t.w=w;t.h=h;t.pixels.resize(size_t(w)*h);t.alpha.clear();t.mips.clear();t.mip_ready=false;")
s = edit(s, "unsigned triangle_count),{", "unsigned triangle_count,unsigned profile,unsigned filtered,unsigned lit,unsigned casters,unsigned receivers,unsigned layers,unsigned fogged,unsigned aa),{")
s = edit(s, 'renderer:"FENIX RGB565"};', 'renderer:"FENIX RGB565",profile,filtered,lit,casters,receivers,layers,fogged,aa};')
s = edit(s, "present_canvas(pixels.data(),width,height,frames,triangles);",
         "present_canvas(pixels.data(),width,height,frames,triangles,qmode,qstats.filtered,qstats.lit,qstats.casters,qstats.receivers,qstats.multitextured,qstats.fogged,qstats.aa);")
s = edit(s, "void nb_fenix_reset(){", "void nb_fenix_reset(){qdraw={};qprev.ready=qnext.ready=false;qstats={};")
# Same pixels, less work. These edits only skip or reuse calculations.
# 1. A triangle fully outside one plane, or fully inside and facing away, is
#    dropped before clipping. Fully visible triangles do not enter the clipper.
#    Shadow casters were already recorded, so shadows do not change.
s = edit(s, "    // Homogeneous clipping keeps off-screen and near-plane geometry bounded.\n",
         """    unsigned oa=0,ob=0,oc=0;
    for(int k=0;k<6;++k){
        oa|=unsigned(!(plane(a,k)>=0))<<k;
        ob|=unsigned(!(plane(b,k)>=0))<<k;
        oc|=unsigned(!(plane(c,k)>=0))<<k;
    }
    if(oa&ob&oc)return;
    const bool inside=!(oa|ob|oc);
    if(inside&&enabled[GL_CULL_FACE]&&a.p[3]>0&&b.p[3]>0&&c.p[3]>0) {
        // The same screen positions and area as the test after clipping.
        const auto sx=[](const Vertex& v){return (v.p[0]/v.p[3]+1)*width*.5f;};
        const auto sy=[](const Vertex& v){return (1-v.p[1]/v.p[3])*height*.5f;};
        const float px=sx(a),py=sy(a);
        const float area=(sx(b)-px)*(sy(c)-py)-(sy(b)-py)*(sx(c)-px);
        const bool facing=front==GL_CCW?area<0:area>0;
        if((cull==GL_BACK&&!facing)||(cull==GL_FRONT&&facing))return;
    }
    // Homogeneous clipping keeps off-screen and near-plane geometry bounded.
""")
s = edit(s, "std::array<Vertex,12> x{},y{}; x[0]=a;", "std::array<Vertex,12> x,y; x[0]=a;")
s = edit(s, "for(int k=0;k<6&&count>=3;++k){", "for(int k=0;k<6&&count>=3&&!inside;++k){")
s = edit(s, "        x=y;count=n;", "        std::copy_n(y.begin(),n,x.begin());count=n;")
# 2. Triangles share corners: transform each referenced vertex once per draw.
s = edit(s, "    auto emit=[&](int a,int b,int c){triangle(vertex(index(a),m),vertex(index(b),m),vertex(index(c),m),perspective);};",
         """    static std::vector<Vertex> cache;
    static std::vector<unsigned> stamps;
    static unsigned stamp=0;
    unsigned top=0;
    for(int i=0;i<count;++i)top=std::max(top,unsigned(index(i)));
    if(top>=1000000)return; // The driver already rejects larger meshes.
    if(cache.size()<=top){cache.resize(top+1);stamps.resize(top+1);}
    if(!++stamp){std::fill(stamps.begin(),stamps.end(),0u);stamp=1;}
    for(int i=0;i<count;++i) {
        const unsigned k=index(i);
        if(stamps[k]!=stamp){stamps[k]=stamp;cache[k]=vertex(k,m);}
    }
    auto emit=[&](int a,int b,int c){triangle(cache[index(a)],cache[index(b)],cache[index(c)],perspective);};""")
# 3. RGB565 has 65,536 colors: look the canvas color up instead of dividing.
s = edit(s, "const dst=Module.fenixImage.data,src=HEAPU16,base=data>>>1;",
         """if(!Module.fenixColors) {
            const table=Module.fenixColors=new Uint32Array(65536);
            for(let p=0;p<65536;p++)
                table[p]=(255<<24)|(((p&31)*255/31)<<16)|((((p>>>5)&63)*255/63)<<8)|((p>>>11)*255/31);
        }
        const dst=new Uint32Array(Module.fenixImage.data.buffer),src=HEAPU16,base=data>>>1,colors=Module.fenixColors;""")
s = edit(s, "for(let i=0,j=0;i<w*h;i++,j+=4){const p=src[base+i];dst[j]=((p>>>11)*255/31)|0;dst[j+1]=(((p>>>5)&63)*255/63)|0;dst[j+2]=((p&31)*255/31)|0;dst[j+3]=255;}",
         "for(let i=0;i<w*h;i++)dst[i]=colors[src[base+i]];")
(fenix/"stk_quality_adapter.inc").write_text(s)
shutil.copyfile(here/"quality_state.inc",fenix/"quality_state.inc")
