// GRAVITOM - original procedural FENIX staircase and articulated robot
#include "render.h"

namespace gravitom {
namespace {
using Tri=fenix::triangle_face_t;
using Mesh=std::vector<Tri>;
fenix::vertex_3d_t fv(V p){return {p.x,p.y,p.z};}
void tri(Mesh& m,V a,V b,V c) {
    V n=unit(cross(b-a,c-a));
    if(length(n)<.5f)return;
    m.push_back({{fv(a),{0,0}},{fv(b),{0,0}},{fv(c),{0,0}},fv(n)});
}
void quad(Mesh& m,V a,V b,V c,V d){tri(m,a,b,c);tri(m,a,c,d);}
void box(Mesh& m,V a,V b){
    V p{a.x,a.y,a.z},q{b.x,a.y,a.z},r{b.x,b.y,a.z},s{a.x,b.y,a.z};
    V P{a.x,a.y,b.z},Q{b.x,a.y,b.z},R{b.x,b.y,b.z},S{a.x,b.y,b.z};
    quad(m,p,s,r,q);quad(m,P,Q,R,S);quad(m,p,P,S,s);quad(m,q,r,R,Q);
    quad(m,s,S,R,r);quad(m,p,q,Q,P);
}
// A circular arena made from flat-shaded FENIX triangles, no imported assets.
constexpr int RING_SEGMENTS=96;
V polar(float radius,float angle,float y){return {radius*std::cos(angle),y,ARENA_CENTER_Z+radius*std::sin(angle)};}
void ring_segment(Mesh& m,float inner,float outer,float y,float a,float b){
    // Tessellate broad moving panels along the rim rather than using a chord.
    int count=std::max(1,int(std::ceil((b-a)*RING_SEGMENTS/TAU-.001f)));
    for(int i=0;i<count;++i){
        float c=a+(b-a)*float(i)/count,d=a+(b-a)*float(i+1)/count;
        quad(m,polar(inner,c,y),polar(inner,d,y),polar(outer,d,y),polar(outer,c,y));
    }
}
void ring(Mesh& m,float inner,float outer,float y){
    for(int i=0;i<RING_SEGMENTS;++i)ring_segment(m,inner,outer,y,i*TAU/RING_SEGMENTS,(i+1)*TAU/RING_SEGMENTS);
}
void cylinder_wall(Mesh& m,float radius,float bottom,float top,bool inward=false){
    for(int i=0;i<RING_SEGMENTS;++i){
        float a=i*TAU/RING_SEGMENTS,b=(i+1)*TAU/RING_SEGMENTS;
        V p=polar(radius,a,bottom),q=polar(radius,b,bottom),r=polar(radius,b,top),s=polar(radius,a,top);
        if(inward)quad(m,p,q,r,s);else quad(m,p,s,r,q);
    }
}
constexpr uint16_t rgb(int r,int g,int b){return uint16_t(((r>>3)<<11)|((g>>2)<<5)|(b>>3));}
void sphere(Mesh& m,V center,float r,float sy=1){
    constexpr int N=14,M=8;
    auto vertex=[&](int i,int j){
        float a=float(i)*3.14159265f/M,b=float(j)*6.2831853f/N;
        return center+V{r*std::sin(a)*std::cos(b),r*sy*std::cos(a),r*std::sin(a)*std::sin(b)};
    };
    for(int i=0;i<M;++i)for(int j=0;j<N;++j)
        quad(m,vertex(i,j),vertex(i+1,j),vertex(i+1,j+1),vertex(i,j+1));
}
void shaft(Mesh& m,V a,V b,float r,float end_r) {
    V axis=unit(b-a),u=unit(cross(axis,std::abs(axis.y)>.9f?V{1,0,0}:V{0,1,0})),v=cross(axis,u);
    constexpr int N=8;
    for(int i=0;i<N;++i){
        float t=i*6.2831853f/N,s=(i+1)*6.2831853f/N;
        V x=u*std::cos(t)+v*std::sin(t),y=u*std::cos(s)+v*std::sin(s);
        quad(m,a+x*r,a+y*r,b+y*end_r,b+x*end_r);
        tri(m,a,a+y*r,a+x*r);
        if(end_r>0)tri(m,b,b+x*end_r,b+y*end_r);
    }
}
void shock_ring(Mesh& m,V center,float r,float width){
    constexpr int N=24;
    for(int k=0;k<N;++k){
        float a=k*TAU/N,b=(k+.84f)*TAU/N;
        auto at=[&](float radius,float angle){return center+V{radius*std::cos(angle),0,radius*std::sin(angle)};};
        quad(m,at(r,a),at(r,b),at(r+width,b),at(r+width,a));
    }
}

}

bool Renderer::draw(uint16_t* pixels,int w,int h,int stride,const Robot& physical,const View& view,float yaw,float pitch,bool arrow,bool dark,const Particles* particles,float phase,const Showtime* fx) {
    if(!pixels||w<=0||h<=0||stride<w)return false;
    for(auto& m:mesh_)m.clear();
    const Robot robot=fx?display_pose(physical,*fx):physical;
    // Central showpiece: dark steel frame, broad titanium steps, glowing risers.
    box(mesh_[0],{-HALF_WIDTH,0,-2},{HALF_WIDTH,TOP-.10f,0});
    box(mesh_[12],{-HALF_WIDTH,TOP-.10f,-2},{HALF_WIDTH,TOP,0});
    // Recessed launch platform inset and high-contrast landing edge.
    box(mesh_[16],{-1.42f,TOP+.002f,-1.80f},{1.42f,TOP+.013f,-.19f});
    for(int side:{-1,1}){
        float x=side*1.52f;
        box(mesh_[10],{x-.025f,TOP+.014f,-1.82f},{x+.025f,TOP+.025f,-.14f});
    }
    box(mesh_[10],{-1.52f,TOP+.014f,-1.84f},{1.52f,TOP+.025f,-1.79f});
    box(mesh_[13],{-1.55f,TOP+.012f,-.12f},{1.55f,TOP+.022f,-.075f});
    for(int i=0;i<STEPS;++i){
        float z=i*RUN, y=TOP-(i+1)*RISE;
        if(y>.08f){
            box(mesh_[0],{-HALF_WIDTH,0,z},{HALF_WIDTH,y-.08f,z+RUN});
            box(mesh_[12],{-HALF_WIDTH,y-.08f,z},{HALF_WIDTH,y,z+RUN});
        }
        // Broad brushed-titanium tread, dark inset grip and lit edge.
        box(mesh_[12],{-HALF_WIDTH,y+.003f,z+.015f},{HALF_WIDTH,y+.018f,z+RUN-.025f});
        box(mesh_[16],{-1.28f,y+.020f,z+.22f},{1.28f,y+.025f,z+.37f});
        box(mesh_[13],{-HALF_WIDTH,y+.018f,z+RUN-.070f},{HALF_WIDTH,y+.033f,z+RUN-.015f});
        // Each riser has a deep blue housing, cyan strip and red end lights.
        box(mesh_[19],{-1.48f,y+.075f,z+.002f},{1.48f,y+.210f,z+.021f});
        // The contacted tread lights up locally and fades, not a global flash.
        const bool hot=fx&&fx->treads[i]>.12f;
        box(mesh_[hot?27:10],{-1.34f,y+.105f,z+.024f},{1.34f,y+.178f,z+.040f});
        if(hot)box(mesh_[27],{-1.4f,y+.034f,z+RUN-.080f},{1.4f,y+.048f,z+RUN-.012f});
        for(int side:{-1,1}){
            float x=side*1.45f;
            box(mesh_[17],{x-.075f,y+.105f,z+.021f},{x+.075f,y+.178f,z+.045f});
        }
    }
    // Thick stringers & angular cladding on both sides: make the stairs read as a machine.
    for(int side:{-1,1}){
        float x=side*(HALF_WIDTH+.009f),o=side*(HALF_WIDTH+.025f);
        quad(mesh_[24],{x,.22f,-1.83f},{x,.22f,5.25f},{x,.55f,5.25f},{x,3.35f,-1.83f});
        quad(mesh_[19],{o,3.19f,-1.83f},{o,.45f,5.22f},{o,.32f,5.15f},{o,2.96f,-1.83f});
        quad(mesh_[10],{o+side*.009f,3.20f,-1.83f},{o+side*.009f,.46f,5.22f},{o+side*.009f,.40f,5.21f},{o+side*.009f,3.12f,-1.83f});
        quad(mesh_[17],{o+side*.011f,.25f,-1.83f},{o+side*.011f,.25f,3.45f},{o+side*.011f,.32f,3.62f},{o+side*.011f,.32f,-1.83f});
        // Faceted vertical support details at the high end of the stringer.
        for(int k=0;k<4;++k){
            float z=-1.52f+k*.33f;
            quad(mesh_[9],{o+side*.014f,.50f,z},{o+side*.014f,1.10f,z+.52f},{o+side*.014f,1.25f,z+.52f},{o+side*.014f,.64f,z});
        }
        box(mesh_[16],{std::min(x,x+side*.12f),.005f,-2},{std::max(x,x+side*.12f),.17f,(STEPS-1)*RUN});
    }
    // Circular base, recessed event floor, concentric stepped perimeter.
    ring(mesh_[2],0.f,7.85f,-.025f);
    ring(mesh_[11],5.65f,7.83f,-.015f);
    ring(mesh_[8],7.85f,8.35f,.13f);
    cylinder_wall(mesh_[16],7.85f,-.025f,.13f,true);
    ring(mesh_[9],8.35f,8.85f,.40f);
    cylinder_wall(mesh_[14],8.35f,.13f,.40f,true);
    ring(mesh_[8],8.85f,9.40f,.69f);
    cylinder_wall(mesh_[14],8.85f,.40f,.69f,true);
    cylinder_wall(mesh_[8],9.40f,-.45f,.69f);
    ring(mesh_[14],9.42f,ARENA_RADIUS,-.32f);
    cylinder_wall(mesh_[14],ARENA_RADIUS,-.54f,-.32f);
    // Two counter-rotating rings of coloured panels. Soft pulses, not strobes.
    // Each coloured panel has dark spill, saturated face and a thin bright edge.
    const auto lights=arena_lights(phase);
    ring(mesh_[19],9.19f,9.34f,.701f);
    ring(mesh_[18],7.85f,7.99f,.141f);
    ring(mesh_[9],5.63f,5.67f,-.003f);
    ring(mesh_[9],7.12f,7.15f,-.002f);
    for(int k=0;k<12;++k){
        float a=k*TAU/12+lights.outer_angle;
        bool red=k%2;
        int dim=red?18:19, lit=red?17:10;
        ring_segment(mesh_[dim],8.94f,9.34f,.710f,a+.014f,a+.45f);
        ring_segment(mesh_[lit],9.02f,9.27f,.722f,a+.035f,a+.43f);
        ring_segment(mesh_[lit],9.30f,9.34f,.731f,a+.022f,a+.44f);
        float b=k*TAU/12+lights.middle_angle;
        ring_segment(mesh_[dim],8.40f,8.81f,.411f,b+.03f,b+.43f);
        ring_segment(mesh_[lit],8.47f,8.74f,.425f,b+.06f,b+.40f);
        ring_segment(mesh_[lit],8.77f,8.81f,.431f,b+.04f,b+.42f);
        // Moving inner floor arcs, thin enough to leave the stairs as the focus.
        float c=k*TAU/12+lights.inner_angle;
        ring_segment(mesh_[dim],7.27f,7.76f,-.001f,c+.04f,c+.45f);
        ring_segment(mesh_[lit],7.72f,7.79f,.003f,c+.06f,c+.43f);
    }
    // Launch and landing zone deck markings, geometric rather than text.
    for(int side:{-1,1}){
        float x=side*2.15f;
        for(int i=0;i<10;++i){
            float z=-2.7f+i*.91f;
            box(mesh_[26],{x-.045f,.004f,z},{x+.045f,.009f,z+.50f});
        }
    }
    for(int i=0;i<10;++i){
        float x=-2.15f+i*.45f;
        box(mesh_[26],{x,.004f,6.53f},{x+.25f,.010f,6.62f});
        box(mesh_[26],{x,.004f,-2.67f},{x+.25f,.010f,-2.58f});
    }
    for(const auto& n:robot.nodes) {
        V p=n.p; float floor=Robot::floor_at(p.x,p.z);
        if(p.y-floor<1.6f) {
            float r=n.radius*(1.1f+.18f*(p.y-floor));
            V a{p.x-r,floor+.022f,p.z-r},b{p.x+r,floor+.022f,p.z+r};
            quad(mesh_[1],a,{a.x,a.y,b.z},b,{b.x,b.y,a.z});
        }
    }
    for(const auto& l:robot.links) if(l.visible) {
        V a=robot.nodes[l.a].p,b=robot.nodes[l.b].p;
        shaft(mesh_[3],mix(a,b,.12f),mix(a,b,.88f),l.radius,l.radius*.83f);
    }
    for(int i=0;i<Count;++i) {
        const auto& n=robot.nodes[i];
        int material=(i==Head||i==Chest||i==Pelvis)?3:22;
        if(i==LFoot||i==RFoot)material=20;
        // Crash-test joints light up when their cartoon damage threshold is crossed.
        if(n.damage>=BREAK_DAMAGE)material=6;
        if(fx&&fx->finale>0&&n.damage>=BREAK_DAMAGE&&fx->finale<1.1f){
            const float size=n.radius*(1.15f+.55f*std::min(1.f,fx->finale));
            shock_ring(mesh_[27],n.p+V{0,.025f,0},size,.027f);
        }
        sphere(mesh_[material],n.p,n.radius,i==Head?1.06f:1.f);
    }
    // Eye sockets track head/torso orientation; bold blue aiming arrow.
    V head=robot.nodes[Head].p;
    V forward=unit(cross(robot.nodes[RShoulder].p-robot.nodes[LShoulder].p,robot.nodes[Head].p-robot.nodes[Chest].p));
    V right=unit(robot.nodes[RShoulder].p-robot.nodes[LShoulder].p);
    for(float side:{-.085f,.085f})sphere(mesh_[20],head+forward*.198f+right*side+V{0,.032f,0},.054f);
    // White chest and eye highlights complement soft grey mechanical joints.
    for(float side:{-.085f,.085f})sphere(mesh_[21],head+forward*.237f+right*side+V{0,.052f,0},.021f);
    V chest=robot.nodes[Chest].p;
    shaft(mesh_[21],chest+forward*.248f-right*.075f,chest+forward*.248f+right*.075f,.038f,.038f);
    for(int i:{LShoulder,RShoulder})sphere(mesh_[21],robot.nodes[i].p+forward*.095f,.055f);
    if(arrow){
        Target target=fx?fx->target:TargetTorso;
        float offset=target==TargetHead||target==TargetTorso?.25f:.14f;
        V d=Robot::direction(yaw,pitch),tip=robot.target_point(target)-d*offset,tail=tip-d*1.52f;
        shaft(mesh_[5],tail,tip-d*.46f,.11f,.11f);
        shaft(mesh_[5],tip-d*.46f,tip,.30f,0);
        if(fx){
            // A small light packet races along the original arrow, toward
            // the selected impact point. The arrow does not change physics.
            const float pos=std::fmod(fx->time*(.8f+1.5f*fx->power),1.f);
            V a=mix(tail,tip-d*.52f,pos);
            shaft(mesh_[28],a,a+d*.075f,.125f,.125f);
            if(fx->power>.85f)shaft(mesh_[28],tip-d*.52f,tip-d*.47f,.17f,.17f);
        }
    }
    if(particles)for(const auto& particle:*particles){
        if(particle.life<=0)continue;
        float r=.035f+.045f*std::min(1.f,particle.life/.35f);
        // Small tapered streaks make actual contact debris read as motion.
        if(fx&&length(particle.velocity)>.1f)
            shaft(mesh_[7],particle.p-particle.velocity*.07f,particle.p,r*.45f,r);
        else box(mesh_[7],particle.p-V{r,r,r},particle.p+V{r,r,r});
    }
    if(fx){
        // Energy gathers at the launch platform, then radiates at each
        // physical impact. Limited wave slots, no geometry on the input layer.
        if(fx->idle&&(fx->aim||fx->charge>0)){
            float p=.5f+.5f*std::sin(fx->time*5.f);
            float r=.57f+.14f*p+.32f*fx->charge;
            shock_ring(mesh_[28],{0,TOP+.04f,-.58f},r,.035f+.035f*fx->power);
            if(fx->charge>.08f)shock_ring(mesh_[29],{0,TOP+.045f,-.58f},r+.20f,.06f);
        }
        for(const auto& wave:fx->waves){
            if(wave.life<=0)continue;
            const float progress=1-wave.life/.64f;
            float radius=.12f+progress*(.75f+1.6f*wave.strength);
            float width=.08f*(1-progress)+.014f;
            shock_ring(mesh_[wave.fracture?27:28],wave.at+V{0,.07f+progress*.10f,0},radius,width);
        }
    }
    // Interpolate complete eye and look-at vectors, rather than snapping Euler angles.
    V eye=view.eye,at=view.at;
    V z=unit(at-eye),x=unit(cross({0,1,0},z)),y=cross(z,x);
    auto transform=[&](fenix::vertex_3d_t p,bool normal){
        V v{p.x,p.y,p.z}; if(!normal)v=v-eye;
        return fenix::vertex_3d_t{dot(v,x),dot(v,y),dot(v,z)};
    };
    for(auto& m:mesh_)for(auto& t:m){
        t.v0.pos=transform(t.v0.pos,false);t.v1.pos=transform(t.v1.pos,false);t.v2.pos=transform(t.v2.pos,false);
        t.normal=transform(t.normal,true);
    }
    std::fill_n(pixels,size_t(stride)*h,dark?rgb(5,15,28):rgb(218,229,238));
    depth_.resize(size_t(w)*h);
    const float pulse=lights.pulse;
    uint16_t colors[]={rgb(57,69,87),rgb(27,39,55),rgb(31,43,61),0x259f,rgb(185,196,207),0x259f,0xf9a4,0xff45,
        rgb(36,48,68),rgb(78,100,121),rgb(38+int(26*pulse),170+int(60*pulse),250),rgb(41,52,75),rgb(162,183,201),rgb(212,230,240),
        rgb(20,30,45),rgb(207,163,74),rgb(46,58,77),rgb(242,42+int(22*(1-pulse)),72+int(34*(1-pulse))),
        rgb(117,28,63),rgb(25,65,123),rgb(15,24,32),rgb(232,240,247),rgb(185,196,207),rgb(104,201,253),
        rgb(24,37,55),rgb(161,36,66),rgb(104,141,178),
        rgb(255,152,57),rgb(120,235,255),rgb(245,248,255)};
    if(fx){
        // Warm highlights remain visibly coloured in both themes. A smooth
        // mix adds impact feedback without full-screen flashing.
        const float hit=std::clamp(fx->impact_flash,0.f,1.f);
        colors[6]=rgb(245,42+int(70*hit),53+int(30*hit));
        colors[5]=rgb(24+int(42*fx->power),130+int(65*fx->power),255);
    }
    if(!dark){
        // Light-theme architecture: pale aluminium arena, distinct steel staircase.
        // Keep the saturated red/blue safety lights and PocketOS character palette.
        colors[0]=rgb(86,106,128);colors[1]=rgb(93,111,132);colors[2]=rgb(178,198,213);
        colors[8]=rgb(143,161,178);colors[9]=rgb(104,126,150);colors[11]=rgb(156,180,200);
        colors[12]=rgb(193,210,226);colors[13]=rgb(224,236,245);colors[14]=rgb(88,109,130);
        colors[16]=rgb(67,89,113);colors[18]=rgb(157,57,79);colors[19]=rgb(50,103,159);
        colors[24]=rgb(55,76,99);colors[26]=rgb(87,111,142);
        colors[10]=rgb(15+int(16*pulse),132+int(53*pulse),231);
        colors[17]=rgb(222,31+int(26*(1-pulse)),66+int(26*(1-pulse)));
    }
    fenix::camera_t cam{};cam.pos={0,0,0};cam.focal_length=view.focal;
    fenix::config_t cfg{};cfg.backface_culling=false;cfg.ambient=.70f;
    cfg.light=transform({-.8f,1,-.6f},true);
    for(unsigned i=0;i<mesh_.size();++i){
        auto& m=mesh_[i];if(m.empty())continue;
        cfg.clear_depth=i==0;
        const fenix::texture_t tex{&colors[i],1,1,1};
        if(!fenix::fenix3d_render_model(cfg,{pixels,size_t(stride)*h,w,h,stride},
            {uint32_t(m.size()),m.data(),{}},&tex,cam,depth_.data(),depth_.size()))return false;
    }
    return true;
}
}
