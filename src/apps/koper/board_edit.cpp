//
//  PocketOS Labs - RIZZISTA - drawing on a board
//

// Includes
#include "board_edit.h"
#include "uuid.h"
#include "walk.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace pocketos::koper {

namespace {

constexpr int MAX_PADS = 5000; // Of a part that moves with its tracks.
constexpr const char* FORM = "The file does not have the expected form";
constexpr float NEAR = 0.01f;      // Two ends at one place.
constexpr size_t LOST = size_t( -1 );

float distance( Point a, Point b ) { return std::hypot( a.x - b.x, a.y - b.y ); }

// Millimetres as KiCad writes them, without zeros at the end.
std::string number( double value ) {
    char text[40];
    std::snprintf( text, sizeof( text ), "%.6f", value );
    std::string result = text;
    while ( result.back() == '0' ) result.pop_back();
    if ( result.back() == '.' ) result.pop_back();
    return result == "-0" ? "0" : result;
}

// Our own places are sums of floats, so only a tenth of a micrometre counts.
std::string place( Point p ) { return number( std::round( double( p.x ) * 1e4 ) / 1e4 ) + " " + number( std::round( double( p.y ) * 1e4 ) / 1e4 ); }

double exact( std::string_view word ) { return std::strtod( std::string( word ).c_str(), nullptr ); }

int version_of( Node root ) { return std::atoi( std::string( root.find( "version" ).word( 1 ) ).c_str() ); }

std::string identity( int version, bool automatic ) {
    const std::string id = automatic ? new_uuid( BY_AUTO ) : new_uuid();
    return version >= 20231120 ? "(uuid \"" + id + "\")" : "(tstamp " + id + ")";
}

// What copper of one net hangs at a place, apart from track (own).
struct Around {
    std::vector<int> tracks; // With an end there.
    bool stop = false;       // A pad, a via, or a track that goes on.
    int pad = -1;
};

Around look( const Desk& desk, int own, Point at ) {
    const auto& copper = desk.copper();
    const auto& board = desk.board();
    const auto& t = board.tracks[size_t( own )];
    Around result;
    copper.around( { at, at, 0, 0, copper.bit( t.layer ) }, NEAR, [&]( int k ) {
        const auto& q = copper.pieces[size_t( k )];
        const auto& item = copper.items[size_t( q.item )];
        if ( item.net != t.net || !( q.layers & copper.bit( t.layer ) ) ) return;
        if ( item.kind == Copper::Kind::Hole || item.kind == Copper::Kind::Edge || item.kind == Copper::Kind::Area || item.kind == Copper::Kind::Barred ) return;
        if ( item.kind == Copper::Kind::Track && item.index == own ) return;
        if ( Copper::distance( { at, at, 0, 0, 0 }, q ) > NEAR ) return;
        if ( item.kind != Copper::Kind::Track ) {
            result.stop = true;
            if ( item.kind == Copper::Kind::Pad ) result.pad = item.index;
            return;
        }
        const auto& other = board.tracks[size_t( item.index )];
        if ( distance( other.a, at ) > NEAR && distance( other.b, at ) > NEAR ) result.stop = true;
        else if ( std::find( result.tracks.begin(), result.tracks.end(), item.index ) == result.tracks.end() ) result.tracks.push_back( item.index );
    } );
    // A pad can be a filled shape without a side nearby.
    for ( size_t i = 0; i < board.pads.size() && !result.stop; ++i ) {
        const auto& pad = board.pads[i];
        if ( pad.net != t.net || distance( pad.at, at ) > 50 ) continue;
        for ( const auto& [layer, fill] : pad.fills )
            if ( ( layer < 0 || layer == t.layer ) && board.inside( ( layer < 0 ? board.through : board.layers[size_t( layer )] ).fills[fill], at ) ) result.stop = true, result.pad = int( i );
    }
    return result;
}

// Follows the tracks from (track) over its end at (at). Returns the last place.
Point follow( const Desk& desk, int track, Point at, std::vector<int>& found, Around& last ) {
    const auto& tracks = desk.board().tracks;
    for ( ;; ) {
        last = look( desk, track, at );
        if ( last.stop || last.tracks.size() != 1 ) return at;
        track = last.tracks[0];
        if ( std::find( found.begin(), found.end(), track ) != found.end() ) return at;
        found.push_back( track );
        const auto& t = tracks[size_t( track )];
        at = distance( t.a, at ) <= distance( t.b, at ) ? t.b : t.a;
    }
}

} // namespace


