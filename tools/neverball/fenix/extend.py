"""Generate a Labs-only FENIX variant from the pinned PocketOS source.

The original edge coverage, scan conversion, interpolation and depth buffer
remain FENIX. Add repeat/alpha/tint for Neverball materials; RC1 is not edited.
"""
from pathlib import Path
import shutil

def generate(core, output):
    graphics = output / "graphics"
    shutil.copytree(core / "src/graphics/fenix", graphics / "fenix", dirs_exist_ok=True)
    for name in ("engine_runtime.h", "rgb565_span.h"):
        shutil.copyfile(core / "src/graphics" / name, graphics / name)
    h = graphics / "fenix/fenix3d.h"
    c = graphics / "fenix/fenix3d.cpp"
    header = h.read_text()
    header = header.replace("int width,height;};", "int width,height;const uint8_t* alpha=nullptr;bool repeat_u=false,repeat_v=false;};")
    header = header.replace("int perspective_step=1;", """int perspective_step=1;
    // Labs material extension; default leaves the RC1 path untouched.
    bool material=false,depth_write=true,blend=true,additive=false;
    float red=1,green=1,blue=1,opacity=1,alpha_cutoff=0;""")
    h.write_text(header)
    cpp = c.read_text()
    marker = "    for(int y=minY;y<=maxY;++y){"
    assert cpp.count(marker) == 1
    cpp = cpp.replace(marker, """    // Neverball materials use FENIX's perspective planes and edge spans.
    if(cfg.material){
        const auto coord=[](float v,int size,bool repeat){
            if(repeat)v-=floorf(v);
            return int(clamp(v,0,1)*float(size-1));
        };
        for(int y=minY;y<=maxY;++y){
            const float py=y+.5f;
            int first=minX,last=maxX;
            for(auto& edge:edges)edge.clip(py,first,last);
            if(first>last)continue;
            const size_t row=size_t(y-s.origin_y);
            auto* out=s.data+row*s.stride;
            auto* zs=depth?depth+row*s.width:nullptr;
            iz.set_row(py-c.y);pu.set_row(py-c.y);pv.set_row(py-c.y);
            for(int x=first;x<=last;++x){
                const int i=x-s.origin_x;
                const float dx=x+.5f-c.x,z=z_at(dx);
                if(zs&&z>zs[i])continue;
                uint16_t raw=0xffff;
                float alpha=cfg.opacity;
                if(textured){
                    const size_t j=size_t(coord(pv.at(dx)*z,tex->height,tex->repeat_v))*tex->width+
                                   coord(pu.at(dx)*z,tex->width,tex->repeat_u);
                    raw=tex->data[j];
                    if(tex->alpha)alpha*=tex->alpha[j]/255.f;
                }
                if(alpha<=cfg.alpha_cutoff)continue;
                const auto lit=modulate_color(raw,light);
                float r=(lit>>11)*cfg.red,g=((lit>>5)&63)*cfg.green,b=(lit&31)*cfg.blue;
                if(cfg.blend){
                    const float keep=cfg.additive?1.f:1.f-alpha;
                    r=r*alpha+(out[i]>>11)*keep;
                    g=g*alpha+((out[i]>>5)&63)*keep;
                    b=b*alpha+(out[i]&31)*keep;
                }
                out[i]=uint16_t((int(clamp(r,0,31)+.5f)<<11)|(int(clamp(g,0,63)+.5f)<<5)|int(clamp(b,0,31)+.5f));
                if(zs&&cfg.depth_write)zs[i]=z;
            }
        }
        return true;
    }
""" + marker)
    c.write_text(cpp)
    return graphics / "fenix"
