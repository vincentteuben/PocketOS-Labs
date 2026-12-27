// PocketOS Labs - fixed-function Neverball submission to FENIX.
// No OpenGL implementation or GPU context is linked by this adapter.
#include "gl_names.h"
#include <GL/gl.h>
#include "adapter.h"
#include "fenix3d.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <vector>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace {
using Mat = std::array<float,16>;
using Vec = std::array<float,4>;
Mat identity() { return {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}; }
Mat multiply(const Mat& a,const Mat& b) {
    Mat m{};
    for(int c=0;c<4;++c)for(int r=0;r<4;++r)for(int k=0;k<4;++k)
        m[4*c+r]+=a[4*k+r]*b[4*c+k];
    return m;
}
Vec transform(const Mat& m,const Vec& v) {
    Vec p{};
    for(int r=0;r<4;++r)for(int k=0;k<4;++k)p[r]+=m[4*k+r]*v[k];
    return p;
}
std::vector<Mat> mv{identity()},pr{identity()},tx{identity()};
GLenum matrix=GL_MODELVIEW;
std::vector<Mat>& stack() { return matrix==GL_PROJECTION?pr:matrix==GL_TEXTURE?tx:mv; }
std::map<GLuint,std::vector<uint8_t>> buffers;
struct Texture {
    int w=0,h=0; bool u=true,v=true;
    std::vector<uint16_t> pixels;
    std::vector<uint8_t> alpha;
};
std::map<GLuint,Texture> textures;
GLuint next_id=1,array_buffer=0,index_buffer=0,texture=0;
struct Array { GLint n=0;GLenum type=GL_FLOAT;GLsizei stride=0;const void* ptr=nullptr;GLuint buffer=0; };
Array vertices,uv,colors,normals;
std::map<GLenum,bool> enabled;
Vec tint{1,1,1,1},diffuse{1,1,1,1};
uint16_t clear=0;
bool depth_write=true,color_write=true,additive=false;
GLenum cull=GL_BACK,front=GL_CCW,alpha_func=GL_ALWAYS;
float alpha_ref=0;
int width=640,height=480;
std::vector<uint16_t> pixels(size_t(width)*height);
std::vector<float> depths(size_t(width)*height,std::numeric_limits<float>::max());
unsigned frames=0,triangles=0,submitted=0;
GLuint& binding(GLenum target){return target==GL_ELEMENT_ARRAY_BUFFER?index_buffer:array_buffer;}
uint16_t rgb(float r,float g,float b) {
    auto u=[](float f,int n){return unsigned(std::clamp(f,0.f,1.f)*n+.5f);};
    return uint16_t((u(r,31)<<11)|(u(g,63)<<5)|u(b,31));
}
size_t scalar_size(GLenum type){return type==GL_FLOAT?4:type==GL_SHORT||type==GL_UNSIGNED_SHORT?2:1;}
Vec read(const Array& a,unsigned i,Vec fallback={0,0,0,1}) {
    if(!a.n)return fallback;
    size_t sz=scalar_size(a.type),off=size_t(i)*(a.stride?a.stride:a.n*sz);
    const uint8_t* p;
    if(a.buffer){
        auto it=buffers.find(a.buffer);if(it==buffers.end())return fallback;
        off+=reinterpret_cast<uintptr_t>(a.ptr);
        if(off>it->second.size()||size_t(a.n)*sz>it->second.size()-off)return fallback;
        p=it->second.data()+off;
    }else{if(!a.ptr)return fallback;p=static_cast<const uint8_t*>(a.ptr)+off;}
    for(int j=0;j<a.n&&j<4;++j){
        if(a.type==GL_FLOAT)std::memcpy(&fallback[j],p+j*sz,4);
        else if(a.type==GL_SHORT){int16_t v;std::memcpy(&v,p+j*sz,2);fallback[j]=v;}
        else if(a.type==GL_UNSIGNED_BYTE)fallback[j]=p[j]/255.f;
    }
    return fallback;
}
struct Vertex { Vec p,t,c; };
Vertex vertex(unsigned i,const Mat& m) {
    return {transform(m,read(vertices,i)), transform(tx.back(),read(uv,i)),
            enabled[GL_COLOR_ARRAY]?read(colors,i,tint):tint};
}
Vertex mix(const Vertex& a,const Vertex& b,float k) {
    Vertex r;
    for(int i=0;i<4;++i){r.p[i]=a.p[i]+(b.p[i]-a.p[i])*k;r.t[i]=a.t[i]+(b.t[i]-a.t[i])*k;r.c[i]=a.c[i]+(b.c[i]-a.c[i])*k;}
    return r;
}
float plane(const Vertex& v,int k){return v.p[3]+(k%2?-1.f:1.f)*v.p[k/2];}