const char* Desk::open( std::string text, const Rules& rules ) {
    text_ = std::move( text );
    rules_ = rules;
    const char* error = board_.load( text_ );
    if ( !error ) rules_.follow( board_ );
    return error;
}

const Copper& Desk::copper() const {
    if ( !copper_ ) copper_ = std::make_unique<Copper>( board_, rules_ );
    return *copper_;
}

const Copper::Result& Desk::faults() const {
    if ( !faults_ ) faults_ = copper().check();
    return *faults_;
}

Run run_of( const Desk& desk, int track ) {
    Run run;
    run.tracks.push_back( track );
    const auto& t = desk.board().tracks[size_t( track )];
    Around last;
    follow( desk, track, t.a, run.tracks, last );
    follow( desk, track, t.b, run.tracks, last );
    for ( const int i : run.tracks ) run.length += distance( desk.board().tracks[size_t( i )].a, desk.board().tracks[size_t( i )].b );
    return run;
}

Grip grip_at( const Desk& desk, Point p, float reach, uint64_t layers ) {
    const auto& copper = desk.copper();
    const auto& board = desk.board();
    Grip grip;
    float nearest = reach;
    // A pad or via goes before a track, because a track ends in its middle.
    const auto take = [&]( Grip::Kind kind, const Copper::Item& item, float away ) {
        const bool better = kind != Grip::Kind::Track && grip.kind == Grip::Kind::Track;
        const bool worse = kind == Grip::Kind::Track && grip.kind != Grip::Kind::Track && grip.kind != Grip::Kind::Nothing;
        if ( worse || ( !better && away >= nearest ) ) return;
        nearest = away;
        grip = { kind, item.index, item.net, item.at, item.layers };
    };
    copper.around( { p, p, 0, 0, layers }, reach, [&]( int k ) {
        const auto& q = copper.pieces[size_t( k )];
        const auto& item = copper.items[size_t( q.item )];
        if ( !( q.layers & layers ) || item.index < 0 ) return;
        const float away = std::max( 0.0f, Copper::distance( { p, p, 0, 0, 0 }, q ) );
        if ( away >= reach ) return;
        if ( item.kind == Copper::Kind::Pad ) take( Grip::Kind::Pad, item, away + distance( item.at, p ) * 1e-3f );
        if ( item.kind == Copper::Kind::Via ) take( Grip::Kind::Via, item, away + distance( item.at, p ) * 1e-3f );
        if ( item.kind == Copper::Kind::Track ) take( Grip::Kind::Track, item, away + distance( { ( q.a.x + q.b.x ) / 2, ( q.a.y + q.b.y ) / 2 }, p ) * 1e-5f );
    } );
    for ( size_t i = 0; i < copper.items.size(); ++i ) {
        const auto& item = copper.items[i];
        if ( item.kind != Copper::Kind::Pad || !( item.layers & layers ) || distance( item.at, p ) > 50 ) continue;
        for ( const auto& [layer, fill] : board.pads[size_t( item.index )].fills )
            if ( board.inside( ( layer < 0 ? board.through : board.layers[size_t( layer )] ).fills[fill], p ) ) take( Grip::Kind::Pad, item, distance( item.at, p ) * 1e-3f );
    }
    if ( grip.kind == Grip::Kind::Track ) {
        // On the middle of the track, and at its end when that is close.
        const auto& t = board.tracks[size_t( grip.index )];
        const float dx = t.b.x - t.a.x, dy = t.b.y - t.a.y, length = dx * dx + dy * dy;
        const float at = length > 0 ? std::clamp( ( ( p.x - t.a.x ) * dx + ( p.y - t.a.y ) * dy ) / length, 0.0f, 1.0f ) : 0;
        grip.at = { t.a.x + at * dx, t.a.y + at * dy };
        const Point end = distance( t.a, grip.at ) < distance( t.b, grip.at ) ? t.a : t.b;
        if ( t.curved || distance( end, grip.at ) < std::max( reach, t.width ) ) grip.at = end;
    }
    return grip;
}


