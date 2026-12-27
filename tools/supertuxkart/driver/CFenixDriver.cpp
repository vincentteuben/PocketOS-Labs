#include "CFenixDriver.h"
#include "IMaterialRenderer.h"
#include "gl_names.h"
#include <GL/gl.h>
#include "adapter.h"
#include "stk_adapter.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace irr::video {

CFenixTexture::CFenixTexture(const io::path& name,const core::dimension2du& size,IImage* image,bool target)
    : ITexture(name),size_(size),target_(target)
{
    if(!size.Width||!size.Height||size.Width>2048||size.Height>2048) {
        size_={1,1}; LoadingFailed=true;
    }
    argb_.resize(size_t(size_.Width)*size_.Height,0);
    if(image&&!LoadingFailed)
        for(u32 y=0;y<size_.Height;++y)for(u32 x=0;x<size_.Width;++x)
            argb_[size_t(y)*size_.Width+x]=image->getPixel(x,y).color;
    glGenTextures(1,&handle_);
}

CFenixTexture::~CFenixTexture(){if(handle_)glDeleteTextures(1,&handle_);}
void* CFenixTexture::lock(E_TEXTURE_LOCK_MODE mode,u32 level)
{
    if(level)return nullptr;
    write_lock_=mode!=ETLM_READ_ONLY;
    return argb_.data();
}
void CFenixTexture::unlock(){if(write_lock_)dirty_=true;write_lock_=false;}

void CFenixTexture::updateTexture(void* data,ECOLOR_FORMAT fmt,u32 w,u32 h,u32 x,u32 y)
{
    if(!data||x>size_.Width||y>size_.Height||w>size_.Width-x||h>size_.Height-y)return;
    if(fmt!=ECF_R8&&fmt!=ECF_A8R8G8B8)return;
    const auto* src=static_cast<const uint8_t*>(data);
    for(u32 iy=0;iy<h;++iy)for(u32 ix=0;ix<w;++ix) {
        u32 value;
        if(fmt==ECF_R8)value=(u32(src[size_t(iy)*w+ix])<<24)|0x00ffffff;
        else std::memcpy(&value,src+(size_t(iy)*w+ix)*4,4);
        argb_[size_t(y+iy)*size_.Width+x+ix]=value;
    }
    dirty_=true;
}

void CFenixTexture::bind(bool repeat)
{
    glBindTexture(GL_TEXTURE_2D,handle_);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);
    if(!dirty_)return;
    std::vector<uint8_t> rgba(argb_.size()*4);
    for(size_t i=0;i<argb_.size();++i) {
        const u32 c=argb_[i];
        rgba[i*4]=(c>>16)&255; rgba[i*4+1]=(c>>8)&255;
        rgba[i*4+2]=c&255; rgba[i*4+3]=c>>24;
    }
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,size_.Width,size_.Height,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    dirty_=false;
}

namespace {
class MaterialRenderer final : public IMaterialRenderer
{
public:
    explicit MaterialRenderer(bool transparent):transparent_(transparent){}
    bool isTransparent() const override {return transparent_;}
private:
    bool transparent_;
};
bool transparent(E_MATERIAL_TYPE t)
{
    return t==EMT_TRANSPARENT_ADD_COLOR||t==EMT_TRANSPARENT_ALPHA_CHANNEL||
           t==EMT_TRANSPARENT_VERTEX_ALPHA||t==EMT_TRANSPARENT_REFLECTION_2_LAYER||
           t==EMT_ONETEXTURE_BLEND;
}
void color(float* out,SColor c)
{
    out[0]=c.getRed()/255.f;out[1]=c.getGreen()/255.f;
    out[2]=c.getBlue()/255.f;out[3]=c.getAlpha()/255.f;
}
void toggle(GLenum type,bool value){if(value)glEnable(type);else glDisable(type);}
}

CFenixDriver::CFenixDriver(io::IFileSystem* fs,const core::dimension2du& size): CNullDriver(fs,size)
{
    nb_fenix_reset();
    glViewport(0,0,size.Width,size.Height);
    for(u32 i=0;sBuiltInMaterialTypeNames[i];++i) {
        auto* m=new MaterialRenderer(transparent(static_cast<E_MATERIAL_TYPE>(i)));
        addMaterialRenderer(m,sBuiltInMaterialTypeNames[i]);
        m->drop();
    }
}

CFenixDriver::~CFenixDriver(){finishTarget();}