void triangle(const Vertex& a,const Vertex& b,const Vertex& c,bool perspective) {
    // Homogeneous clipping keeps off-screen and near-plane geometry bounded.
    std::array<Vertex,12> x{},y{}; x[0]=a;x[1]=b;x[2]=c;int count=3;
    for(int k=0;k<6&&count>=3;++k){
        int n=0;
        for(int i=0;i<count;++i){
            const auto& u=x[i];const auto& v=x[(i+1)%count];float du=plane(u,k),dv=plane(v,k);
            if(du>=0)y[n++]=u;
            if((du>=0)!=(dv>=0))y[n++]=mix(u,v,du/(du-dv));
        }
        x=y;count=n;
    }
    if(count<3)return;
    fenix::prepared_face_t face{};face.count=3;face.light=65536;
    fenix::surface_t surface{pixels.data(),pixels.size(),width,height,width};
    fenix::config_t cfg{};cfg.clear_depth=false;cfg.material=true;
    cfg.depth_write=depth_write;cfg.blend=enabled[GL_BLEND];cfg.additive=additive;
    cfg.alpha_cutoff=enabled[GL_ALPHA_TEST]&&alpha_func!=GL_ALWAYS?alpha_ref:0;
    fenix::texture_t tex{};const fenix::texture_t* material=nullptr;
    auto t=textures.find(texture);
    if(enabled[GL_TEXTURE_2D]&&t!=textures.end()&&t->second.w&&t->second.h){
        const auto& item=t->second;tex={item.pixels.data(),item.pixels.size(),item.w,item.h,item.alpha.empty()?nullptr:item.alpha.data(),item.u,item.v};material=&tex;
    }
    cfg.show_textures=material!=nullptr;
    auto project=[&](const Vertex& v){
        const float w=v.p[3];
        return fenix::triangle_point_t{{(v.p[0]/w+1)*width*.5f,(1-v.p[1]/w)*height*.5f,perspective?w:2.f+v.p[2]/w},{v.t[0],v.t[1]}};
    };
    for(int i=1;i+1<count;++i){
        if(x[0].p[3]<=0||x[i].p[3]<=0||x[i+1].p[3]<=0)continue;
        face.points[0]=project(x[0]);face.points[1]=project(x[i]);face.points[2]=project(x[i+1]);
        auto p=face.points[0].pos,q=face.points[1].pos,r=face.points[2].pos;
        const float area=(q.x-p.x)*(r.y-p.y)-(q.y-p.y)*(r.x-p.x);
        if(!std::isfinite(area)||area==0)continue;
        const bool facing=front==GL_CCW?area<0:area>0;
        if(enabled[GL_CULL_FACE]&&((cull==GL_BACK&&!facing)||(cull==GL_FRONT&&facing)))continue;
        face.min_y=std::min({p.y,q.y,r.y});face.max_y=std::max({p.y,q.y,r.y});
        Vec col{};for(int j=0;j<4;++j)col[j]=(x[0].c[j]+x[i].c[j]+x[i+1].c[j])/3;
        if(enabled[GL_LIGHTING]&&!enabled[GL_COLOR_MATERIAL])for(int j=0;j<4;++j)col[j]*=diffuse[j];
        cfg.red=col[0];cfg.green=col[1];cfg.blue=col[2];cfg.opacity=col[3];
        if(enabled[GL_LIGHTING]){
            // Low-cost directional shade based on the submitted face.
            cfg.red*=.9f;cfg.green*=.9f;cfg.blue*=.9f;
        }
        fenix::prepared_model_t model{&face,1,1,width,height};
        if(color_write&&fenix::fenix3d_render_prepared(cfg,surface,model,material,
            enabled[GL_DEPTH_TEST]?depths.data():nullptr,depths.size()))++submitted;
    }
}
template<class Index> void draw(GLenum mode,int count,Index index){
    if(count<3||!enabled[GL_VERTEX_ARRAY]||count>1000000)return;
    Mat m=multiply(pr.back(),mv.back());
    const bool perspective=std::abs(pr.back()[15])<.001f;
    auto emit=[&](int a,int b,int c){triangle(vertex(index(a),m),vertex(index(b),m),vertex(index(c),m),perspective);};
    switch(mode){
        case GL_TRIANGLES:for(int i=0;i+2<count;i+=3)emit(i,i+1,i+2);break;
        case GL_TRIANGLE_STRIP:for(int i=0;i+2<count;++i)emit(i+(i&1),i+1-(i&1),i+2);break;
        case GL_TRIANGLE_FAN:for(int i=1;i+1<count;++i)emit(0,i,i+1);break;
        case GL_QUADS:for(int i=0;i+3<count;i+=4){emit(i,i+1,i+2);emit(i,i+2,i+3);}break;
        default:break;
    }
}
}

