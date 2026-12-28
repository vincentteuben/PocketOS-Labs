// QUALITY uses FENIX's existing shared edge spans and perspective planes.
if(cfg.quality) {
    const auto& q=*cfg.quality;
    const float w0=q.affine?1.f:iz0,w1=q.affine?1.f:iz1,w2=q.affine?1.f:iz2;
    const auto make=[&](float a,float b,float c){return Plane(a*w0,b*w1,c*w2,gradient);};
    Plane u1=make(tf.v0.tc.u,tf.v1.tc.u,tf.v2.tc.u),v1=make(tf.v0.tc.v,tf.v1.tc.v,tf.v2.tc.v);
    Plane u2=make(q.vertices[0].u2,q.vertices[1].u2,q.vertices[2].u2);
    Plane v2=make(q.vertices[0].v2,q.vertices[1].v2,q.vertices[2].v2);
    Plane channels[]={
        make(q.vertices[0].color.r,q.vertices[1].color.r,q.vertices[2].color.r),
        make(q.vertices[0].color.g,q.vertices[1].color.g,q.vertices[2].color.g),
        make(q.vertices[0].color.b,q.vertices[1].color.b,q.vertices[2].color.b),
        make(q.vertices[0].color.a,q.vertices[1].color.a,q.vertices[2].color.a)};
    // Shadow projection is affine in world space; project once per vertex,
    // then perspective-correct the shadow coordinates with the same planes.
    quality::Vec3 sp[3]{};
    if(q.shadow)for(int j=0;j<3;++j)sp[j]=q.shadow->project(q.vertices[j].world);
    Plane shadow[]={make(sp[0][0],sp[1][0],sp[2][0]),
                    make(sp[0][1],sp[1][1],sp[2][1]),
                    make(sp[0][2],sp[1][2],sp[2][2])};
    Plane az(a.z,b.z,c.z,gradient);
    const bool layer2=q.combine!=quality::Combine::None&&q.textures[1].base.pixels;
    const bool layer1=q.textures[0].base.pixels;
    for(int y=minY;y<=maxY;++y) {
        const float py=y+.5f,dy=py-c.y;
        int first=minX,last=maxX;
        for(auto& edge:edges)edge.clip(py,first,last);
        if(first>last)continue;
        const size_t row=size_t(y-s.origin_y);
        auto* out=s.data+row*s.stride;auto* zs=depth?depth+row*s.width:nullptr;
        iz.set_row(dy);u1.set_row(dy);v1.set_row(dy);az.set_row(dy);
        if(layer2){u2.set_row(dy);v2.set_row(dy);}
        for(auto& p:channels)p.set_row(dy);
        if(q.shadow)for(auto& p:shadow)p.set_row(dy);
        // Select a mip from UV derivatives once per short span, not per texel.
        auto footprint=[&](const Plane& u,const Plane& v,const quality::Texture& t,float dx,float z) {
            const float den=q.affine?1.f:z;
            const float ux=(u.ddx-(q.affine?0.f:u.at(dx)*z*iz.ddx))*den*t.base.w;
            const float uy=(u.ddy-(q.affine?0.f:u.at(dx)*z*iz.ddy))*den*t.base.w;
            const float vx=(v.ddx-(q.affine?0.f:v.at(dx)*z*iz.ddx))*den*t.base.h;
            const float vy=(v.ddy-(q.affine?0.f:v.at(dx)*z*iz.ddy))*den*t.base.h;
            return std::max(std::abs(ux)+std::abs(vx),std::abs(uy)+std::abs(vy));
        };
        quality::Image im1{},im2{};
        for(int x=first;x<=last;++x) {
            const int i=x-s.origin_x;const float dx=x+.5f-c.x;
            const float z=q.affine?az.at(dx):z_at(dx),w=q.affine?1.f:z;
            if(x==first||(x&15)==0) {
                if(layer1)im1=quality::lod(q.textures[0],footprint(u1,v1,q.textures[0],dx,z));
                if(layer2)im2=quality::lod(q.textures[1],footprint(u2,v2,q.textures[1],dx,z));
            }
            if(zs&&z>zs[i])continue;
            quality::RGBA tint{channels[0].at(dx)*w,channels[1].at(dx)*w,
                               channels[2].at(dx)*w,channels[3].at(dx)*w};
            quality::RGBA pixel=layer1?quality::bilinear(im1,u1.at(dx)*w,v1.at(dx)*w,
                      q.textures[0].repeat_u,q.textures[0].repeat_v):quality::RGBA{};
            if(layer2)pixel=quality::combine(pixel,quality::bilinear(im2,u2.at(dx)*w,v2.at(dx)*w,
                      q.textures[1].repeat_u,q.textures[1].repeat_v),q.combine,tint.a);
            const float alpha=quality::clamp(pixel.a*(q.combine==quality::Combine::Alpha?1.f:tint.a));
            if(alpha<=(q.soft_cutout?.08f:cfg.alpha_cutoff))continue;
            const float visibility=q.shadow?q.shadow->visibility_projected({shadow[0].at(dx)*w,
                shadow[1].at(dx)*w,shadow[2].at(dx)*w}):1.f;
            const float lit=light/65536.f*(1.f-(1.f-visibility)*q.shadow_weight);
            pixel.r*=tint.r*lit;pixel.g*=tint.g*lit;pixel.b*=tint.b*lit;
            if(q.fog&&q.fog_end>q.fog_start) {
                const float f=quality::clamp((z-q.fog_start)/(q.fog_end-q.fog_start))*q.fog_max;
                pixel=quality::mix(pixel,q.fog_color,f);
            }
            if(cfg.blend||q.soft_cutout) {
                const auto old=quality::unpack(out[i]);
                if(cfg.additive){pixel.r=pixel.r*alpha+old.r;pixel.g=pixel.g*alpha+old.g;pixel.b=pixel.b*alpha+old.b;}
                else pixel=quality::mix(old,pixel,alpha);
            }
            out[i]=quality::pack(pixel);
            if(zs&&cfg.depth_write&&(!q.soft_cutout||alpha>=.5f))zs[i]=z;
        }
    }
    return true;
}