ITexture* CFenixDriver::addRenderTargetTexture(const core::dimension2du& size,const io::path& name,ECOLOR_FORMAT,bool)
{
    if(!size.Width||!size.Height||size.Width>2048||size.Height>2048)return nullptr;
    auto* tex=new CFenixTexture(name,size,nullptr,true);
    addTexture(tex);tex->drop();
    return tex;
}

void CFenixDriver::finishTarget()
{
    if(!target_)return;
    const auto size=target_->getSize();
    auto* argb=static_cast<u32*>(target_->lock(ETLM_WRITE_ONLY));
    stk_fenix_end_target(argb,size_t(size.Width)*size.Height,target_clear_alpha_);
    target_->unlock();target_->drop();target_=nullptr;
}

bool CFenixDriver::setRenderTarget(ITexture* texture,bool back,bool z,SColor c)
{
    auto* next=dynamic_cast<CFenixTexture*>(texture);
    if(texture&&(!next||!next->isRenderTarget()))return false;
    if(next!=target_) {
        finishTarget();
        if(next) {
            const auto size=next->getSize();
            if(!stk_fenix_begin_target(size.Width,size.Height))return false;
            target_=next;target_->grab();target_clear_alpha_=0;
            if(!back) {
                auto* data=static_cast<const u32*>(target_->lock(ETLM_READ_ONLY));
                stk_fenix_load_target(data,size_t(size.Width)*size.Height);target_->unlock();
            }
        }
    }
    // Restoring the main screen must not clear its saved color/depth.
    if(back) {
        if(target_)target_clear_alpha_=c.getAlpha();
        glClearColor(c.getRed()/255.f,c.getGreen()/255.f,c.getBlue()/255.f,c.getAlpha()/255.f);
    }
    glClear((back?GL_COLOR_BUFFER_BIT:0)|(z?GL_DEPTH_BUFFER_BIT:0));
    return true;
}

const core::dimension2du& CFenixDriver::getCurrentRenderTargetSize() const
{return target_?target_->getSize():getScreenSize();}
void CFenixDriver::clearZBuffer(){glClear(GL_DEPTH_BUFFER_BIT);}

bool CFenixDriver::beginScene(bool back,bool z,SColor c,const SExposedVideoData& d,core::rect<s32>* r)
{
    CNullDriver::beginScene(back,z,c,d,r);
    glClearColor(c.getRed()/255.f,c.getGreen()/255.f,c.getBlue()/255.f,c.getAlpha()/255.f);
    glClear((back?GL_COLOR_BUFFER_BIT:0)|(z?GL_DEPTH_BUFFER_BIT:0));
    return true;
}
bool CFenixDriver::endScene(){if(!target_)nb_fenix_present();return CNullDriver::endScene();}
bool CFenixDriver::queryFeature(E_VIDEO_DRIVER_FEATURE feature) const
{
    return feature==EVDF_TEXTURE_NPOT||feature==EVDF_TEXTURE_NSQUARE;
}
void CFenixDriver::OnResize(const core::dimension2du& size)
{
    if(!size.Width||!size.Height||size.Width>2048||size.Height>2048)return;
    finishTarget();
    CNullDriver::OnResize(size);
    glViewport(0,0,size.Width,size.Height);
}
void CFenixDriver::setTransform(E_TRANSFORMATION_STATE s,const core::matrix4& m)
{if(s<ETS_COUNT)transforms_[s]=m;}
const core::matrix4& CFenixDriver::getTransform(E_TRANSFORMATION_STATE s) const
{return transforms_[s<ETS_COUNT?s:ETS_WORLD];}
ITexture* CFenixDriver::createDeviceDependentTexture(IImage* image,const io::path& name,void*)
{return image?new CFenixTexture(name,image->getDimension(),image):nullptr;}
void CFenixDriver::drawMeshBuffer(const scene::IMeshBuffer* mb)
{
    if(mb)drawVertexPrimitiveList(mb->getVertices(),mb->getVertexCount(),mb->getIndices(),
      indiceToPrimitiveCount(mb->getPrimitiveType(),mb->getIndexCount()),mb->getVertexType(),
      mb->getPrimitiveType(),mb->getIndexType());
}
void CFenixDriver::submit(const Vertex* v,u32 vc,const void* ix,u32 count,E_INDEX_TYPE type,unsigned mode)
{
    if(!v||!ix||!vc||!count||count>999999)return;
    for(u32 i=0;i<count;++i)
        if((type==EIT_16BIT?static_cast<const u16*>(ix)[i]:static_cast<const u32*>(ix)[i])>=vc)return;
    glBindBuffer(GL_ARRAY_BUFFER,0);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3,GL_FLOAT,sizeof(Vertex),v[0].pos);
    glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),v[0].uv);
    glColorPointer(4,GL_FLOAT,sizeof(Vertex),v[0].rgba);
    glDrawElements(mode,count,type==EIT_16BIT?GL_UNSIGNED_SHORT:GL_UNSIGNED_INT,ix);
}

