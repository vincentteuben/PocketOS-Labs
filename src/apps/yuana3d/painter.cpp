//
//  PocketOS Labs - YUANA 3D - triangles for FENIX
//

// Includes
#include "painter.h"
#include <algorithm>
#include <cmath>

namespace yuana3d {
namespace {

using fenix::vertex_3d_t;

constexpr size_t MOST_WAITING = 4096;

// The order of X, Y and Z and of each sum is that of FENIX.
struct Turned {
    float cx, sx, cy, sy, cz, sz;
    explicit Turned( vertex_3d_t r ) : cx( cosf( r.x ) ), sx( sinf( r.x ) ), cy( cosf( r.y ) ), sy( sinf( r.y ) ), cz( cosf( r.z ) ), sz( sinf( r.z ) ) {}
    vertex_3d_t apply( vertex_3d_t v ) const {
        const float y = v.y * cx - v.z * sx, z = v.y * sx + v.z * cx;
        const float x = v.x * cy + z * sy;
        return { x * cz - y * sz, x * sz + y * cz, -v.x * sy + z * cy };
    }
    vertex_3d_t inverse( vertex_3d_t v ) const {
        const float x = v.x * cz + v.y * sz, y = -v.x * sz + v.y * cz;
        const float z = x * sy + v.z * cy;
        return { x * cy - v.z * sy, y * cx + z * sx, -y * sx + z * cx };
    }
};

} // namespace


void Painter::begin( const fenix::surface_t& surface, const fenix::camera_t& camera, const fenix::config_t& config, const uint16_t* colours, std::vector<float>& depth ) {
    surface_ = surface;
    camera_ = camera;
    config_ = config;
    ambient_ = config.ambient;
    colours_ = colours;
    depth_ = &depth;
    waiting_.resize( MOST_WAITING );
    count_ = 0;
    focal_ = .5f * float( surface.height ) * camera.focal_length / camera.sensor_height;

    light_ = config.light;
    const float largest = fmaxf( fabsf( light_.x ), fmaxf( fabsf( light_.y ), fabsf( light_.z ) ) );
    light_ = { light_.x / largest, light_.y / largest, light_.z / largest };
    const float length = sqrtf( light_.x * light_.x + light_.y * light_.y + light_.z * light_.z );
    light_ = { light_.x / length, light_.y / length, light_.z / length };
}

void Painter::flush() {
    if ( !count_ ) return;
    const fenix::prepared_model_t model{ waiting_.data(), waiting_.size(), count_, surface_.width, surface_.height };
    const fenix::texture_t colours{ colours_, size_t( TABLE_W ) * HAZE, TABLE_W, HAZE };
    fenix::fenix3d_render_prepared( config_, surface_, model, &colours, deep_ ? depth_->data() : nullptr, deep_ ? depth_->size() : 0 );
    count_ = 0;
}

void Painter::alone( const fenix::triangle_face_t* faces, size_t count, const fenix::transformation_t& at, int haze ) {
    flush();
    const fenix::texture_t colours{ colours_ + haze * TABLE_W, TABLE_W, TABLE_W, 1 };
    fenix::fenix3d_render_model( config_, surface_, { uint32_t( count ), faces, at }, &colours, camera_, deep_ ? depth_->data() : nullptr, deep_ ? depth_->size() : 0 );
}

void Painter::put( const Mesh& mesh, const fenix::transformation_t& at, int haze, bool lit, bool deep ) {
    if ( mesh.faces.empty() ) return;
    if ( deep != deep_ ) flush(), deep_ = deep;
    config_.flat_shading = lit;
    // Far away there is less shade, until only the haze is left.
    config_.ambient = ambient_ + ( 1 - ambient_ ) * float( haze ) / float( HAZE - 1 );
    if ( plain ) {
        alone( mesh.faces.data(), mesh.faces.size(), at, haze );
        return;
    }

    // Each corner once, and only when a triangle asks for it.
    const bool shared = mesh.corners.size() == mesh.faces.size() * 3;
    const size_t count = shared ? mesh.points.size() : 3;
    if ( corners_.size() < count ) corners_.resize( count );
    const Turned turned( at.rotate ), camera( camera_.rotate );
    const float middle_x = float( surface_.width ) * .5f, middle_y = float( surface_.height ) * .5f, v = ( float( haze ) + 0.5f ) / float( HAZE - 1 );
    const float w = float( surface_.width ), h = float( surface_.height );
    const auto next_stamp = [&] {
        if ( ++stamp_ ) return;
        for ( Corner& c : corners_ ) c.placed = c.looked = 0;
        stamp_ = 1;
    };
    next_stamp();

    for ( size_t i = 0; i < mesh.faces.size(); ++i ) {
        const fenix::triangle_face_t& face = mesh.faces[i];
        const vertex_3d_t* places[3]{ &face.v0.pos, &face.v1.pos, &face.v2.pos };
        if ( !shared ) next_stamp();
        Corner* c[3];
        for ( int k = 0; k < 3; ++k ) c[k] = &corners_[shared ? mesh.corners[i * 3 + size_t( k )] : size_t( k )];
        const auto place = [&]( int k ) {
            if ( c[k]->placed == stamp_ ) return;
            c[k]->placed = stamp_;
            const vertex_3d_t p = turned.apply( { places[k]->x * at.scale.x, places[k]->y * at.scale.y, places[k]->z * at.scale.z } );
            c[k]->world = { p.x + at.translate.x, p.y + at.translate.y, p.z + at.translate.z };
        };

        // Facing away?
        vertex_3d_t n = turned.apply( { face.normal.x / at.scale.x, face.normal.y / at.scale.y, face.normal.z / at.scale.z } );
        const float length = sqrtf( n.x * n.x + n.y * n.y + n.z * n.z );
        if ( !( length > 0 ) ) continue;
        n = { n.x / length, n.y / length, n.z / length };
        place( 0 );
        const vertex_3d_t& p = c[0]->world;
        if ( n.x * ( camera_.pos.x - p.x ) + n.y * ( camera_.pos.y - p.y ) + n.z * ( camera_.pos.z - p.z ) <= 0 ) continue;

        int behind = 0;
        for ( int k = 0; k < 3; ++k ) {
            place( k );
            Corner& one = *c[k];
            if ( one.looked != stamp_ ) {
                one.looked = stamp_;
                one.seen = camera.inverse( { one.world.x - camera_.pos.x, one.world.y - camera_.pos.y, one.world.z - camera_.pos.z } );
                if ( one.seen.z >= camera_.near_plane ) one.x = middle_x + one.seen.x * focal_ / one.seen.z, one.y = middle_y - one.seen.y * focal_ / one.seen.z;
            }
            behind += one.seen.z < camera_.near_plane;
        }
        if ( behind == 3 ) continue;
        if ( behind ) { // FENIX cuts it at the camera.
            alone( &face, 1, at, haze );
            continue;
        }

        // Outside the picture, or between the middles of the pixels?
        const float left = fminf( c[0]->x, fminf( c[1]->x, c[2]->x ) ), right = fmaxf( c[0]->x, fmaxf( c[1]->x, c[2]->x ) );
        const float top = fminf( c[0]->y, fminf( c[1]->y, c[2]->y ) ), low = fmaxf( c[0]->y, fmaxf( c[1]->y, c[2]->y ) );
        if ( right < 0 || low < 0 || left >= w || top >= h ) continue;
        if ( ceilf( left - .5f ) > floorf( right - .5f ) || ceilf( top - .5f ) > floorf( low - .5f ) ) continue;

        float level = 1;
        if ( lit ) {
            level = fmaxf( 0, n.x * light_.x + n.y * light_.y + n.z * light_.z );
            level = config_.ambient + ( 1 - config_.ambient ) * fminf( fmaxf( level * config_.intensity, 0 ), 1 );
        }
        if ( count_ == waiting_.size() ) flush();
        fenix::prepared_face_t& out = waiting_[count_++];
        for ( int k = 0; k < 3; ++k ) out.points[k] = { { c[k]->x, c[k]->y, c[k]->seen.z }, { face.v0.tc.u, v } };
        out.count = 3;
        out.light = uint32_t( level * 65536.f + .5f );
        out.min_y = top;
        out.max_y = low;
    }
}

} // namespace yuana3d
