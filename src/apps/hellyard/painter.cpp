//
//  PocketOS Labs - HELLYARD - triangles for FENIX
//

// Includes
#include "painter.h"

namespace hellyard {

constexpr float NEAR = .04f;
constexpr size_t MOST_WAITING = 4096;

void Painter::begin( uint16_t* pixels, float* depth, int w, int h, const Frame& eye, float zoom, const Canvas& canvas ) {
    surface_ = { pixels, size_t( w ) * size_t( h ), w, h, w };
    depth_ = depth, canvas_ = &canvas, eye_ = eye;
    colours_ = { canvas.sheet(), size_t( Canvas::WIDE ) * size_t( canvas.high() ), Canvas::WIDE, canvas.high() };
    half_w_ = float( w ) * .5f, half_h_ = float( h ) * .5f;
    focal_ = float( h ) * zoom;
    config_ = {};
    config_.clear_depth = false;
    config_.perspective_step = 16;
    waiting_.resize( MOST_WAITING );
    count_ = drawn_ = 0;
    std::fill( depth, depth + size_t( w ) * size_t( h ), 1e9f );
}

void Painter::flush() {
    if ( !count_ ) return;
    const fenix::prepared_model_t model{ waiting_.data(), waiting_.size(), count_, surface_.width, surface_.height };
    fenix::fenix3d_render_prepared( config_, surface_, model, &colours_, deep_ ? depth_ : nullptr, deep_ ? size_t( surface_.width ) * size_t( surface_.height ) : 0 );
    drawn_ += count_;
    count_ = 0;
}

void Painter::use( const uint16_t* colours, int wide, int high ) {
    if ( colours_.data == colours ) return;
    flush();
    colours_ = { colours, size_t( wide ) * size_t( high ), wide, high };
}

bool Painter::find( V3 at, float& x, float& y, float& far ) const {
    const V3 p = eye_.in( at );
    far = p.z;
    if ( p.z < NEAR ) return false;
    x = half_w_ + p.x * focal_ / p.z, y = half_h_ - p.y * focal_ / p.z;
    return true;
}

bool Painter::sees( V3 middle, float reach ) const {
    const V3 p = eye_.in( middle );
    if ( p.z < NEAR - reach ) return false;
    const float wide = half_w_ / focal_, high = half_h_ / focal_;
    return std::fabs( p.x ) - p.z * wide < reach * std::sqrt( 1 + wide * wide ) && std::fabs( p.y ) - p.z * high < reach * std::sqrt( 1 + high * high );
}

// In front of the eye, not yet cut.
void Painter::polygon( const Point* in, int count, uint32_t light ) {
    Point cut[5];
    int n = 0;
    for ( int i = 0; i < count; ++i ) {
        const Point &a = in[( i + count - 1 ) % count], &b = in[i];
        if ( ( a.at.z >= NEAR ) != ( b.at.z >= NEAR ) ) {
            const Point &low = a.at.z < b.at.z ? a : b, &high = a.at.z < b.at.z ? b : a;
            const float t = ( NEAR - low.at.z ) / ( high.at.z - low.at.z );
            cut[n] = { mix( low.at, high.at, t ), mix( low.u, high.u, t ), mix( low.v, high.v, t ) };
            cut[n++].at.z = NEAR;
        }
        if ( b.at.z >= NEAR ) cut[n++] = b;
    }
    if ( n < 3 ) return;
    fenix::triangle_point_t p[5];
    float left = 1e9f, right = -1e9f, top = 1e9f, low = -1e9f;
    for ( int i = 0; i < n; ++i ) {
        const float x = half_w_ + cut[i].at.x * focal_ / cut[i].at.z, y = half_h_ - cut[i].at.y * focal_ / cut[i].at.z;
        p[i] = { { x, y, cut[i].at.z }, { cut[i].u, cut[i].v } };
        left = std::min( left, x ), right = std::max( right, x ), top = std::min( top, y ), low = std::max( low, y );
    }
    if ( right < 0 || low < 0 || left >= half_w_ * 2 || top >= half_h_ * 2 ) return;
    if ( std::ceil( left - .5f ) > std::floor( right - .5f ) || std::ceil( top - .5f ) > std::floor( low - .5f ) ) return;
    // A cut quad has five corners: two pieces.
    for ( int from = 1; from + 1 < n; from += 2 ) {
        if ( count_ == waiting_.size() ) flush();
        fenix::prepared_face_t& out = waiting_[count_++];
        out.points[0] = p[0], out.points[1] = p[from], out.points[2] = p[from + 1];
        out.count = 3;
        if ( from + 2 < n ) out.points[3] = p[from + 2], out.count = 4;
        out.light = light;
        out.min_y = top, out.max_y = low;
    }
}

void Painter::sky() {
    use_canvas();
    dome( float( SHADES ), Canvas::SKY_HIGH, float( canvas_->high() - 1 ) );
}

void Painter::sky( const Picture& picture ) {
    use( picture.pixels.data(), picture.wide, picture.high );
    dome( 0, float( picture.high - 1 ), float( picture.high - 1 ) );
}

void Painter::behind( const Skin& skin, const Picture& picture ) {
    use( picture.pixels.data(), picture.wide, picture.high );
    flush();
    deep_ = false;
    for ( const Skin::Face& f : skin.faces ) {
        Point p[3];
        int k = 0;
        for ( const uint16_t i : { f.a, f.b, f.c } ) p[k++] = { eye_.in( skin.corners[i].at ), skin.corners[i].u, skin.corners[i].v };
        polygon( p, 3, 65536 );
    }
    flush();
    deep_ = true;
}

void Painter::dome( float first_row, float rows, float bottom ) {
    flush();
    deep_ = false;
    // Upright walls around the eye, not a ball: on those a tower in the picture stays straight.
    constexpr int SIDES = 32, RINGS = 8;
    // From high up you look over the wall, at the dark land below the sky.
    for ( int r = eye_.at.y > 5.5f ? -1 : 0; r < RINGS; ++r ) {
        const float low = r < 0 ? -1.4f : r ? mix( 0, Canvas::SKY_TOP, float( r - 0 ) / RINGS ) : Canvas::SKY_LOW, high = r < 0 ? Canvas::SKY_LOW : mix( 0, Canvas::SKY_TOP, float( r + 1 ) / RINGS );
        const auto row = [&]( float up ) { return ( first_row + hold( ( Canvas::SKY_TOP - up ) / ( Canvas::SKY_TOP - Canvas::SKY_LOW ), .002f, .998f ) * rows ) / bottom; };
        for ( int i = 0; i < SIDES; ++i ) {
            Point p[4];
            for ( int k = 0; k < 4; ++k ) {
                const float side = float( i + ( k == 1 || k == 2 ) ) / SIDES, up = k > 1 ? high : low, t = side * 6.2831853f;
                p[k] = { eye_.in( eye_.at + V3{ std::sin( t ), std::tan( up ), std::cos( t ) } * 30 ), hold( side, .0003f, .9997f ), row( up ) };
            }
            polygon( p, 4, 65536 );
        }
    }
    flush();
    deep_ = true;
}

void Painter::arena() {
    use_canvas();
    const auto& pieces = canvas_->pieces();
    order_.clear();
    for ( size_t i = 0; i < pieces.size(); ++i ) {
        const Piece& p = pieces[i];
        if ( dot( eye_.at - p.corner, p.normal ) <= 0 ) continue;
        const V3 middle = p.corner + ( p.right + p.up ) * .5f;
        const float reach = size_of( p.right + p.up ) * .5f;
        if ( !sees( middle, reach ) ) continue;
        order_.push_back( { size_of( middle - eye_.at ) - reach * .5f, int( i ) } );
    }
    // The nearest first: what lies behind costs almost nothing then.
    std::sort( order_.begin(), order_.end() );
    const float wide = float( Canvas::WIDE - 1 ), high = float( canvas_->high() - 1 );
    for ( const auto& one : order_ ) {
        const Piece& p = pieces[size_t( one.second )];
        // A hair wider, so that no light falls through between two pieces.
        const V3 r = p.right * ( .003f / size_of( p.right ) ), u = p.up * ( .003f / size_of( p.up ) );
        const float u0 = ( float( p.left ) + .02f ) / wide, u1 = ( float( p.left + p.wide ) - .02f ) / wide, v0 = ( float( p.top + p.high ) - .02f ) / high, v1 = ( float( p.top ) + .02f ) / high;
        const Point points[4]{ { eye_.in( p.corner - r - u ), u0, v0 }, { eye_.in( p.corner + p.right + r - u ), u1, v0 }, { eye_.in( p.corner + p.right + p.up + r + u ), u1, v1 }, { eye_.in( p.corner + p.up - r + u ), u0, v1 } };
        polygon( points, 4, 65536 );
    }
}

void Painter::put( const Mesh& mesh, const Frame& at, const Shade& shade, float size ) {
    if ( mesh.faces.empty() || !sees( at.at, mesh.reach * size * std::max( size_of( at.up ), size_of( at.right ) ) ) ) return;
    use_canvas();
    // Everything into the eyes of the player at once.
    const Frame turned{ eye_.in( at.at ), { dot( at.right, eye_.right ), dot( at.right, eye_.up ), dot( at.right, eye_.ahead ) }, { dot( at.up, eye_.right ), dot( at.up, eye_.up ), dot( at.up, eye_.ahead ) },
        { dot( at.ahead, eye_.right ), dot( at.ahead, eye_.up ), dot( at.ahead, eye_.ahead ) } };
    const V3 sun = canvas_->air().to_sun, sun_seen{ dot( sun, eye_.right ), dot( sun, eye_.up ), dot( sun, eye_.ahead ) }, up_seen{ eye_.right.y, eye_.up.y, eye_.ahead.y };
    const float rest = ( shade.light.rest.x * .4f + shade.light.rest.y * .45f + shade.light.rest.z * .15f ) * 1.25f + .1f, bright = shade.light.sun * .85f;
    if ( seen_.size() < mesh.corners.size() ) seen_.resize( mesh.corners.size() );
    static thread_local std::vector<float> shines;
    if ( shines.size() < mesh.corners.size() ) shines.resize( mesh.corners.size() );
    for ( size_t i = 0; i < mesh.corners.size(); ++i ) {
        const Mesh::Corner& c = mesh.corners[i];
        Seen& s = seen_[i];
        s.at = turned.out( c.at * size );
        if ( s.at.z >= NEAR ) s.x = half_w_ + s.at.x * focal_ / s.at.z, s.y = half_h_ - s.at.y * focal_ / s.at.z;
        const V3 n = unit( turned.turn( c.normal ) ), to = unit( s.at * -1 );
        const float slope = dot( n, sun_seen ), above = dot( n, up_seen ), facing = hold( dot( n, to ) );
        const float edge = ( 1 - facing ) * ( 1 - facing ) * ( .35f + .65f * hold( above * .5f + .5f ) );
        s.v = rest * ( .72f + .38f * above ) + bright * hold( slope ) + shade.more;
        // The sun, and a softer light from above, mirrored.
        const V3 half = unit( sun_seen + to ), over = unit( up_seen * .8f + to + V3{ -.35f, 0, 0 } );
        const float a = hold( dot( n, half ) ), b = hold( dot( n, over ) );
        const float a4 = a * a * a * a, b4 = b * b * b * b;
        shines[i] = ( .15f + shade.light.sun ) * a4 * a4 * a4 * a4 * 1.1f + ( .25f + rest ) * b4 * b4 * b4 * .75f + edge * ( .3f + rest * .5f );
    }
    const float wide = float( Canvas::WIDE - 1 ), high = float( canvas_->high() - 1 ), w = half_w_ * 2, h = half_h_ * 2;
    for ( const Mesh::Face& f : mesh.faces ) {
        const Seen *a = &seen_[f.a], *b = &seen_[f.b], *c = &seen_[f.c];
        // Which side it shows is told by its corners' normals; both sides are never needed.
        const V3 n = turned.turn( mesh.corners[f.a].normal + mesh.corners[f.b].normal + mesh.corners[f.c].normal );
        V3 real = cross( b->at - a->at, c->at - a->at );
        if ( dot( real, n ) < 0 ) real = real * -1;
        if ( dot( real, a->at ) >= 0 ) continue;
        const float u = ( float( f.paint ) * 16 + 8 ) / wide, gloss = float( f.shine ) * .01f;
        const auto row = [&]( const Seen* s ) {
            const float level = s->v + shines[size_t( s - seen_.data() )] * gloss;
            return ( .5f + hold( level * float( SHADE_WHOLE ), 1, float( SHADES - 2 ) ) ) / high;
        };
        const float va = row( a ), vb = row( b ), vc = row( c );
        if ( a->at.z < NEAR || b->at.z < NEAR || c->at.z < NEAR ) {
            const Point points[3]{ { a->at, u, va }, { b->at, u, vb }, { c->at, u, vc } };
            polygon( points, 3, 65536 );
            continue;
        }
        const float left = std::min( a->x, std::min( b->x, c->x ) ), right = std::max( a->x, std::max( b->x, c->x ) ), top = std::min( a->y, std::min( b->y, c->y ) ), low = std::max( a->y, std::max( b->y, c->y ) );
        if ( right < 0 || low < 0 || left >= w || top >= h ) continue;
        if ( std::ceil( left - .5f ) > std::floor( right - .5f ) || std::ceil( top - .5f ) > std::floor( low - .5f ) ) continue;
        if ( count_ == waiting_.size() ) flush();
        fenix::prepared_face_t& out = waiting_[count_++];
        out.points[0] = { { a->x, a->y, a->at.z }, { u, va } }, out.points[1] = { { b->x, b->y, b->at.z }, { u, vb } }, out.points[2] = { { c->x, c->y, c->at.z }, { u, vc } };
        out.count = 3, out.light = 65536;
        out.min_y = top, out.max_y = low;
    }
}

// The light on it is in its picture already; the place where it is only makes all of it darker or lighter.
void Painter::put( const Skin& skin, const Picture& picture, const Frame& at, const Shade& shade, float size, bool form ) {
    if ( !sees( at.at, skin.reach * size * std::max( size_of( at.up ), size_of( at.right ) ) ) ) return;
    use( picture.pixels.data(), picture.wide, picture.high );
    const float rest = ( shade.light.rest.x * .4f + shade.light.rest.y * .45f + shade.light.rest.z * .15f ) * 1.25f + .1f;
    const auto light = [&]( float above, float sunny ) { return uint32_t( hold( .22f + .95f * rest * above + .38f * shade.light.sun * sunny + shade.more ) * 65536 ); };
    const uint32_t same = light( 1, 1 );
    const V3 sun = canvas_->air().to_sun;
    if ( seen_.size() < skin.corners.size() ) seen_.resize( skin.corners.size() );
    for ( size_t i = 0; i < skin.corners.size(); ++i ) seen_[i].at = eye_.in( at.out( skin.corners[i].at * size ) );
    for ( const Skin::Face& f : skin.faces ) {
        const Skin::Corner *c[3]{ &skin.corners[f.a], &skin.corners[f.b], &skin.corners[f.c] };
        const Point p[3]{ { seen_[f.a].at, c[0]->u, c[0]->v }, { seen_[f.b].at, c[1]->u, c[1]->v }, { seen_[f.c].at, c[2]->u, c[2]->v } };
        if ( dot( cross( p[1].at - p[0].at, p[2].at - p[0].at ), p[0].at ) >= 0 ) continue;
        if ( f.glows || !form ) polygon( p, 3, f.glows ? 65536 : same );
        else {
            const V3 way = unit( at.turn( c[0]->normal + c[1]->normal + c[2]->normal ) );
            polygon( p, 3, light( .92f + .22f * way.y, .45f + 1.35f * hold( dot( way, sun ) ) ) );
        }
    }
}

} // namespace hellyard