void CFenixDriver::drawVertexPrimitiveList(const void* ptr,u32 vc,const void* ix,u32 n,E_VERTEX_TYPE vt,scene::E_PRIMITIVE_TYPE pt,E_INDEX_TYPE it)
{draw(ptr,vc,ix,n,vt,pt,it,false);}
void CFenixDriver::draw2DVertexPrimitiveList(const void* ptr,u32 vc,const void* ix,u32 n,E_VERTEX_TYPE vt,scene::E_PRIMITIVE_TYPE pt,E_INDEX_TYPE it)
{draw(ptr,vc,ix,n,vt,pt,it,true);}

void CFenixDriver::draw(const void* ptr,u32 vc,const void* ix,u32 n,E_VERTEX_TYPE vt,scene::E_PRIMITIVE_TYPE pt,E_INDEX_TYPE it,bool screen)
{
    if(!ptr||!ix||!vc||vc>1000000||n>333333)return;
    unsigned mode;u32 count;
    switch(pt) {
    case scene::EPT_TRIANGLES:mode=GL_TRIANGLES;count=n*3;break;
    case scene::EPT_TRIANGLE_STRIP:mode=GL_TRIANGLE_STRIP;count=n+2;break;
    case scene::EPT_TRIANGLE_FAN:mode=GL_TRIANGLE_FAN;count=n+2;break;
    default:return;
    }
    if(vt!=EVT_STANDARD&&vt!=EVT_2TCOORDS&&vt!=EVT_TANGENTS)return;
    vertices_.resize(vc);
    for(u32 i=0;i<vc;++i) {
        const S3DVertex& v=vt==EVT_STANDARD?static_cast<const S3DVertex*>(ptr)[i]:
            vt==EVT_2TCOORDS?static_cast<const S3DVertex&>(static_cast<const S3DVertex2TCoords*>(ptr)[i]):
            static_cast<const S3DVertex&>(static_cast<const S3DVertexTangents*>(ptr)[i]);
        auto& dst=vertices_[i];
        dst.pos[0]=v.Pos.X;dst.pos[1]=v.Pos.Y;dst.pos[2]=v.Pos.Z;
        dst.uv[0]=v.TCoords.X;dst.uv[1]=v.TCoords.Y;
        color(dst.rgba,v.Color);
        for(float f:dst.pos)if(!std::isfinite(f))return;
        for(float f:dst.uv)if(!std::isfinite(f))return;
    }
    if(screen) {
        const auto size=getCurrentRenderTargetSize();
        glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,size.Width,size.Height,0,-1,1);
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();
        glMatrixMode(GL_TEXTURE);glLoadIdentity();glMatrixMode(GL_MODELVIEW);
        auto* tex=dynamic_cast<CFenixTexture*>(material_.getTexture(0));
        toggle(GL_TEXTURE_2D,tex!=nullptr);if(tex)tex->bind(false);
        glDisable(GL_DEPTH_TEST);glDepthMask(false);glDisable(GL_CULL_FACE);
        glDisable(GL_LIGHTING);glDisable(GL_ALPHA_TEST);glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        submit(vertices_.data(),vc,ix,count,it,mode);
        return;
    }
    core::matrix4 p=transforms_[ETS_PROJECTION];
    // Irrlicht's LH depth is [0,w]. The shared FENIX clip adapter uses [-w,w].
    for(int col=0;col<4;++col)p[col*4+2]=2*p[col*4+2]-p[col*4+3];
    // Transform view/world separately to preserve Irrlicht's matrix convention.
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(p.pointer());
    glMatrixMode(GL_MODELVIEW);glLoadMatrixf(transforms_[ETS_VIEW].pointer());
    glMultMatrixf(transforms_[ETS_WORLD].pointer());
    glMatrixMode(GL_TEXTURE);glLoadMatrixf(material_.getTextureMatrix(0).pointer());
    glMatrixMode(GL_MODELVIEW);
    auto* tex=dynamic_cast<CFenixTexture*>(material_.getTexture(0));
    toggle(GL_TEXTURE_2D,tex!=nullptr);if(tex)tex->bind(true);
    toggle(GL_DEPTH_TEST,material_.ZBuffer!=ECFN_NEVER);
    glDepthMask(material_.ZWriteEnable);
    // Irrlicht LH triangles generally use clockwise winding.
    glFrontFace(GL_CW);toggle(GL_CULL_FACE,material_.BackfaceCulling||material_.FrontfaceCulling);
    glCullFace(material_.FrontfaceCulling?GL_FRONT:GL_BACK);
    toggle(GL_BLEND,transparent(material_.MaterialType));
    glBlendFunc(GL_SRC_ALPHA,material_.MaterialType==EMT_TRANSPARENT_ADD_COLOR?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);
    toggle(GL_ALPHA_TEST,material_.MaterialType==EMT_TRANSPARENT_ALPHA_CHANNEL_REF);
    glAlphaFunc(GL_GREATER,.5f);
    glDisable(GL_LIGHTING);
    submit(vertices_.data(),vc,ix,count,it,mode);
    CNullDriver::drawVertexPrimitiveList(ptr,vc,ix,n,vt,pt,it);
}