BoardEdit::BoardEdit( Project& project, std::string file, DeskPointer desk ) : project_( project ), file_( std::move( file ) ), desk_( std::move( desk ) ) {
    tree_.parse( desk_->text() );
}

// The words for a net, as other copper of this file has them.
std::string BoardEdit::net_text( int net ) const {
    const auto& board = desk_->board();
    size_t source = 0;
    for ( const auto& p : board.pads )
        if ( p.net == net ) source = p.source;
    for ( const auto& t : board.tracks )
        if ( t.net == net ) source = t.source;
    for ( const auto& v : board.vias )
        if ( v.net == net ) source = v.source;
    const Node known = tree_.list_at( source ).find( "net" ), first = known.at( 1 );
    if ( !source || !first ) return {};
    return first.quoted() ? "(net \"" + escaped( std::string( first.text() ) ) + "\")" : "(net " + std::string( first.text() ) + ")";
}

std::string BoardEdit::segment( Point a, Point b, float width, int layer, int net, bool automatic ) const {
    return "(segment (start " + place( a ) + ") (end " + place( b ) + ") (width " + number( std::round( double( width ) * 1e4 ) / 1e4 ) + ") (layer \"" + desk_->board().layers[size_t( layer )].written + "\") " +
        net_text( net ) + " " + identity( version_of( tree_.root() ), automatic ) + ")";
}

std::string BoardEdit::via( const NewVia& v, bool automatic ) const {
    const auto written = [&]( const char* name ) {
        const int layer = desk_->board().layer( name );
        return layer < 0 ? std::string( name ) : desk_->board().layers[size_t( layer )].written;
    };
    return "(via (at " + place( v.at ) + ") (size " + number( std::round( double( v.size ) * 1e4 ) / 1e4 ) + ") (drill " + number( std::round( double( v.drill ) * 1e4 ) / 1e4 ) + ") (layers \"" + written( "F.Cu" ) + "\" \"" + written( "B.Cu" ) + "\") " + net_text( v.net ) + " " +
        identity( version_of( tree_.root() ), automatic ) + ")";
}

// New copper comes behind the last track, or else behind the drawings.
Project::Edit BoardEdit::behind( const std::vector<std::string>& items ) const {
    Node track, last;
    for ( Node item = tree_.root().first(); item; item = item.next() ) {
        const auto name = item.name();
        if ( name == "segment" || name == "arc" || name == "via" ) track = item;
        if ( item.list() && name != "zone" && name != "group" && name != "generated" && name != "embedded_fonts" && name != "embedded_files" ) last = item;
    }
    Project::Edit edit{ ( track ? track : last ).end(), 0, "" };
    for ( const auto& item : items ) edit.text += ( version_of( tree_.root() ) >= 20240000 ? "\n\t" : "\n  " ) + item;
    return edit;
}

// Takes a whole item away, with the empty line it would leave.
Project::Edit BoardEdit::without( size_t source ) const {
    const auto& text = desk_->text();
    const Node item = tree_.list_at( source );
    size_t begin = source;
    while ( begin && ( text[begin - 1] == ' ' || text[begin - 1] == '\t' ) ) --begin;
    if ( begin && text[begin - 1] == '\n' ) --begin;
    if ( begin && text[begin - 1] == '\r' ) --begin;
    return { begin, item ? item.end() - begin : 0, "" };
}

