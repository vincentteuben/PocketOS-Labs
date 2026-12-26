//
//  PocketOS Labs - RIZZISTA - picture of a board
//

// Includes
#include "board_view.h"
#include "widgets.h"

#include <algorithm>
#include <cmath>

namespace pocketos::koper {

namespace {

constexpr float BESIDE = 300; // Millimetres; a part farther from the board than this is not looked for.
constexpr uint16_t rgb( int r, int g, int b ) { return uint16_t( ( r >> 3 ) << 11 | ( g >> 2 ) << 5 | b >> 3 ); }

constexpr uint16_t GOLD = rgb( 226, 182, 64 );
constexpr uint16_t LIT = rgb( 255, 244, 150 );
constexpr uint16_t FRONT = rgb( 240, 74, 70 );
constexpr uint16_t REAR = rgb( 58, 130, 246 );
constexpr uint16_t INNER[] = { rgb( 222, 160, 40 ), rgb( 72, 176, 96 ), rgb( 178, 104, 220 ), rgb( 40, 176, 176 ), rgb( 226, 120, 170 ), rgb( 150, 170, 60 ) };

// The board is dark in both themes, so that all layers have the same colours.
constexpr uint16_t BODY_LIGHT = rgb( 126, 36, 50 );
constexpr uint16_t BODY_DARK = rgb( 78, 22, 32 );

constexpr int AREA = 105;   // How strong a copper area is, of 255; the tracks in it stay visible.
constexpr int TRACK = 235;
constexpr int FAR = 95;     // The tracks on the other side than the one that is drawn on.
constexpr int DIMMED = 165; // How much the rest fades beside a chosen net.
constexpr float MARGIN_MM = 2;
constexpr float LARGEST = 60;  // Pixels for a millimetre when a board fits.
constexpr float DEEPEST = 240;
constexpr float READABLE = 5;  // Pixels; letters below this only make a mess.

bool is_light( uint16_t color ) { return ( color >> 11 ) * 2 + ( color >> 5 & 63 ) * 2 + ( color & 31 ) > 120; }

} // namespace


uint16_t BoardView::color_of( const Board& board, int number ) {
    const auto& layer = board.layers[size_t( number )];
    switch ( layer.kind ) {
    case LayerKind::Copper:
        if ( layer.name == "F.Cu" ) return FRONT;
        if ( layer.name == "B.Cu" ) return REAR;
        return INNER[size_t( number - 1 ) % std::size( INNER )];
    case LayerKind::Silk: return layer.back ? rgb( 196, 188, 240 ) : rgb( 250, 248, 240 );
    case LayerKind::Edge: return rgb( 240, 216, 110 );
    case LayerKind::Courtyard: return layer.back ? rgb( 130, 150, 230 ) : rgb( 236, 130, 220 );
    case LayerKind::Fab: return layer.back ? rgb( 130, 160, 190 ) : rgb( 190, 180, 160 );
    case LayerKind::Other: break;
    }
    return rgb( 130, 200, 170 );
}

void BoardView::change( const Board& board ) {
    size_ = board.size.empty() ? board.extent : board.size;
    // A plug can stick out over the edge.
    if ( !board.size.empty() )
        for ( const auto& part : board.parts )
            if ( !part.box.empty() && part.box.overlaps( board.size.grown( BESIDE ) ) ) size_.add( part.box );
    if ( size_.empty() ) size_ = { 0, 0, 100, 80 };
    drawn_.clear();
}

void BoardView::open( const Board& board ) {
    change( board );
    back_ = false;
    upper = -1;
    view.limit( DEEPEST, LARGEST, MARGIN_MM );

    // The drawings for the factory and the copper inside start off, they would
    // cover the board.
    visible.assign( board.layers.size(), false );
    for ( size_t i = 0; i < board.layers.size(); ++i ) {
        const auto& layer = board.layers[i];
        visible[i] = ( layer.kind == LayerKind::Copper && ( layer.name == "F.Cu" || layer.name == "B.Cu" ) ) || layer.kind == LayerKind::Edge || ( layer.kind == LayerKind::Silk && !layer.back );
    }
}

void BoardView::resize( Canvas canvas ) {
    view.resize( canvas );
    ink_.resize( canvas.w, canvas.h );
}

void BoardView::fit( bool at_once, int foot ) {
    Box shown = size_;
    if ( back_ ) shown.x0 = -size_.x1, shown.x1 = -size_.x0;
    view.fit( shown, at_once, foot );
    fitted_ = view.goal_scale();
}

void BoardView::flip() {
    // The same place stays in the middle, so the board turns around it.
    back_ = !back_;
    view.mirror();
}

Point BoardView::to_board( float x, float y ) const {
    const Point p = view.to_sheet( x, y );
    return { back_ ? -p.x : p.x, p.y };
}

Point BoardView::on_screen( Point p ) const {
    return { view.screen_x( back_ ? -p.x : p.x ), view.screen_y( p.y ) };
}


// The mask begins at the corner of the canvas.
void BoardView::put( const Stroke& s, float grow ) {
    const Point a = on_screen( s.a ), b = on_screen( s.b );
    const float x = float( view.canvas().x ), y = float( view.canvas().y );
    ink_.stroke( { a.x - x, a.y - y }, { b.x - x, b.y - y }, s.width * view.scale() + grow );
}

void BoardView::put( const Board& board, const Fill& fill ) {
    const auto& area = view.canvas();
    const Point a = on_screen( { fill.box.x0, fill.box.y0 } ), b = on_screen( { fill.box.x1, fill.box.y1 } );
    const float left = std::min( a.x, b.x ) - float( area.x ), right = std::max( a.x, b.x ) - float( area.x );
    if ( right < 0 || left > float( area.w ) || b.y < float( area.y ) || a.y > float( area.y + area.h ) ) return;
    ink_.begin_area();
    for ( size_t i = 0; i < fill.count; ++i ) {
        const Point p = on_screen( board.points[fill.begin + i] );
        ink_.corner( { p.x - float( area.x ), p.y - float( area.y ) } );
    }
    ink_.end_area();
}

void BoardView::render( PocketOSAppContext& c, const Board& board, const Spotlight& choice ) {
    const auto& area = view.canvas();
    const uint16_t background = c.theme_color( Color::Background );
    const bool light = is_light( background );
    const uint16_t body = light ? BODY_LIGHT : BODY_DARK;
    const float scale = view.scale();
    picture_.assign( size_t( area.w ) * size_t( area.h ), background );

    // Dots at a round distance.
    float step = 1;
    for ( int i = 0; step * scale < 22; ++i ) step *= i % 3 == 1 ? 2.5f : 2.0f;
    const Point corner = view.to_sheet( float( area.x ), float( area.y ) );
    const uint16_t dot = c.theme_color( Color::Surface );
    for ( int row = int( std::ceil( corner.y / step ) );; ++row ) {
        const int y = int( view.screen_y( float( row ) * step ) ) - area.y;
        if ( y >= area.h - 1 ) break;
        if ( y < 0 ) continue;
        for ( int column = int( std::ceil( corner.x / step ) );; ++column ) {
            const int x = int( view.screen_x( float( column ) * step ) ) - area.x;
            if ( x >= area.w - 1 ) break;
            if ( x < 0 ) continue;
            const size_t at = size_t( y ) * size_t( area.w ) + size_t( x );
            picture_[at] = picture_[at + 1] = picture_[at + size_t( area.w )] = picture_[at + size_t( area.w ) + 1] = dot;
        }
    }

    // The board. All outlines go into one area, so an outline inside another
    // is a hole.
    ink_.clear();
    ink_.begin_area();
    for ( const auto& loop : board.outline ) {
        for ( const Point p : loop ) {
            const Point q = on_screen( p );
            ink_.corner( { q.x - float( area.x ), q.y - float( area.y ) } );
        }
        ink_.close_loop();
    }
    ink_.end_area( true );
    ink_.lay( picture_, body, 255 );
    body_ = ink_.mask();

    // Copper from far to near. The pads that are in front are gold.
    std::vector<int> copper;
    for ( size_t i = 0; i < board.layers.size(); ++i )
        if ( board.layers[i].kind == LayerKind::Copper && visible[i] ) copper.push_back( int( i ) );
    if ( !back_ ) std::reverse( copper.begin(), copper.end() );
    if ( const auto top = std::find( copper.begin(), copper.end(), upper ); top != copper.end() ) std::rotate( top, top + 1, copper.end() );
    const auto part_of_pad = []( const auto& shape ) { return shape.part != NO_OWNER; };
    for ( const int number : copper ) {
        const auto& layer = board.layers[size_t( number )];
        const uint16_t color = color_of( board, number );
        const bool near = upper >= 0 ? number == upper : layer.name == ( back_ ? "B.Cu" : "F.Cu" );
        ink_.clear();
        for ( const auto& f : layer.fills )
            if ( f.zone ) put( board, f );
        ink_.lay( picture_, color, AREA );
        ink_.clear();
        for ( const auto& s : layer.strokes )
            if ( !part_of_pad( s ) ) put( s );
        for ( const auto& f : layer.fills )
            if ( !f.zone && !part_of_pad( f ) ) put( board, f );
        texts( layer );
        ink_.lay( picture_, color, upper >= 0 && !near ? FAR : TRACK );
        ink_.clear();
        for ( const auto& s : layer.strokes )
            if ( part_of_pad( s ) ) put( s );
        for ( const auto& f : layer.fills )
            if ( !f.zone && part_of_pad( f ) ) put( board, f );
        ink_.lay( picture_, near ? GOLD : color, near ? 255 : upper >= 0 ? FAR : TRACK );
    }
    if ( !copper.empty() ) {
        ink_.clear();
        for ( const auto& s : board.through.strokes ) put( s );
        for ( const auto& f : board.through.fills ) put( board, f );
        ink_.lay( picture_, GOLD, 255 );
    }

    // A chosen net stays bright while the rest fades. It is shown on every
    // layer, or its way would have gaps.
    if ( choice.net != NO_NET ) {
        copper.clear();
        for ( size_t i = 0; i < board.layers.size(); ++i )
            if ( board.layers[i].kind == LayerKind::Copper ) copper.push_back( int( i ) );
        if ( !back_ ) std::reverse( copper.begin(), copper.end() );
        for ( size_t i = 0; i < picture_.size(); ++i ) picture_[i] = mix( picture_[i], body_[i] > 127 ? body : background, DIMMED );
        const auto lit = [&]( const BoardLayer& layer, uint16_t color, bool zones ) {
            ink_.clear();
            for ( const auto& s : layer.strokes )
                if ( s.net == choice.net && !zones ) put( s );
            for ( const auto& f : layer.fills )
                if ( f.net == choice.net && f.zone == zones ) put( board, f );
            ink_.lay( picture_, color, zones ? AREA + 40 : 255 );
        };
        for ( const int number : copper ) {
            lit( board.layers[size_t( number )], color_of( board, number ), true );
            lit( board.layers[size_t( number )], mix( color_of( board, number ), 0xffff, 90 ), false );
        }
        lit( board.through, LIT, false );
    }
    if ( choice.pad >= 0 ) {
        const auto& pad = board.pads[size_t( choice.pad )];
        const auto& from = [&]( int number ) -> const BoardLayer& { return number < 0 ? board.through : board.layers[size_t( number )]; };
        ink_.clear();
        for ( const auto& [number, at] : pad.strokes ) put( from( number ).strokes[at] );
        for ( const auto& [number, at] : pad.fills ) put( board, from( number ).fills[at] );
        ink_.lay( picture_, 0xffff, 255 );
    }

    // Through a hole one sees what is behind the board.
    ink_.clear();
    for ( const auto& h : board.holes ) put( h.drill );
    ink_.lay( picture_, background, 255 );

    // Drawings and print, those of the far side first. White letters need the
    // board behind them, beside it they are grey.
    const uint16_t beside = light ? c.theme_color( Color::TextMuted ) : c.theme_color( Color::Text );
    for ( const bool far : { true, false } )
        for ( const LayerKind kind : { LayerKind::Other, LayerKind::Fab, LayerKind::Courtyard, LayerKind::Silk, LayerKind::Edge } )
            for ( size_t i = 0; i < board.layers.size(); ++i ) {
                const auto& layer = board.layers[i];
                if ( layer.kind != kind || !visible[i] || ( layer.back != back_ ) != far ) continue;
                ink_.clear();
                for ( const auto& s : layer.strokes ) put( s );
                for ( const auto& f : layer.fills ) put( board, f );
                texts( layer );
                ink_.lay( picture_, color_of( board, int( i ) ), beside, body_, kind == LayerKind::Silk || kind == LayerKind::Edge ? 255 : 200 );
            }
}

void BoardView::texts( const BoardLayer& layer ) {
    const auto& area = view.canvas();
    for ( const auto& t : layer.texts ) {
        if ( t.height * view.scale() < READABLE ) continue;
        const Point at = on_screen( t.at );
        ink_.text( t.value, { at.x - float( area.x ), at.y - float( area.y ) }, t.height * view.scale(), t.width * view.scale(), back_ ? -t.angle : t.angle, t.mirrored != back_, 1 );
    }
}

void BoardView::draw( PocketOSAppContext& c, const Board& board, const Spotlight& choice ) {
    const auto& area = view.canvas();
    if ( area.w <= 0 || area.h <= 0 ) return;
    const Point middle = view.to_sheet( 0, 0 );
    std::vector<float> now{ middle.x, middle.y, view.scale(), float( area.x ), float( area.y ), float( area.w ), float( area.h ), float( back_ ), float( choice.pad ), float( choice.net ), float( upper ), float( c.theme_color( Color::Background ) ) };
    for ( const bool on : visible ) now.push_back( float( on ) );
    if ( now != drawn_ ) {
        render( c, board, choice );
        drawn_ = std::move( now );
    }

    const PocketOSSurface surface{ PocketOSSurfaceFormat::RGB565, uint16_t( area.w ), uint16_t( area.h ), picture_.size() * sizeof( uint16_t ), picture_.data() };
    c.draw_image( PocketOSImage{ PocketOSImageType::RGB565, &surface }, area.x, area.y );

    if ( choice.part != NO_OWNER ) {
        Box box = board.parts[size_t( choice.part )].box;
        if ( back_ ) box = { -box.x1, box.y0, -box.x0, box.y1 };
        if ( !box.empty() ) view.draw_box( c, box, c.theme_color( Color::AccentBright ) );
    }
}

} // namespace pocketos::koper
