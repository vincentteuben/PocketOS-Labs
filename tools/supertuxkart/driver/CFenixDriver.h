#pragma once

// Irrlicht fixed-pipeline backend for PocketOS Labs (no GPU context).
#include "CNullDriver.h"
#include <vector>
#include <cstdint>

namespace irr::video {

// CPU texture, also used by STK's texture manager and font atlases.
class CFenixTexture final : public ITexture
{
public:
    CFenixTexture(const io::path& name, const core::dimension2du& size, IImage* image=nullptr, bool target=false);
    ~CFenixTexture() override;
    void* lock(E_TEXTURE_LOCK_MODE mode=ETLM_READ_WRITE, u32 level=0) override;
    void unlock() override;
    const core::dimension2du& getOriginalSize() const override { return size_; }
    const core::dimension2du& getSize() const override { return size_; }
    E_DRIVER_TYPE getDriverType() const override { return EDT_SOFTWARE; }
    ECOLOR_FORMAT getColorFormat() const override { return ECF_A8R8G8B8; }
    u32 getPitch() const override { return size_.Width*4; }
    u64 getTextureHandler() const override { return handle_; }
    u64 getHandle() { return handle_; }
    u32 getTextureSize() const override { return size_.Width*size_.Height*4; }
    void regenerateMipMapLevels(void* =nullptr) override {}
    void updateTexture(void*, ECOLOR_FORMAT, u32, u32, u32, u32) override;
    void bind(bool repeat);
    bool isRenderTarget() const override { return target_; }
private:
    core::dimension2du size_;
    std::vector<u32> argb_;
    u32 handle_=0;
    bool dirty_=true, write_lock_=false, target_=false;
};

class CFenixDriver final : public CNullDriver
{
public:
    CFenixDriver(io::IFileSystem*,const core::dimension2du&);
    ~CFenixDriver() override;
    bool beginScene(bool,bool,SColor,const SExposedVideoData&,core::rect<s32>*) override;
    bool endScene() override;
    E_DRIVER_TYPE getDriverType() const override { return EDT_SOFTWARE; }
    ECOLOR_FORMAT getColorFormat() const override { return ECF_R5G6B5; }
    const wchar_t* getName() const override { return L"PocketOS FENIX CPU"; }
    core::stringc getVendorInfo() override { return "PocketOS Labs"; }
    core::dimension2du getMaxTextureSize() const override { return {2048,2048}; }
    bool queryFeature(E_VIDEO_DRIVER_FEATURE feature) const override;
    void setAmbientLight(const SColorf& c) override { ambient_=c; }
    u32 getMaximalDynamicLightAmount() const override;
    void setTransform(E_TRANSFORMATION_STATE,const core::matrix4&) override;
    const core::matrix4& getTransform(E_TRANSFORMATION_STATE) const override;
    void setMaterial(const SMaterial& m) override { material_=m; }
    void drawMeshBuffer(const scene::IMeshBuffer*) override;
    void drawVertexPrimitiveList(const void*,u32,const void*,u32,E_VERTEX_TYPE,scene::E_PRIMITIVE_TYPE,E_INDEX_TYPE) override;
    void draw2DVertexPrimitiveList(const void*,u32,const void*,u32,E_VERTEX_TYPE,scene::E_PRIMITIVE_TYPE,E_INDEX_TYPE) override;
    void draw2DImage(const ITexture*,const core::position2d<s32>&,const core::rect<s32>&,
                     const core::rect<s32>*,SColor,bool) override;
    void draw2DImage(const ITexture*,const core::rect<s32>&,const core::rect<s32>&,
                     const core::rect<s32>*,const SColor* const,bool) override;
    void draw2DRectangle(SColor,const core::rect<s32>&,const core::rect<s32>*) override;
    void draw2DRectangle(const core::rect<s32>&,SColor,SColor,SColor,SColor,const core::rect<s32>*) override;
    void OnResize(const core::dimension2du&) override;
    ITexture* addRenderTargetTexture(const core::dimension2du&,const io::path&,ECOLOR_FORMAT,bool) override;
    bool setRenderTarget(ITexture*,bool,bool,SColor) override;
    const core::dimension2du& getCurrentRenderTargetSize() const override;
    void clearZBuffer() override;
protected:
    ITexture* createDeviceDependentTexture(IImage*,const io::path&,void*) override;
private:
    struct Vertex { float pos[3], uv[2], rgba[4], uv2[2]; };
    SColorf ambient_{.45f,.45f,.45f};
    core::matrix4 transforms_[ETS_COUNT];
    SMaterial material_;
    CFenixTexture* target_=nullptr;
    u8 target_clear_alpha_=0;
    void finishTarget();
    std::vector<Vertex> vertices_;
    void draw(const void*,u32,const void*,u32,E_VERTEX_TYPE,scene::E_PRIMITIVE_TYPE,E_INDEX_TYPE,bool);
    void submit(const Vertex*,u32,const void*,u32,E_INDEX_TYPE,unsigned);
    void quad(const ITexture*,core::rect<s32>,core::rect<s32>,const core::rect<s32>*,const SColor*,bool);
};

} // namespace irr::video