std::string BoardEdit::commit( std::vector<Project::Edit> edits, const std::string& undone, bool strict ) {
    remark_.clear();
    std::stable_sort( edits.begin(), edits.end(), []( const auto& a, const auto& b ) { return a.at < b.at; } );
    std::string text;
    size_t done = 0;
    for ( const auto& e : edits ) {
        if ( e.at < done || e.at + e.length > desk_->text().size() ) return FORM;
        text.append( desk_->text(), done, e.at - done );
        text += e.text;
        done = e.at + e.length;
    }
    text.append( desk_->text(), done, std::string::npos );

    auto next = std::make_shared<Desk>();
    if ( const char* error = next->open( std::move( text ), desk_->rules() ) ) return error;

    // Where something of the new text was before.
    const auto old = [&]( size_t at ) {
        size_t begin = 0, here = 0; // The same place in the old and in the new text.
        for ( const auto& e : edits ) {
            if ( at < here + ( e.at - begin ) ) break;
            here += e.at - begin;
            if ( at < here + e.text.size() ) return LOST;
            here += e.text.size();
            begin = e.at + e.length;
        }
        return begin + ( at - here );
    };
    // The lists of faults have an end, these do not.
    using Key = std::array<size_t, 3>;
    std::map<Key, int> known;
    const auto key = []( size_t rule, size_t one, size_t other ) { return Key{ rule, std::min( one, other ), std::max( one, other ) }; };
    const auto counts = []( size_t rule ) { return rule != size_t( BoardRule::Open ) && rule != size_t( BoardRule::LooseEnd ) && rule != size_t( BoardRule::OldArea ); };
    int areas = 0;
    if ( strict && !next->faults().complete ) return "This board has too much to check a change, so only KiCad can do this";
    for ( const auto& f : desk_->faults().all ) {
        if ( counts( f[0] ) ) ++known[key( f[0], f[1], f[2] )];
        areas -= f[0] == size_t( BoardRule::OldArea );
    }
    for ( const auto& f : next->faults().all ) {
        areas += f[0] == size_t( BoardRule::OldArea );
        if ( !strict || !counts( f[0] ) || --known[key( f[0], f[1] ? old( f[1] ) : 0, f[2] ? old( f[2] ) : 0 )] >= 0 ) continue;
        std::string words = describe( BoardRule( f[0] ) );
        for ( const auto& told : next->faults().faults )
            if ( size_t( told.rule ) == f[0] && told.one == f[1] && told.other == f[2] && !told.detail.empty() ) return words + ": " + told.detail;
        return words;
    }

    if ( const auto error = project_.change_board( file_, desk_->text(), std::move( edits ), undone ); !error.empty() ) return error;
    if ( areas > 0 ) remark_ = "A copper area must be filled again; KiCad does that with the key B";
    desk_ = std::move( next );
    tree_.parse( desk_->text() );
    return {};
}


std::string BoardEdit::draw_track( const Trip& trip, std::vector<Point>& way ) {
    if ( trip.net == NO_NET ) return "It has no net, so nothing belongs there";
    if ( trip.width < desk_->rules().track - 0.0008f ) return "The rules of this board ask for a wider track";
    const auto found = find_way( desk_->copper(), trip );
    if ( found.points.empty() ) return found.problem.empty() ? "There is no way" : "There is no way around " + found.problem;
    std::vector<std::string> items;
    for ( size_t i = 1; i < found.points.size(); ++i ) items.push_back( segment( found.points[i - 1], found.points[i], trip.width, trip.layer, trip.net, false ) );
    const auto name = desk_->board().nets[size_t( trip.net )];
    if ( const auto error = commit( { behind( items ) }, "The new track of " + name + " is gone" ); !error.empty() ) return error;
    way = found.points;
    return {};
}

std::string BoardEdit::place_via( int net, Point at ) {
    if ( net == NO_NET ) return "It has no net, so nothing belongs there";
    if ( desk_->board().copper < 2 ) return "This board has copper on one side only";
    // KiCad gives a via that stands alone in a copper area the net of that area.
    if ( const auto grip = grip_at( *desk_, at, NEAR, desk_->copper().all_layers() ); grip.net != net || grip.kind == Grip::Kind::Nothing ) return "A via belongs on a track of its own net";
    const auto& c = desk_->copper().classes[size_t( net )];
    const Copper::Fresh fresh{ { at, at, c.via / 2, 0, desk_->copper().all_layers() }, net, c.drill, -1 };
    if ( const auto name = desk_->copper().blocked( fresh ); !name.empty() ) return "No room for a via, too close to " + name;
    return commit( { behind( { via( { at, net, c.via, c.drill }, false ) } ) }, "The new via of " + desk_->board().nets[size_t( net )] + " is gone" );
}