#ifdef __EMSCRIPTEN__
EM_JS(void, present_canvas,(const uint16_t* data,int w,int h,unsigned frame_count,unsigned triangle_count),{
        const canvas=Module.canvas;
        const ctx=canvas.getContext("2d",{alpha:false});
        if(!Module.fenixImage||Module.fenixImage.width!==w||Module.fenixImage.height!==h)
            Module.fenixImage=ctx.createImageData(w,h);
        const dst=Module.fenixImage.data,src=HEAPU16,base=data>>>1;
        for(let i=0,j=0;i<w*h;i++,j+=4){const p=src[base+i];dst[j]=((p>>>11)*255/31)|0;dst[j+1]=(((p>>>5)&63)*255/63)|0;dst[j+2]=((p&31)*255/31)|0;dst[j+3]=255;}
        ctx.putImageData(Module.fenixImage,0,0);
        Module.fenixStats={frames:frame_count,triangles:triangle_count,renderer:"FENIX RGB565"};
    });
#endif

extern "C" {
void nb_fenix_reset(){mv={identity()};pr={identity()};tx={identity()};enabled.clear();depth_write=color_write=true;array_buffer=index_buffer=texture=0;matrix=GL_MODELVIEW;}
const uint16_t* nb_fenix_pixels(){return pixels.data();}
unsigned nb_fenix_frames(){return frames;}
unsigned nb_fenix_triangles(){return triangles;}
void nb_fenix_present(){
    triangles=submitted;submitted=0;++frames;
#ifdef __EMSCRIPTEN__
    present_canvas(pixels.data(),width,height,frames,triangles);
#endif
}
void glViewport(GLint,GLint,GLsizei w,GLsizei h){if(w<1||h<1||w>2048||h>2048)return;width=w;height=h;pixels.resize(size_t(w)*h);depths.resize(size_t(w)*h);}
void glClearColor(GLclampf r,GLclampf g,GLclampf b,GLclampf){clear=rgb(r,g,b);}
void glClear(GLbitfield mask){if(mask&GL_COLOR_BUFFER_BIT)std::fill(pixels.begin(),pixels.end(),clear);if(mask&GL_DEPTH_BUFFER_BIT)std::fill(depths.begin(),depths.end(),std::numeric_limits<float>::max());}
void glEnable(GLenum e){enabled[e]=true;} void glDisable(GLenum e){enabled[e]=false;}
GLboolean glIsEnabled(GLenum e){return enabled[e];}
void glEnableClientState(GLenum e){enabled[e]=true;}void glDisableClientState(GLenum e){enabled[e]=false;}
void glDepthMask(GLboolean b){depth_write=b;}void glColorMask(GLboolean r,GLboolean g,GLboolean b,GLboolean){color_write=r||g||b;}
void glCullFace(GLenum e){cull=e;}void glFrontFace(GLenum e){front=e;}
void glBlendFunc(GLenum,GLenum dst){additive=dst==GL_ONE;}
void glAlphaFunc(GLenum f,GLclampf r){alpha_func=f;alpha_ref=r;}
void glMatrixMode(GLenum m){matrix=m;}
void glLoadIdentity(){stack().back()=identity();}
void glPushMatrix(){auto& s=stack();s.push_back(s.back());} void glPopMatrix(){auto& s=stack();if(s.size()>1)s.pop_back();}
void glLoadMatrixf(const GLfloat* a){std::copy(a,a+16,stack().back().begin());}
void glLoadMatrixd(const GLdouble* a){std::copy(a,a+16,stack().back().begin());}
void glMultMatrixf(const GLfloat* a){Mat m;std::copy(a,a+16,m.begin());stack().back()=multiply(stack().back(),m);}
void glTranslatef(GLfloat x,GLfloat y,GLfloat z){Mat m=identity();m[12]=x;m[13]=y;m[14]=z;glMultMatrixf(m.data());}
void glScalef(GLfloat x,GLfloat y,GLfloat z){Mat m=identity();m[0]=x;m[5]=y;m[10]=z;glMultMatrixf(m.data());}
void glRotatef(GLfloat a,GLfloat x,GLfloat y,GLfloat z){
    float len=std::sqrt(x*x+y*y+z*z);if(len==0)return;x/=len;y/=len;z/=len;
    float c=std::cos(a*.01745329252f),s=std::sin(a*.01745329252f),k=1-c;
    Mat m={x*x*k+c,y*x*k+z*s,z*x*k-y*s,0,x*y*k-z*s,y*y*k+c,z*y*k+x*s,0,x*z*k+y*s,y*z*k-x*s,z*z*k+c,0,0,0,0,1};glMultMatrixf(m.data());
}
void glOrtho(GLdouble l,GLdouble r,GLdouble b,GLdouble t,GLdouble n,GLdouble f){
    Mat m=identity();m[0]=2/(r-l);m[5]=2/(t-b);m[10]=-2/(f-n);m[12]=-(r+l)/(r-l);m[13]=-(t+b)/(t-b);m[14]=-(f+n)/(f-n);glMultMatrixf(m.data());
}
void glGenBuffers(GLsizei n,GLuint* p){while(n--){*p=next_id++;buffers[*p++]={};}}
void glBindBuffer(GLenum t,GLuint p){binding(t)=p;}
void glBufferData(GLenum t,GLsizeiptr n,const GLvoid* p,GLenum){if(n<0||!binding(t))return;auto& b=buffers[binding(t)];b.resize(n);if(p)std::memcpy(b.data(),p,n);}
void glBufferSubData(GLenum t,GLintptr o,GLsizeiptr n,const GLvoid* p){auto& b=buffers[binding(t)];if(p&&o>=0&&n>=0&&size_t(o)<=b.size()&&size_t(n)<=b.size()-o)std::memcpy(b.data()+o,p,n);}
void glDeleteBuffers(GLsizei n,const GLuint* p){while(n--)buffers.erase(*p++);}
GLboolean glIsBuffer(GLuint p){return buffers.count(p)!=0;}
void glVertexPointer(GLint n,GLenum t,GLsizei s,const GLvoid* p){vertices={n,t,s,p,array_buffer};}
void glTexCoordPointer(GLint n,GLenum t,GLsizei s,const GLvoid* p){uv={n,t,s,p,array_buffer};}
void glColorPointer(GLint n,GLenum t,GLsizei s,const GLvoid* p){colors={n,t,s,p,array_buffer};}
void glNormalPointer(GLenum t,GLsizei s,const GLvoid* p){normals={3,t,s,p,array_buffer};}
void glDrawArrays(GLenum m,GLint first,GLsizei n){if(first>=0)draw(m,n,[&](int i){return unsigned(first+i);});}
void glDrawElements(GLenum m,GLsizei n,GLenum t,const GLvoid* p){
    size_t sz=t==GL_UNSIGNED_SHORT?2:t==GL_UNSIGNED_INT?4:1;const uint8_t* data=static_cast<const uint8_t*>(p);
    if(n<0)return;
    if(index_buffer){auto it=buffers.find(index_buffer);if(it==buffers.end())return;size_t off=reinterpret_cast<uintptr_t>(p);if(off>it->second.size()||size_t(n)> (it->second.size()-off)/sz)return;data=it->second.data()+off;}
    if(data)draw(m,n,[&](int i){unsigned index=0;std::memcpy(&index,data+i*sz,sz);return index;});
}
void glGenTextures(GLsizei n,GLuint* p){while(n--){*p=next_id++;textures[*p++]={};}}
void glDeleteTextures(GLsizei n,const GLuint* p){while(n--)textures.erase(*p++);}
void glBindTexture(GLenum,GLuint p){texture=p;}
void glTexParameteri(GLenum,GLenum pname,GLint value){if(!texture)return;auto& t=textures[texture];if(pname==GL_TEXTURE_WRAP_S)t.u=value==GL_REPEAT;if(pname==GL_TEXTURE_WRAP_T)t.v=value==GL_REPEAT;}
void glTexImage2D(GLenum,GLint level,GLint,GLsizei w,GLsizei h,GLint,GLenum format,GLenum type,const GLvoid* ptr){
    if(level||!texture||w<1||h<1||w>4096||h>4096||type!=GL_UNSIGNED_BYTE)return;
    auto& t=textures[texture];t.w=w;t.h=h;t.pixels.resize(size_t(w)*h);t.alpha.clear();
    int channels=format==GL_RGBA?4:format==GL_RGB?3:format==GL_LUMINANCE_ALPHA?2:1;
    auto* p=static_cast<const uint8_t*>(ptr);
    if(!p)return;
    if(channels==4||channels==2||format==GL_ALPHA)t.alpha.resize(t.pixels.size());
    for(size_t i=0;i<t.pixels.size();++i,p+=channels){
        unsigned r=p[0],g=channels>=3?p[1]:r,b=channels>=3?p[2]:r;
        if(format==GL_ALPHA)r=g=b=255;
        t.pixels[i]=uint16_t(((r>>3)<<11)|((g>>2)<<5)|(b>>3));
        if(!t.alpha.empty())t.alpha[i]=p[channels-1];
    }
}
void glColor4f(GLfloat r,GLfloat g,GLfloat b,GLfloat a){tint={r,g,b,a};}
void glColor4ub(GLubyte r,GLubyte g,GLubyte b,GLubyte a){glColor4f(r/255.f,g/255.f,b/255.f,a/255.f);}
void glMaterialfv(GLenum,GLenum p,const GLfloat* v){if(p==GL_DIFFUSE)std::copy(v,v+4,diffuse.begin());}
void glGetMaterialfv(GLenum,GLenum p,GLfloat* v){if(p==GL_SHININESS)*v=0;else std::copy(diffuse.begin(),diffuse.end(),v);}
const GLubyte* glGetString(GLenum e){return reinterpret_cast<const GLubyte*>(e==GL_RENDERER?"PocketOS FENIX RGB565 CPU":e==GL_VENDOR?"PocketOS Labs":e==GL_VERSION?"Fixed-function adapter 1.0":"");}
void glGetIntegerv(GLenum e,GLint* p){*p=e==GL_MAX_TEXTURE_SIZE?4096:e==GL_MAX_TEXTURE_UNITS?1:0;}
void glReadPixels(GLint x,GLint y,GLsizei w,GLsizei h,GLenum format,GLenum type,GLvoid* p){
    if(!p||type!=GL_UNSIGNED_BYTE||w<0||h<0)return;int n=format==GL_RGBA?4:3;auto* dst=static_cast<uint8_t*>(p);
    for(int j=0;j<h;++j)for(int i=0;i<w;++i){int xx=x+i,yy=height-1-(y+j);uint16_t c=xx>=0&&xx<width&&yy>=0&&yy<height?pixels[size_t(yy)*width+xx]:0;*dst++=(c>>11)*255/31;*dst++=((c>>5)&63)*255/63;*dst++=(c&31)*255/31;if(n==4)*dst++=255;}
}
// Deliberately unsupported optional fixed-function effects. No hidden GL fallbacks.
void glActiveTexture(GLenum){}void glClientActiveTexture(GLenum){}
void glDepthFunc(GLenum){}void glLightModelf(GLenum,GLfloat){}void glLightModeli(GLenum,GLint){}
void glLightModelfv(GLenum,const GLfloat*){}void glLightfv(GLenum,GLenum,const GLfloat*){}
void glPixelStorei(GLenum,GLint){}void glPointSize(GLfloat){}void glPointParameterf(GLenum,GLfloat){}void glPointParameterfv(GLenum,const GLfloat*){}
void glPolygonMode(GLenum,GLenum){}void glPolygonOffset(GLfloat,GLfloat){}void glScissor(GLint,GLint,GLsizei,GLsizei){}
void glStencilFunc(GLenum,GLint,GLuint){}void glStencilOp(GLenum,GLenum,GLenum){}void glClipPlane(GLenum,const GLdouble*){}
void glTexEnvi(GLenum,GLenum,GLint){}void glTexGeni(GLenum,GLenum,GLint){}
void glBindFramebuffer(GLenum,GLuint){}void glDeleteFramebuffers(GLsizei,const GLuint*){}void glGenFramebuffers(GLsizei n,GLuint* p){while(n--)*p++=0;}
void glFramebufferTexture2D(GLenum,GLenum,GLenum,GLuint,GLint){}GLenum glCheckFramebufferStatus(GLenum){return 0;}
}