void CFenixDriver::quad(const ITexture* texture,core::rect<s32> d,core::rect<s32> source,const core::rect<s32>* clip,const SColor* colors,bool alpha)
{
    auto* tex=dynamic_cast<CFenixTexture*>(const_cast<ITexture*>(texture));
    if(texture&&!tex)return;
    if(d.getWidth()<=0||d.getHeight()<=0||source.getWidth()<=0||source.getHeight()<=0)return;
    const auto size=getCurrentRenderTargetSize();
    core::rect<s32> bounds(0,0,size.Width,size.Height);
    if(clip)bounds.clipAgainst(*clip);
    auto clipped=d;clipped.clipAgainst(bounds);
    if(clipped.getWidth()<=0||clipped.getHeight()<=0)return;
    float tw=tex?tex->getSize().Width:1,th=tex?tex->getSize().Height:1;
    auto u=[&](int x){return (source.UpperLeftCorner.X+float(x-d.UpperLeftCorner.X)*source.getWidth()/d.getWidth())/tw;};
    auto v=[&](int y){return (source.UpperLeftCorner.Y+float(y-d.UpperLeftCorner.Y)*source.getHeight()/d.getHeight())/th;};
    const int x0=clipped.UpperLeftCorner.X,x1=clipped.LowerRightCorner.X;
    const int y0=clipped.UpperLeftCorner.Y,y1=clipped.LowerRightCorner.Y;
    Vertex q[4]={{{float(x0),float(y0),0},{u(x0),v(y0)},{}},
                 {{float(x1),float(y0),0},{u(x1),v(y0)},{}},
                 {{float(x1),float(y1),0},{u(x1),v(y1)},{}},
                 {{float(x0),float(y1),0},{u(x0),v(y1)},{}}};
    for(int i=0;i<4;++i)color(q[i].rgba,colors?colors[i]:SColor(255,255,255,255));
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,size.Width,size.Height,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();glMatrixMode(GL_TEXTURE);glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glDisable(GL_DEPTH_TEST);glDepthMask(false);glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);glDisable(GL_ALPHA_TEST);glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    toggle(GL_TEXTURE_2D,tex!=nullptr);if(tex)tex->bind(false);
    (void)alpha; // Texture alpha is retained for fonts and GUI icons.
    const u16 indices[]={0,1,2,0,2,3};submit(q,4,indices,6,EIT_16BIT,GL_TRIANGLES);
}
void CFenixDriver::draw2DImage(const ITexture* t,const core::position2d<s32>& p,const core::rect<s32>& s,const core::rect<s32>* c,SColor col,bool a)
{
    const SColor colors[]={col,col,col,col};
    quad(t,{p,p+s.getSize()},s,c,colors,a);
}
void CFenixDriver::draw2DImage(const ITexture* t,const core::rect<s32>& d,const core::rect<s32>& s,const core::rect<s32>* c,const SColor* const colors,bool a)
{quad(t,d,s,c,colors,a);}
void CFenixDriver::draw2DRectangle(SColor col,const core::rect<s32>& d,const core::rect<s32>* c)
{const SColor cols[]={col,col,col,col};quad(nullptr,d,{0,0,1,1},c,cols,true);}
void CFenixDriver::draw2DRectangle(const core::rect<s32>& d,SColor a,SColor b,SColor c,SColor e,const core::rect<s32>* clip)
{const SColor cols[]={a,b,e,c};quad(nullptr,d,{0,0,1,1},clip,cols,true);}

} // namespace irr::video