// Adds new text to (edits), but not inside something that goes.
void BoardEdit::beside( std::vector<Project::Edit>& edits, Project::Edit last ) {
    std::sort( edits.begin(), edits.end(), []( const auto& a, const auto& b ) { return a.at < b.at; } );
    for ( const auto& e : edits )
        if ( e.length && last.at >= e.at && last.at <= e.at + e.length ) last.at = e.at + e.length;
    edits.push_back( std::move( last ) );
}

DeskPointer BoardEdit::without_auto( const Desk& desk ) {
    std::vector<size_t> sources;
    for ( const auto& t : desk.board().tracks )
        if ( t.automatic && !t.locked ) sources.push_back( t.source );
    for ( const auto& v : desk.board().vias )
        if ( v.automatic && !v.locked ) sources.push_back( v.source );
    if ( sources.empty() ) return nullptr;
    std::sort( sources.begin(), sources.end() );
    std::string text;
    size_t done = 0;
    Tree tree;
    tree.parse( desk.text() );
    for ( const size_t source : sources ) {
        text.append( desk.text(), done, source - done );
        done = tree.list_at( source ).end();
    }
    text.append( desk.text(), done, std::string::npos );
    auto result = std::make_shared<Desk>();
    if ( result->open( std::move( text ), desk.rules() ) ) return nullptr;
    return result;
}

std::string BoardEdit::draw_all( const std::vector<NewTrack>& tracks, const std::vector<NewVia>& vias, const Desk* from ) {
    const auto& board = desk_->board();
    // The other board can count its nets in another way.
    std::map<std::string, int> numbers;
    if ( from )
        for ( size_t i = 0; i < board.net_names.size(); ++i ) numbers.insert( { board.net_names[i], int( i ) } );
    const auto net = [&]( int number ) {
        if ( !from ) return number;
        const auto own = numbers.find( from->board().net_names[size_t( number )] );
        return own == numbers.end() ? NO_NET : own->second;
    };
    std::vector<std::string> items;
    for ( const auto& t : tracks ) items.push_back( segment( t.a, t.b, t.width, t.layer, net( t.net ), true ) );
    for ( const auto& v : vias ) items.push_back( via( { v.at, net( v.net ), v.size, v.drill }, true ) );
    if ( items.empty() ) return "There is no way for any of them";
    std::vector<Project::Edit> edits;
    if ( from ) {
        for ( const auto& t : board.tracks )
            if ( t.automatic && !t.locked ) edits.push_back( without( t.source ) );
        for ( const auto& v : board.vias )
            if ( v.automatic && !v.locked ) edits.push_back( without( v.source ) );
    }
    beside( edits, behind( items ) );
    return commit( std::move( edits ), from ? "The drawing before this one is back" : "The tracks that were drawn at once are gone" );
}

std::string BoardEdit::remove_run( int track ) {
    const auto& tracks = desk_->board().tracks;
    std::vector<Project::Edit> edits;
    for ( const int i : run_of( *desk_, track ).tracks ) {
        if ( tracks[size_t( i )].locked ) return "This track is locked in KiCad";
        edits.push_back( without( tracks[size_t( i )].source ) );
    }
    const int net = tracks[size_t( track )].net;
    return commit( std::move( edits ), "The track" + ( net == NO_NET ? "" : " of " + desk_->board().nets[size_t( net )] ) + " is back" );
}

std::string BoardEdit::remove_via( int via ) {
    const auto& v = desk_->board().vias[size_t( via )];
    if ( v.locked ) return "This via is locked in KiCad";
    return commit( { without( v.source ) }, "The via" + ( v.net == NO_NET ? "" : " of " + desk_->board().nets[size_t( v.net )] ) + " is back" );
}


std::string BoardEdit::remove_part( int index ) {
    const auto& part = desk_->board().parts[size_t( index )];
    if ( part.locked ) return part.reference + " is locked in KiCad";
    return commit( { without( part.source ) }, part.reference + " is back" );
}


// A track that begins at the part, up to where it ends.
struct BoardEdit::Lead {
    std::vector<int> tracks;
    Point near, far;      // (near) is on the part.
    bool far_moves = false; // The other end is on the same part.
    bool loose = false;     // The other end is on nothing.
    bool automatic = true;  // All of it is from Auto.
};

