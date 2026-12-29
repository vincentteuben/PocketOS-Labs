//
//  HEKTA - RASTA / KEHMRA / FENIX viewport
//
// Includes
#include "render.h"
#include "graphics/rgb565_display.h"
#include "graphics/rasta/include/rasta.h"
#include "graphics/kehmra/include/kehmra.h"
#include "crown_paths.h"
#include <algorithm>
#include <cmath>

namespace hekta {
using V = fenix::vertex_3d_t;
using pocketos_graphics::RGB565Display;
using pocketos_graphics::native::Rasta;
using pocketos_graphics::native::Kehmra;
using pocketos_graphics::native::KehmraPaint;
using pocketos_graphics::native::KehmraStatus;


// Millimetres in the document. FENIX looks along +Z, so XZ sketch maps to XY.
Mesh mesh( const Document& d ) {
    const float w = d.width / 2, h = d.h() / 2, t = d.d();
    const float x = d.cx(), y = d.cz();
    const V a{x-w,y+h,0}, b{x+w,y+h,0}, c{x+w,y-h,0}, e{x-w,y-h,0};
    const V A{x-w,y+h,t}, B{x+w,y+h,t}, C{x+w,y-h,t}, E{x-w,y-h,t};
    Mesh result{};
    const auto quad = [&]( int face, V p, V q, V r, V s, V normal ) {
        // UV origin is at the top left of each semantic face.
        result[face*2] = {{p,{0,0}},{q,{1,0}},{r,{1,1}},normal};
        result[face*2+1] = {{p,{0,0}},{r,{1,1}},{s,{0,1}},normal};
    };

    quad( Base, a,b,c,e,{0,0,-1} );
    quad( End, B,A,E,C,{0,0,1} );
    quad( Left, A,a,e,E,{-1,0,0} );
    quad( Right, b,B,C,c,{1,0,0} );
    quad( Top, A,B,b,a,{0,1,0} );
    quad( Bottom, e,c,C,E,{0,-1,0} );
    return result;
}


// Only regenerate when the viewport needs a different texture size.
bool Renderer::texture( int n ) {
    if ( n < 64 || n > 1024 || ( n & ( n - 1 ) ) ) return false;
    if ( n == size_ ) return true;
    std::vector<uint16_t> pixels( size_t(n) * n, 0xffff );
    RGB565Display display( pixels.data(), pixels.size(), n, n, n, true );
    Kehmra vector( display );
    draw_crown( vector );
    if ( vector.status() != KehmraStatus::ok ) return false;

    texels_.swap( pixels );
    size_ = n;
    ++regenerations_;
    return true;
}


bool Renderer::sketch( uint16_t* pixels, int w, int h, const Document& d, float scale, bool dark, int stride ) {
    if ( !stride ) stride = w;
    RGB565Display display( pixels, size_t(stride) * h, w, h, stride );
    if ( !display.valid() ) return false;
    Rasta raster( display );
    raster.clear( dark ? 0x10c4 : 0xf79e );
    const int step = std::max( 6, int( 5 * scale ) );
    const uint16_t grid = dark ? 0x2947 : 0xdedc;
    for ( int x = w/2 % step; x < w; x += step ) display.fill_rect( x, 0, 1, h, grid );
    for ( int y = h/2 % step; y < h; y += step ) display.fill_rect( 0, y, w, 1, grid );
    display.fill_rect( w/2, 0, 1, h, 0x4a9b );
    display.fill_rect( 0, h/2, w, 1, 0xd36c );
    if ( !d.sketch ) return true;

    RGB565Display rgba( pixels, size_t(stride)*h, w, h, stride, true );
    Kehmra vector( rgba );
    KehmraPaint p;
    p.fill = 0x369cfa30;
    p.stroke = 0x56b5ffff;
    p.stroke_width = 2.5;
    const float x = w/2.f + (d.cx()-d.width/2)*scale;
    const float y = h/2.f - (d.cz()+d.h()/2)*scale;
    vector.rect( x, y, d.width*scale, d.h()*scale, p );
    return vector.status() == KehmraStatus::ok;
}


namespace {
float cross( V a, V b, float x, float y ) {
    return ( b.x-a.x )*( y-a.y ) - ( b.y-a.y )*( x-a.x );
}
}

int Renderer::pick( float x, float y ) const {
    int selected = -1;
    float near = 0;
    for ( int f = 0; f < FaceCount; ++f ) {
        for ( size_t i = 0; i < prepared_[f].count; ++i ) {
            const auto& face = faces_[f][i];
            for ( unsigned k = 1; k+1 < face.count; ++k ) {
                const auto a = face.points[0].pos, b = face.points[k].pos, c = face.points[k+1].pos;
                const float area = cross( a,b,c.x,c.y );
                if ( std::abs(area) < 1e-6f ) continue;
                const float u = cross( b,c,x,y )/area, v = cross( c,a,x,y )/area, w = 1-u-v;
                if ( u < 0 || v < 0 || w < 0 ) continue;
                const float z = u/a.z + v/b.z + w/c.z;
                if ( z > near ) { near = z; selected = f; }
            }
        }
    }
    return selected;
}


bool Renderer::solid( uint16_t* pixels, int w, int h, const Document& d, float pitch, float yaw,
    float zoom, int selected, bool preview, bool dark, int stride ) {
    if ( !stride ) stride = w;
    RGB565Display display( pixels, size_t(stride)*h, w,h,stride );
    if ( !display.valid() ) return false;
    Rasta raster( display );
    raster.clear( dark ? 0x10c4 : 0xf79e );

    // A restrained ground grid. It lives behind the actual 3D mesh.
    for ( int x = -w; x < 2*w; x += 44 ) {
        const auto color = dark ? 0x2947 : 0xdedc;
        raster.line( x, h-1, x+w, h/2, color );
        raster.line( x, h-1, x-w, h/2, color );
    }
    if ( !d.sketch ) return true;

    auto triangles = mesh( d );
    const float scale = 2.f/std::max({d.width,d.h(),d.d()});
    // Centre only the camera representation: document coordinates are unchanged.
    for ( auto& face : triangles ) {
        for ( auto* point : {&face.v0,&face.v1,&face.v2} ) {
            point->pos.x = (point->pos.x-d.cx())*scale;
            point->pos.y = (point->pos.y-d.cz())*scale;
            point->pos.z = (point->pos.z-d.d()/2)*scale;
        }
    }
    fenix::camera_t camera{};
    camera.focal_length = 85*zoom*std::min(1.f,float(w)/h);
    camera.pos.z = -5;
    fenix::config_t config{};
    config.ambient = .67f;
    config.light = {-1,1,-2};
    config.flat_shading = true;
    int requested = 64;
    for ( int f = 0; f < FaceCount; ++f ) {
        auto& p = prepared_[f];
        p = { faces_[f].data(), faces_[f].size() };
        fenix::model_t model{2,triangles.data()+2*f,{}};
        model.trans.rotate = {pitch,yaw,0};
        config.flat_shading = f!=d.material;
        if ( !fenix::fenix3d_prepare_model( config,w,h,model,camera,p ) ) return false;
        if ( f != d.material ) continue;
        float span = 0;
        for ( size_t i = 0; i < p.count; ++i ) {
            const auto& poly = p.faces[i];
            for ( unsigned j=0; j<poly.count; ++j ) {
                const auto a=poly.points[j].pos, b=poly.points[(j+1)%poly.count].pos;
                span = std::max( span,std::hypot(a.x-b.x,a.y-b.y) );
            }
        }
        while ( requested < span && requested < 1024 ) requested *= 2;
    }
    // A single, bounded texture cache at current projection size.
    if ( d.material >= 0 && !texture( requested ) ) return false;
    depth_.resize( size_t(w)*h );
    const fenix::texture_t crown{texels_.data(),texels_.size(),size_,size_};

    for ( int f=0; f<FaceCount; ++f ) {
        uint16_t color = preview || f==selected ? 0x5d5e : 0xbdf7;
        fenix::texture_t flat{&color,1,1,1};
        config.clear_depth = f==0;
        // White remains white on the source texture. Other faces are shaded.
        config.flat_shading = f!=d.material;
        const auto* asset = f==d.material ? &crown : &flat;
        if ( !fenix::fenix3d_render_prepared( config,{pixels,size_t(stride)*h,w,h,stride},prepared_[f],
            asset,depth_.data(),depth_.size() ) ) return false;
    }
    return true;
}

} // namespace hekta