std::string BoardEdit::move_part( int part, Point by ) { return shift( part, by, false ); }
std::string BoardEdit::turn_part( int part ) { return shift( part, {}, true ); }

std::string BoardEdit::shift( int index, Point by, bool turn ) {
    const DeskPointer before = desk_;
    const auto& board = before->board();
    const auto& part = board.parts[size_t( index )];
    if ( part.locked ) return part.reference + " is locked in KiCad";
    if ( part.pads > MAX_PADS ) return part.reference + " has too many pads to move it here";
    if ( part.own_areas ) return part.reference + " has a copper area of its own, so only KiCad can move it";
    const Node item = tree_.list_at( part.source ), at = item.find( "at" );
    if ( !at.at( 2 ) ) return FORM;

    std::vector<Project::Edit> edits;
    const auto angled = [&]( Node place, bool always ) {
        // The angle stands behind x and y, and can be left out when it is zero.
        const Node angle = place.at( 3 );
        const bool there = angle && !angle.text().empty() && ( std::isdigit( uint8_t( angle.text()[0] ) ) || angle.text()[0] == '-' || angle.text()[0] == '.' );
        double value = std::fmod( ( there ? exact( angle.text() ) : 0 ) + 90, 360 );
        const std::string text = number( value );
        if ( there ) edits.push_back( { angle.position(), angle.text().size(), text } );
        else if ( value != 0 || always ) edits.push_back( { place.at( 2 ).position() + place.at( 2 ).text().size(), 0, " " + text } );
    };
    if ( by.x != 0 || by.y != 0 )
        for ( const int axis : { 1, 2 } ) {
            const Node n = at.at( size_t( axis ) );
            edits.push_back( { n.position(), n.text().size(), number( exact( n.text() ) + std::round( double( axis == 1 ? by.x : by.y ) * 1e4 ) / 1e4 ) } );
        }
    // A name that can be read above the part is also there after the turn.
    const auto stays_above = [&]( Node place ) {
        const double turned = std::fmod( std::fabs( exact( place.word( 3 ) ) ), 360 );
        if ( part.box.empty() || turned > 0.5 ) return false;
        const float c = std::cos( part.angle * 0.01745329f ), s = std::sin( part.angle * 0.01745329f );
        const Point own{ place.value( 1 ), place.value( 2 ) }, away{ own.x * c + own.y * s, own.y * c - own.x * s };
        const Box& box = part.box;
        const float above = box.y0 - part.at.y - away.y;
        if ( above < 0 || above > 3 || std::fabs( part.at.x + away.x - box.center().x ) > 0.2f ) return false;
        // The place in the turned part that is as far above its new box.
        const Point next{ box.center().y - part.at.y, part.at.x - box.x1 - above };
        const Point inside{ next.x * -s - next.y * c, next.x * c - next.y * s };
        for ( const int axis : { 1, 2 } ) {
            const Node n = place.at( size_t( axis ) );
            edits.push_back( { n.position(), n.text().size(), number( std::round( double( axis == 1 ? inside.x : inside.y ) * 1e4 ) / 1e4 ) } );
        }
        return true;
    };
    if ( turn ) {
        angled( at, false );
        for ( Node n = item.first(); n; n = n.next() ) {
            const auto name = n.name();
            if ( name == "fp_text_box" || name == "table" || name == "image" ) return part.reference + " has a text box or a picture, so only KiCad can turn it";
            const Node place = n.find( "at" );
            if ( ( name != "pad" && name != "fp_text" && name != "property" ) || !place.at( 2 ) ) continue;
            const bool title = ( name == "property" && n.word( 1 ) == "Reference" ) || ( name == "fp_text" && n.word( 1 ) == "reference" );
            if ( !title || !stays_above( place ) ) angled( place, name != "pad" );
        }
    }
    const auto moved = [&]( Point p ) {
        if ( !turn ) return Point{ p.x + by.x, p.y + by.y };
        const Point away{ p.x - part.at.x, p.y - part.at.y };
        return Point{ part.at.x + away.y, part.at.y - away.x };
    };

    // The tracks that hang on this part go, and come back in another way.
    std::vector<Lead> leads;
    std::set<int> used;
    for ( size_t i = 0; i < board.tracks.size(); ++i ) {
        const auto& t = board.tracks[i];
        if ( t.net == NO_NET || used.count( int( i ) ) || !part.box.grown( 2 ).overlaps( Box{ std::min( t.a.x, t.b.x ), std::min( t.a.y, t.b.y ), std::max( t.a.x, t.b.x ), std::max( t.a.y, t.b.y ) } ) ) continue;
        for ( const bool second : { false, true } ) {
            const Point near = second ? t.b : t.a;
            const auto there = look( *before, int( i ), near );
            if ( there.pad < 0 || board.pads[size_t( there.pad )].part != index ) continue;
            Lead lead;
            lead.tracks.push_back( int( i ) );
            lead.near = near;
            Around last;
            lead.far = follow( *before, int( i ), second ? t.a : t.b, lead.tracks, last );
            lead.far_moves = last.pad >= 0 && board.pads[size_t( last.pad )].part == index;
            lead.loose = !last.stop && last.tracks.empty();
            for ( const int k : lead.tracks ) {
                if ( board.tracks[size_t( k )].locked ) return "A track on " + part.reference + " is locked in KiCad";
                used.insert( k );
                lead.automatic = lead.automatic && board.tracks[size_t( k )].automatic;
            }
            leads.push_back( std::move( lead ) );
            break;
        }
    }
    for ( const int i : used ) edits.push_back( without( board.tracks[size_t( i )].source ) );
    std::sort( leads.begin(), leads.end(), [&]( const Lead& a, const Lead& b ) { return distance( moved( a.near ), a.far ) < distance( moved( b.near ), b.far ); } );
    const std::string undone = part.reference + " is back where it was";
    std::vector<Project::Edit> bare = edits;

    int open = 0;
    std::set<std::string> in_way; // Nets with a track from Auto where the part goes.
    const auto attempt = [&]() -> std::string {
        // First without its tracks: does the part itself have room there?
        open = 0;
        std::string text = before->text();
        auto last_first = bare;
        std::stable_sort( last_first.begin(), last_first.end(), []( const auto& a, const auto& b ) { return a.at > b.at; } );
        for ( const auto& e : last_first ) text.replace( e.at, e.length, e.text );
        Desk trial;
        if ( const char* error = trial.open( std::move( text ), before->rules() ) ) return error;
        const auto& nets = trial.board().nets;

        std::vector<std::string> fresh;
        Copper copper( trial.board(), trial.rules() );
        for ( const auto& lead : leads ) {
            if ( lead.loose ) continue;
            const auto& t = board.tracks[size_t( lead.tracks[0] )];
            const Point to = lead.far_moves ? moved( lead.far ) : lead.far;
            const auto net = std::find( nets.begin(), nets.end(), board.nets[size_t( t.net )] );
            if ( net == nets.end() ) return FORM;
            const Trip trip{ int( net - nets.begin() ), moved( lead.near ), to, t.layer, t.width };
            const auto way = find_way( copper, trip );
            if ( way.points.empty() && distance( trip.from, trip.to ) > NEAR ) ++open;
            for ( size_t i = 1; i < way.points.size(); ++i ) {
                copper.lay( { { way.points[i - 1], way.points[i], t.width / 2, 0, copper.bit( t.layer ) }, trip.net, 0, -1 } );
                fresh.push_back( segment( way.points[i - 1], way.points[i], t.width, t.layer, t.net, lead.automatic ) );
            }
        }
        edits = bare;
        if ( !fresh.empty() ) {
            // Behind a track that stays, so that both pieces of text do not overlap.
            beside( edits, behind( fresh ) );
        }
        std::string error = commit( edits, undone );
        if ( !error.empty() && !fresh.empty() ) {
            // Rather without tracks than not at all.
            open = int( leads.size() );
            error = commit( bare, undone );
        }
        if ( error.empty() ) return error;

        std::set<size_t> bad;
        for ( const auto& f : trial.faults().all )
            if ( f[0] != size_t( BoardRule::Open ) && f[0] != size_t( BoardRule::LooseEnd ) && f[0] != size_t( BoardRule::OldArea ) ) bad.insert( { f[1], f[2] } );
        const auto look_at = [&]( const auto& items ) {
            for ( const auto& item : items )
                if ( item.automatic && !item.locked && item.net != NO_NET && bad.count( item.source ) ) in_way.insert( nets[size_t( item.net )] );
        };
        look_at( trial.board().tracks );
        look_at( trial.board().vias );
        return error;
    };

    std::string error = attempt();
    if ( !error.empty() && !in_way.empty() ) {
        // Tracks from Auto give way: it can draw them again. Those of the user do not.
        const auto goes = [&]( const auto& item ) { return item.automatic && !item.locked && item.net != NO_NET && in_way.count( board.nets[size_t( item.net )] ); };
        for ( size_t i = 0; i < board.tracks.size(); ++i )
            if ( goes( board.tracks[i] ) && !used.count( int( i ) ) ) bare.push_back( without( board.tracks[i].source ) );
        for ( const auto& v : board.vias )
            if ( goes( v ) ) bare.push_back( without( v.source ) );
        error = attempt();
        if ( error.empty() ) remark_ = "Tracks of Auto were in the way and are gone. Press Auto to draw them again" + ( remark_.empty() ? "" : ". " + remark_ );
    }
    if ( error.empty() && open ) remark_ = ( open == 1 ? "1 connection is" : std::to_string( open ) + " connections are" ) + std::string( " open again, there was no way for " ) + ( open == 1 ? "it" : "them" ) + ( remark_.empty() ? "" : ". " + remark_ );
    return error;
}


bool BoardEdit::rectangle( const Desk& desk, Box& box ) {
    const auto& board = desk.board();
    const int edge = board.layer( "Edge.Cuts" );
    if ( edge < 0 || board.layers[size_t( edge )].strokes.size() != 4 ) return false;
    const auto& strokes = board.layers[size_t( edge )].strokes;
    for ( const auto& s : strokes )
        if ( s.source != strokes[0].source || s.part != NO_OWNER || ( s.a.x != s.b.x && s.a.y != s.b.y ) ) return false;
    box = board.size;
    return !box.empty();
}

std::string BoardEdit::resize( float width, float height ) {
    Box box;
    if ( !rectangle( *desk_, box ) ) return "Only a plain rectangle can get another size here";
    if ( !( width >= 5 && height >= 5 && width <= 1000 && height <= 1000 ) ) return "Between 5 and 1000 mm, please";
    const auto& board = desk_->board();
    const Box next{ box.x0, box.y0, box.x0 + width, box.y0 + height };
    const auto outside = [&]( Point p ) { return box.contains( p ) && !next.contains( p ); };
    for ( const auto& p : board.pads )
        if ( outside( p.at ) ) return "Then " + ( p.part == NO_OWNER ? std::string( "a pad" ) : board.parts[size_t( p.part )].reference ) + " would be outside the board";
    for ( const auto& t : board.tracks )
        if ( outside( t.a ) || outside( t.b ) ) return "Then a track would be outside the board";
    for ( const auto& v : board.vias )
        if ( outside( v.at ) ) return "Then a via would be outside the board";

    const Node item = tree_.list_at( board.layers[size_t( board.layer( "Edge.Cuts" ) )].strokes[0].source );
    const Node start = item.find( "start" ), end = item.find( "end" );
    if ( item.name() != "gr_rect" || !start.at( 2 ) || !end.at( 2 ) ) return "Only a plain rectangle can get another size here";
    const double x = std::min( exact( start.word( 1 ) ), exact( end.word( 1 ) ) ), y = std::min( exact( start.word( 2 ) ), exact( end.word( 2 ) ) );
    const auto pair = []( const char* name, double x, double y ) { return std::string( "(" ) + name + " " + number( x ) + " " + number( y ) + ")"; };
    return commit( { { start.position(), start.end() - start.position(), pair( "start", x, y ) },
        { end.position(), end.end() - end.position(), pair( "end", x + std::round( double( width ) * 1e3 ) / 1e3, y + std::round( double( height ) * 1e3 ) / 1e3 ) } }, "The board has its old size again" );
}

} // namespace pocketos::koper
