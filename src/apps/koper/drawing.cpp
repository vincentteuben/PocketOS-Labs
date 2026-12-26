//
//  PocketOS Labs - RIZZISTA - drawing in a project
//
//  Each action works on a draft of the files. The draft is read again, and only
//  when every connection is as promised it takes the place of the files.
//
//     file text -> Draft -> Circuit -> Draft -> read again, compare -> commit
//

// Includes
#include "parts.h"
#include "project.h"
#include "walk.h"

#include <cmath>
#include <random>

namespace pocketos::koper {

namespace {

constexpr const char* FORM = "The file does not have the expected form";
constexpr const char* UNSAFE = "That would change other connections";
constexpr const char* TOUCHES = "It would touch another line there";
constexpr float TEXT_PITCH = 2.54f;

// Everything that KiCad writes behind the drawing itself.
bool is_tail( Node item ) {
    const auto name = item.name();
    return name == "sheet_instances" || name == "symbol_instances" || name == "embedded_fonts" || name == "embedded_files";
}

int version_of( Node root ) {
    return int( std::atoi( std::string( root.find( "version" ).word( 1 ) ).c_str() ) );
}

// KiCad 6 keeps the names of all parts in the first sheet.
bool names_in_table( int version ) { return version < 20221110; }

std::string new_uuid( int version ) {
    static std::mt19937 dice( std::random_device{}() );
    constexpr char DIGITS[] = "0123456789abcdef";
    std::string result;
    for ( const char c : std::string( "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx" ) )
        result += c == 'x' ? DIGITS[dice() % 16] : c == 'y' ? DIGITS[8 + dice() % 4] : c;
    return version >= 20231120 ? '"' + result + '"' : result;
}

std::string plain( const std::string& uuid ) {
    return uuid.front() == '"' ? uuid.substr( 1, uuid.size() - 2 ) : uuid;
}

std::string at_text( Knot k ) { return millimetres( k.x ) + " " + millimetres( k.y ); }

Node item_at( Node root, size_t source ) {
    for ( Node item = root.first(); item; item = item.next() )
        if ( item.list() && item.position() == source ) return item;
    return {};
}

Node library_part( Node root, std::string_view key ) {
    for ( Node part = root.find( "lib_symbols" ).first(); part; part = part.next() )
        if ( part.name() == "symbol" && part.word( 1 ) == key ) return part;
    return {};
}

// The unit in a name such as R_1_1; zero is for all units.
int unit_of( Node drawing ) {
    const std::string name( drawing.word( 1 ) );
    const size_t last = name.rfind( '_' );
    const size_t before = last == std::string::npos || !last ? std::string::npos : name.rfind( '_', last - 1 );
    return before == std::string::npos ? 0 : std::atoi( name.c_str() + before + 1 );
}

std::vector<Knot> pins_of( const Schematic& sheet, int index ) {
    std::vector<Knot> result;
    for ( const auto& pin : sheet.symbols[size_t( index )].pins ) result.push_back( knot( pin.end ) );
    return result;
}

// The letters of a name: how long, how high, and where they are now.
struct Letters {
    float length = 0;
    float height = 1.27f;
    bool boxed = false; // A global or hierarchical label stands on its place, others above it.
    Box own;
};

// How much the letters would stand on at an angle.
int trouble( const Schematic& sheet, Knot at, const Letters& l, int angle ) {
    const Point p = point( at );
    const float length = l.length * 1.1f + ( l.boxed ? 2 * l.height : 0 );
    const float low = l.boxed ? l.height * 0.8f : l.height * 1.4f, high = l.boxed ? l.height * 0.8f : -0.2f;
    const Box box = angle == 0 ? Box{ p.x + 0.2f, p.y - low, p.x + length, p.y + high } : angle == 180 ? Box{ p.x - length, p.y - low, p.x - 0.2f, p.y + high }
        : angle == 90 ? Box{ p.x - low, p.y - length, p.x + high, p.y - 0.2f } : Box{ p.x - low, p.y + 0.2f, p.x + high, p.y + length };
    int number = 0;
    for ( const auto& line : sheet.lines ) {
        if ( line.role == Role::Label ) continue;
        Box place;
        place.add( line.a );
        place.add( line.b );
        number += place.grown( 0.01f ).overlaps( box );
    }
    for ( const auto& t : sheet.texts ) {
        const Point c = t.box().center();
        number += t.box().overlaps( box ) && !( t.role == Role::Label && l.own.contains( c ) );
    }
    for ( const auto& s : sheet.symbols ) number += !s.body.empty() && s.body.overlaps( box );
    return number;
}

// The angle that reads best for a name, or -1 when there is nothing to name.
// The letters run away from a pin, and along a line.
int best_angle( const Schematic& sheet, const Circuit& circuit, Knot at, const Letters& letters ) {
    int angle = -1;
    for ( const auto& l : circuit.lines ) {
        if ( l.bus || !Circuit::on_line( l, at ) ) continue;
        const bool end = l.a == at || l.b == at;
        const Knot other = l.a == at ? l.b : l.a;
        if ( l.a.y == l.b.y ) angle = end && other.x < at.x ? 180 : 0;
        else angle = end && other.y > at.y ? 270 : 90;
        if ( letters.boxed && end ) angle = ( angle + 180 ) % 360;
        break;
    }
    for ( const auto& t : circuit.terminals )
        if ( t.at == at && t.kind == Circuit::Kind::Pin && angle < 0 ) angle = t.in.x > 0 ? 180 : t.in.x < 0 ? 0 : t.in.y > 0 ? 90 : 270;
    if ( angle < 0 ) return angle;

    int least = trouble( sheet, at, letters, angle );
    for ( const int way : { ( angle + 180 ) % 360, 0, 90, 180, 270 } )
        if ( const int number = trouble( sheet, at, letters, way ); number < least ) least = number, angle = way;
    return angle;
}

} // namespace


// One change in the making.
class Draft {
public:
    Draft( Project& project, const Place& first, const Place& here ) : project_( project ), first_( first ), here_( here ) {
        reason = project.closed( first.file );
    }

    std::string reason; // Why this draft cannot be used, or empty.

    const std::string& text( const std::string& file ) {
        const auto known = files_.find( file );
        if ( known != files_.end() ) return known->second.current;
        Project::Document document;
        const auto open = project_.documents_.find( file );
        if ( open != project_.documents_.end() ) document = open->second;
        else if ( read_project_file( file, document.stored ) ) document.current = document.stored;
        else reason = file + " is not among the opened files";
        return ( files_[file] = std::move( document ) ).current;
    }

    // One piece of text for another; all places count in the text as it is.
    struct Edit {
        size_t at = 0;
        size_t length = 0;
        std::string text;
    };

    void apply( const std::string& file, std::vector<Edit> edits ) {
        text( file );
        auto& content = files_[file].current;
        // From the end to the start, so earlier places stay where they are.
        std::stable_sort( edits.begin(), edits.end(), []( const Edit& a, const Edit& b ) { return a.at > b.at; } );
        for ( const auto& edit : edits ) {
            if ( edit.at + edit.length > content.size() ) {
                reason = FORM;
                return;
            }
            step_.splices.push_back( { file, edit.at, content.substr( edit.at, edit.length ), edit.text } );
            content.replace( edit.at, edit.length, edit.text );
        }
    }

    // Takes a whole item away, with the empty line it would leave.
    Edit without( const std::string& file, Node item ) {
        const auto& content = text( file );
        size_t begin = item.position();
        while ( begin && ( content[begin - 1] == ' ' || content[begin - 1] == '\t' ) ) --begin;
        if ( begin && content[begin - 1] == '\n' ) --begin;
        if ( begin && content[begin - 1] == '\r' ) --begin;
        return { begin, item.end() - begin, "" };
    }

    // New items come behind the last one of the drawing.
    static Edit behind( Node root, const std::vector<std::string>& items ) {
        Node last = root.first();
        for ( Node item = last; item && !is_tail( item ); item = item.next() ) last = item;
        Edit edit{ last.end(), 0, "" };
        for ( const auto& item : items ) edit.text += ( version_of( root ) >= 20231120 ? "\n\t" : "\n  " ) + item;
        return edit;
    }

    bool parse( const std::string& file, Tree& tree ) {
        if ( const char* error = tree.parse( text( file ) ) ) reason = error;
        return reason.empty();
    }

    bool load( Schematic& sheet ) {
        Uses uses;
        if ( here_.path != first_.path ) {
            Tree tree;
            if ( !parse( first_.file, tree ) ) return false;
            uses = read_uses( tree.root() );
        }
        if ( const char* error = sheet.load( text( here_.file ), here_.path, uses.empty() ? nullptr : &uses ) ) reason = error;
        if ( !sheet.labels.empty() ) {
            const Circuit circuit( sheet );
            for ( const auto& l : sheet.labels )
                if ( circuit.unclear( knot( l ) ) ) unclear_ = l.name;
        }
        return reason.empty();
    }

    // Writes what changed in the network. Every other item stays untouched.
    void write( const Circuit& circuit ) {
        Tree tree;
        if ( !reason.empty() || !parse( here_.file, tree ) ) return;
        const Node root = tree.root();
        const int version = version_of( root );
        const std::string color = version < 20220101 ? " (color 0 0 0 0)" : "";
        std::vector<Edit> edits;
        std::vector<std::string> fresh;

        for ( const auto& j : circuit.joints ) {
            if ( j.source == Circuit::FRESH && !j.gone )
                fresh.push_back( "(junction (at " + at_text( j.at ) + ") (diameter 0) (color 0 0 0 0) (uuid " + new_uuid( version ) + "))" );
            else if ( j.source != Circuit::FRESH && j.gone ) edits.push_back( without( here_.file, item_at( root, j.source ) ) );
        }

        for ( const auto& l : circuit.lines ) {
            if ( l.source == Circuit::FRESH ) {
                if ( !l.gone && l.a != l.b )
                    fresh.push_back( "(wire (pts (xy " + at_text( l.a ) + ") (xy " + at_text( l.b ) + ")) (stroke (width 0) (type default)" + color +
                        ") (uuid " + new_uuid( version ) + "))" );
                continue;
            }
            if ( !l.gone && !l.changed ) continue;
            const Node item = item_at( root, l.source );
            if ( !item || !l.plain ) {
                reason = FORM;
                return;
            }
            if ( l.gone || l.a == l.b ) {
                edits.push_back( without( here_.file, item ) );
                continue;
            }
            int number = 0;
            for ( Node p = item.find( "pts" ).first(); p; p = p.next() )
                if ( p.name() == "xy" && number < 2 )
                    edits.push_back( { p.position(), p.end() - p.position(), "(xy " + at_text( number++ ? l.b : l.a ) + ")" } );
        }

        for ( const auto& t : circuit.terminals )
            if ( t.moved ) {
                const Node item = item_at( root, t.source );
                const Knot from = knot( { item.find( "at" ).value( 1 ), item.find( "at" ).value( 2 ) } );
                const auto place = [&]( Node at ) {
                    const Knot k = knot( { at.value( 1 ), at.value( 2 ) } );
                    if ( at.at( 2 ) ) edits.push_back( { at.at( 1 ).position(), at.at( 2 ).end() - at.at( 1 ).position(), at_text( { k.x + t.at.x - from.x, k.y + t.at.y - from.y } ) } );
                };
                place( item.find( "at" ) );
                for ( Node p = item.first(); p; p = p.next() )
                    if ( p.name() == "property" ) place( p.find( "at" ) );
            }

        if ( !fresh.empty() ) edits.push_back( behind( root, fresh ) );
        apply( here_.file, std::move( edits ) );
    }

    // Names that went along with a part turn to where they read well.
    void place_labels( const std::vector<Knot>& places, bool turned ) {
        Schematic sheet;
        Tree tree;
        if ( !reason.empty() || !load( sheet ) || !parse( here_.file, tree ) ) return;
        const Circuit circuit( sheet );
        std::vector<Edit> edits;
        for ( const auto& l : sheet.labels ) {
            if ( std::find( places.begin(), places.end(), knot( l ) ) == places.end() || l.box.empty() ) continue;
            const Node item = item_at( tree.root(), l.source ), at = item.find( "at" ), effects = item.find( "effects" ), old = effects.find( "justify" );
            const int now = ( int( std::lround( at.value( 3 ) ) ) % 360 + 360 ) % 360;
            Letters letters;
            letters.length = std::max( l.box.width(), l.box.height() );
            letters.height = std::min( l.box.width(), l.box.height() );
            letters.boxed = l.kind != "label";
            letters.own = l.box.grown( 0.1f );
            if ( !turned && !trouble( sheet, knot( l ), letters, now ) ) continue;
            const int angle = best_angle( sheet, circuit, knot( l ), letters );
            if ( angle < 0 || angle == now || now % 90 || !effects ) continue;

            const bool bottom = old ? old.flag( "bottom" ) : !letters.boxed;
            const std::string side = std::string( "(justify " ) + ( angle >= 180 ? "right" : "left" );
            const auto justify = [&]( Node effects, const std::string& text ) {
                const Node old = effects.find( "justify" );
                if ( old ) edits.push_back( { old.position(), old.end() - old.position(), text } );
                else if ( effects ) edits.push_back( { ( effects.find( "font" ) ? effects.find( "font" ) : effects.first() ).end(), 0, " " + text } );
            };
            edits.push_back( { at.position(), at.end() - at.position(), "(at " + at_text( knot( l ) ) + " " + std::to_string( angle ) + ")" } );
            justify( effects, side + ( bottom ? " bottom)" : ")" ) );

            // Its fields, such as the page numbers, turn around the same place.
            for ( Node p = item.first(); p; p = p.next() ) {
                const Node field = p.find( "at" );
                if ( p.name() != "property" || !field.at( 2 ) ) continue;
                const Knot center = knot( l ), old_place = knot( { field.value( 1 ), field.value( 2 ) } );
                Knot away{ old_place.x - center.x, old_place.y - center.y };
                for ( int turn = now; turn != angle; turn = ( turn + 90 ) % 360 ) away = { away.y, -away.x };
                edits.push_back( { field.position(), field.end() - field.position(),
                    "(at " + at_text( { center.x + away.x, center.y + away.y } ) + " " + std::to_string( angle % 180 ) + ")" } );
                justify( p.find( "effects" ), side + ")" );
            }
        }
        apply( here_.file, std::move( edits ) );
    }

    // Puts the name and the value of a part where they read well.
    void place_fields( int index ) {
        Schematic sheet;
        Tree tree;
        if ( !reason.empty() || !load( sheet ) || !parse( here_.file, tree ) ) return;
        const auto& symbol = sheet.symbols[size_t( index )];
        const Node item = item_at( tree.root(), symbol.source );

        std::vector<const Text*> rows;
        for ( const Role role : { Role::Reference, Role::Value } )
            for ( const auto& t : sheet.texts ) {
                const Node p = property( item, role == Role::Reference ? "Reference" : "Value" );
                const bool own = t.symbol == index && t.role == role && t.value == ( role == Role::Reference ? symbol.reference : symbol.value );
                const Node hide = p.find( "effects" );
                if ( own && !p.flag( "hide" ) && !hide.flag( "hide" ) ) {
                    rows.push_back( &t );
                    break;
                }
            }
        if ( rows.empty() || symbol.body.empty() ) return;

        struct Spot {
            Point first; // Middle of the first row, at its anchor.
            int across;  // -1 starts there, 1 ends there.
        };
        const Box b = symbol.body;
        const float more = TEXT_PITCH * float( rows.size() - 1 );
        const Point c = b.center();
        const Spot right{ { b.x1 + 1.27f, c.y - more / 2 }, -1 }, left{ { b.x0 - 1.27f, c.y - more / 2 }, 1 };
        const Spot top{ { c.x, b.y0 - 1.6f - more }, 0 }, bottom{ { c.x, b.y1 + 1.6f }, 0 };
        const Spot corner{ { b.x1 + 0.635f, b.y0 - 1.0f - more }, -1 }, low_corner{ { b.x1 + 0.635f, b.y1 + 1.0f }, -1 };
        const Spot top_right{ { c.x + 1.27f, b.y0 - 1.6f - more }, -1 }, top_left{ { c.x - 1.27f, b.y0 - 1.6f - more }, 1 };

        std::vector<Spot> spots;
        const bool lying = !symbol.pins.empty() && std::fabs( symbol.pins[0].inward.x ) > 0.5f;
        if ( symbol.power && !symbol.pins.empty() ) {
            const Point in = symbol.pins[0].inward;
            spots.push_back( in.y > 0.5f ? bottom : in.y < -0.5f ? top : in.x > 0 ? right : left );
        }
        if ( lying ) spots.insert( spots.end(), { top, top_right, top_left, bottom, right, left, corner, low_corner } );
        else spots.insert( spots.end(), { right, left, top_right, top, corner, bottom, low_corner, top_left } );

        const auto trouble = [&]( const Spot& spot ) {
            int number = 0;
            for ( size_t r = 0; r < rows.size(); ++r ) {
                const auto& t = *rows[r];
                const float x = spot.first.x - ( spot.across > 0 ? t.width : spot.across < 0 ? 0 : t.width / 2 );
                const float y = spot.first.y + TEXT_PITCH * float( r );
                const Box box = Box{ x, y - t.height / 2, x + t.width, y + t.height / 2 }.grown( 0.2f );
                for ( const auto& l : sheet.lines ) {
                    Box line;
                    line.add( l.a );
                    line.add( l.b );
                    number += line.grown( 0.01f ).overlaps( box );
                }
                for ( const auto& other : sheet.texts )
                    number += std::find( rows.begin(), rows.end(), &other ) == rows.end() && other.box().overlaps( box );
                // Its own pins need room for the lines that will come.
                for ( const auto& pin : symbol.pins ) {
                    if ( symbol.power ) break;
                    Box way;
                    way.add( pin.end );
                    way.add( Point{ pin.end.x - pin.inward.x * 3.81f, pin.end.y - pin.inward.y * 3.81f } );
                    way.add( Point{ pin.end.x + pin.inward.x * pin.length, pin.end.y + pin.inward.y * pin.length } );
                    number += way.grown( 0.7f ).overlaps( box );
                }
                for ( const auto& other : sheet.symbols ) number += &other != &symbol && !other.body.empty() && other.body.overlaps( box );
            }
            return number;
        };
        const Spot* best = &spots[0];
        int least = trouble( *best );
        for ( const auto& spot : spots )
            if ( const int number = least ? trouble( spot ) : 1; number < least ) best = &spot, least = number;

        // A field stores its angle and side as if the part was not turned.
        const auto turn = placement( item );
        const bool level = std::fabs( turn.xx ) > 0.5f;
        const float direction = level ? turn.xx : turn.xy;
        const int side = direction < 0 ? -best->across : best->across;

        std::vector<Edit> edits;
        for ( size_t r = 0; r < rows.size(); ++r ) {
            const Node p = property( item, rows[r]->role == Role::Reference ? "Reference" : "Value" );
            const Node at = p.find( "at" ), effects = p.find( "effects" ), old = effects.find( "justify" );
            const Knot place{ int( std::lround( best->first.x * 100 ) ) * 100, int( std::lround( ( best->first.y + TEXT_PITCH * float( r ) ) * 100 ) ) * 100 };
            const std::string justify = side ? std::string( "(justify " ) + ( side < 0 ? "left" : "right" ) + ")" : "";
            edits.push_back( { at.position(), at.end() - at.position(), "(at " + at_text( place ) + ( level ? " 0)" : " 90)" ) } );
            if ( old ) edits.push_back( { old.position(), old.end() - old.position(), justify } );
            else if ( effects && side ) edits.push_back( { ( effects.find( "font" ) ? effects.find( "font" ) : effects.first() ).end(), 0, " " + justify } );
            else if ( side ) edits.push_back( { at.end(), 0, " (effects (font (size 1.27 1.27)) " + justify + ")" } );
        }
        apply( here_.file, std::move( edits ) );
    }

    // Reads the result again. (before) are the nets that must still be there;
    // at most (joins) of them may have joined another, and (breaks) may be cut in two.
    std::string commit( const std::vector<int>& before, int joins, int breaks, const std::string& undone, bool names_only = false ) {
        Schematic sheet;
        if ( !reason.empty() || !load( sheet ) ) return reason;
        if ( !names_only && !unclear_.empty() ) return "The name " + unclear_ + " stands where more things meet, delete that name first";
        if ( !before.empty() ) {
            const auto after = Circuit( sheet ).nets();
            int broken = 0, joined = 0;
            Circuit::compare( before, after, broken, joined );
            if ( after.size() != before.size() || broken > breaks ) return UNSAFE;
            if ( joined > joins ) return TOUCHES;
        }

        step_.description = undone;
        for ( auto& [file, document] : files_ ) project_.documents_[file] = std::move( document );
        project_.steps_.push_back( std::move( step_ ) );
        project_.undone_.clear();
        project_.remark_.clear();
        return {};
    }

private:
    Project& project_;
    Place first_, here_;
    std::map<std::string, Project::Document> files_;
    Project::Step step_;
    std::string unclear_; // A name on a crossing, before or after the change.
};


std::string Project::empty_sheet() {
    return "(kicad_sch (version 20230121) (generator rizzista)\n\n  (uuid " + new_uuid( 0 ) +
        ")\n\n  (paper \"A4\")\n\n  (lib_symbols\n  )\n\n  (sheet_instances\n    (path \"/\" (page \"1\"))\n  )\n)\n";
}

std::vector<Choice> Project::choices( const Place& here ) const {
    std::vector<Choice> result;
    for ( const auto& part : part_drawings() ) result.push_back( { std::string( OWN_LIBRARY ) + part.name, part.title, part.power ? "" : part.prefix } );

    std::string content;
    Tree tree;
    if ( !read( here.file, content ) || tree.parse( std::move( content ) ) ) return result;
    for ( Node part = tree.root().find( "lib_symbols" ).first(); part; part = part.next() ) {
        if ( part.name() != "symbol" ) continue;
        const std::string key( part.word( 1 ) );
        if ( std::any_of( result.begin(), result.end(), [&]( const Choice& c ) { return c.key == key; } ) ) continue;
        int ignored = 0;
        const size_t colon = key.find( ':' );
        const std::string prefix( property( part, "Reference" ).word( 2 ) );
        result.push_back( { key, printable( colon == std::string::npos ? key : key.substr( colon + 1 ), ignored ),
            prefix.empty() || prefix[0] == '#' ? "" : printable( prefix, ignored ) } );
    }
    return result;
}


std::string Project::place_part( const Place& first, const Place& here, const std::string& key, Knot at, int& index ) {
    Draft draft( *this, first, here );
    Walk walk( *this );
    if ( draft.reason.empty() ) walk.visit( first );
    if ( !walk.problem.empty() ) return walk.problem;
    Tree tree;
    if ( !draft.reason.empty() || !draft.parse( here.file, tree ) ) return draft.reason;
    const int version = version_of( tree.root() );

    if ( !library_part( tree.root(), key ) ) {
        const auto& own = part_drawings();
        const auto part = std::find_if( own.begin(), own.end(), [&]( const PartDrawing& p ) { return key == std::string( OWN_LIBRARY ) + p.name; } );
        if ( part == own.end() ) return "This part is not in the drawing any more";
        const Node library = tree.root().find( "lib_symbols" );
        if ( library ) {
            Node last = library.first();
            while ( last.next() ) last = last.next();
            draft.apply( here.file, { { last.end(), 0, "\n    " + library_text( *part, version ) } } );
        } else {
            Node before = tree.root().find( "title_block" );
            if ( !before ) before = tree.root().find( "paper" );
            if ( !before ) return FORM;
            draft.apply( here.file, { { before.end(), 0, "\n  (lib_symbols\n    " + library_text( *part, version ) + "\n  )" } } );
        }
        if ( !draft.parse( here.file, tree ) ) return draft.reason;
    }
    const Node root = tree.root(), library = library_part( root, key );

    // Some parts are stored under another name than the one of their library.
    std::string id = key, local;
    for ( Node item = root.first(); item; item = item.next() )
        if ( item.name() == "symbol" && item.find( "lib_name" ).word( 1 ) == key ) id = std::string( item.find( "lib_id" ).word( 1 ) ), local = key;

    int units = 1;
    for ( Node part = library.first(); part; part = part.next() )
        if ( part.name() == "symbol" ) units = std::max( units, unit_of( part ) );
    std::string prefix( property( library, "Reference" ).word( 2 ) );
    while ( !prefix.empty() && ( ( prefix.back() >= '0' && prefix.back() <= '9' ) || prefix.back() == '?' ) ) prefix.pop_back();
    if ( prefix.empty() ) prefix = "U";

    // The sheet can be used more than once; each use needs a name of its own.
    std::vector<std::string> paths;
    for ( const auto& visit : walk.visits )
        if ( visit.file == here.file ) paths.push_back( visit.path );
    if ( paths.empty() ) return here.file + " is not among the opened files";

    std::set<std::string> taken;
    for ( const auto& use : walk.uses ) taken.insert( use.reference );
    std::vector<std::string> names;
    int unit = 1;

    // A chip that misses one of its units gets that one first.
    if ( units > 1 && paths.size() == 1 ) {
        std::map<std::string, std::set<int>> chips;
        const Uses table = read_uses( walk.open( first.file )->root() );
        for ( const auto& use : walk.uses )
            if ( use.symbol.find( "lib_id" ).word( 1 ) == id && !use.reference.empty() && use.reference.back() != '?' )
                chips[use.reference].insert( placed( use.symbol, use.path, table ).unit );
        for ( const auto& [name, present] : chips )
            for ( int n = 1; n <= units && names.empty(); ++n )
                if ( !present.count( n ) ) names.push_back( name ), unit = n;
    }
    for ( int number = 1; names.size() < paths.size(); ++number ) {
        const std::string name = prefix + ( prefix[0] == '#' ? "0" : "" ) + std::to_string( number );
        if ( taken.insert( name ).second ) names.push_back( name );
    }

    // The part itself, as KiCad of this version writes it.
    const std::string uuid = new_uuid( version ), hide = version >= 20231120 ? " (hide yes)" : " hide";
    const std::string place = at_text( at );
    std::string part = "(symbol" + ( local.empty() ? "" : " (lib_name \"" + escaped( local ) + "\")" ) + " (lib_id \"" + escaped( id ) + "\") (at " + place +
        " 0) (unit " + std::to_string( unit ) + ")" + ( version >= 20231120 ? " (exclude_from_sim no)" : "" ) + " (in_bom yes) (on_board yes)" +
        ( names_in_table( version ) ? "" : " (dnp no)" ) + " (uuid " + uuid + ")";
    int number = 0;
    const auto field = [&]( const char* name, const std::string& value, bool hidden ) {
        part += std::string( "\n    (property \"" ) + name + "\" \"" + escaped( value ) + "\"" +
            ( version < 20220101 ? " (id " + std::to_string( number ) + ")" : "" ) + " (at " + place + " 0) (effects (font (size 1.27 1.27))" +
            ( hidden ? hide : "" ) + "))";
        ++number;
    };
    const auto known = [&]( const char* name ) { return std::string( property( library, name ).word( 2 ) ); };
    const auto shown = [&]( const char* name ) {
        const Node p = property( library, name );
        return !p.flag( "hide" ) && !p.find( "effects" ).flag( "hide" );
    };
    field( "Reference", names[0], prefix[0] == '#' || !shown( "Reference" ) );
    field( "Value", known( "Value" ), !shown( "Value" ) );
    field( "Footprint", known( "Footprint" ), true );
    field( "Datasheet", known( "Datasheet" ), true );
    if ( version >= 20231120 ) field( "Description", known( "Description" ), true );
    std::set<std::string> pins;
    for ( Node drawing = library.first(); drawing; drawing = drawing.next() )
        if ( drawing.name() == "symbol" && ( !unit_of( drawing ) || unit_of( drawing ) == unit ) )
            for ( Node pin = drawing.first(); pin; pin = pin.next() )
                if ( pin.name() == "pin" && pins.insert( std::string( pin.find( "number" ).word( 1 ) ) ).second )
                    part += "\n    (pin \"" + escaped( std::string( pin.find( "number" ).word( 1 ) ) ) + "\" (uuid " + new_uuid( version ) + "))";

    if ( !names_in_table( version ) ) {
        // The project has the name that its other parts already use.
        std::string project = first.file.substr( 0, first.file.rfind( '.' ) );
        for ( const auto& use : walk.uses )
            for ( Node p = use.symbol.find( "instances" ).first(); p; p = p.next() )
                if ( p.find( "path" ).word( 1 ) == use.path ) project = std::string( p.word( 1 ) );
        part += "\n    (instances (project \"" + escaped( project ) + "\"";
        for ( size_t i = 0; i < paths.size(); ++i )
            part += " (path \"" + paths[i] + "\" (reference \"" + names[i] + "\") (unit " + std::to_string( unit ) + "))";
        part += "))";
    }
    draft.apply( here.file, { Draft::behind( root, { part + ")" } ) } );

    if ( names_in_table( version ) ) {
        Tree main;
        if ( !draft.parse( first.file, main ) ) return draft.reason;
        const Node table = main.root().find( "symbol_instances" );
        std::string entries;
        for ( size_t i = 0; i < paths.size(); ++i ) {
            const size_t below = paths[i].find( '/', 1 );
            entries += "\n    (path \"" + ( below == std::string::npos ? "" : paths[i].substr( below ) ) + "/" + plain( uuid ) + "\" (reference \"" + names[i] +
                "\") (unit " + std::to_string( unit ) + ") (value \"" + escaped( known( "Value" ) ) + "\") (footprint \"" + escaped( known( "Footprint" ) ) + "\"))";
        }
        if ( table ) {
            Node last = table.first();
            while ( last.next() ) last = last.next();
            draft.apply( first.file, { { last.end(), 0, entries } } );
        } else {
            draft.apply( first.file, { { main.root().end() - 1, 0, "  (symbol_instances" + entries + "\n  )\n" } } );
        }
    }

    // Join the lines it stands on, and give its name and value a good place.
    Schematic sheet;
    if ( !draft.load( sheet ) ) return draft.reason;
    const int fresh = int( sheet.symbols.size() ) - 1;
    Circuit circuit( sheet );
    const auto before = circuit.nets();
    const auto error = circuit.follow( fresh, {}, {} );
    if ( !error.empty() ) return error;
    draft.write( circuit );
    draft.place_fields( fresh );
    int lands = 0; // Pins that may join a net.
    for ( const Knot k : pins_of( sheet, fresh ) ) lands += Circuit( sheet ).lands( k, { fresh } );
    const auto result = draft.commit( before, lands, circuit.cut ? 1 : 0, names[0][0] == '#' ? known( "Value" ) + " is gone again" : names[0] + " is gone again" );
    if ( result.empty() ) {
        index = fresh;
        if ( !walk.complete && prefix[0] != '#' ) remark_ = "Not all sheets are open, " + names[0] + " can be in use there";
    }
    return result;
}


namespace {

// A power sign right on a pin, without a line, belongs to that part.
std::vector<int> with_signs( const Schematic& sheet, int index ) {
    std::vector<int> result{ index };
    const Circuit circuit( sheet );
    const auto pins = pins_of( sheet, index );
    for ( size_t i = 0; i < sheet.symbols.size() && !sheet.symbols[size_t( index )].power; ++i ) {
        const auto& sign = sheet.symbols[i];
        if ( !sign.power || sign.pins.size() != 1 ) continue;
        const Knot k = knot( sign.pins[0].end );
        int things = 0;
        for ( const auto& t : circuit.terminals ) things += t.at == k;
        Knot ignored;
        if ( things == 2 && std::find( pins.begin(), pins.end(), k ) != pins.end() && circuit.line_at( point( k ), 0.001f, ignored ) < 0 ) result.push_back( int( i ) );
    }
    return result;
}

} // namespace

std::string Project::shift_part( const Place& first, const Place& here, int index, Knot by, const Turn* turn ) {
    Draft draft( *this, first, here );
    Schematic old;
    Tree tree;
    if ( !draft.reason.empty() || !draft.load( old ) || !draft.parse( here.file, tree ) ) return draft.reason;
    if ( size_t( index ) >= old.symbols.size() ) return "The part is not in the file any more";
    const auto& part = old.symbols[size_t( index )];
    const Node center = item_at( tree.root(), part.source ).find( "at" );
    const Knot origin = knot( { center.value( 1 ), center.value( 2 ) } );
    const auto moved = [&]( Knot k ) {
        const Knot away{ k.x - origin.x, k.y - origin.y };
        if ( !turn ) return Knot{ k.x + by.x, k.y + by.y };
        return *turn == Turn::Left ? Knot{ origin.x + away.y, origin.y - away.x } : Knot{ origin.x - away.x, k.y };
    };

    const auto group = with_signs( old, index );
    std::vector<Draft::Edit> edits;
    for ( const int i : group ) {
        const Node item = item_at( tree.root(), old.symbols[size_t( i )].source ), at = item.find( "at" ), mirror = item.find( "mirror" );
        if ( !at.at( 2 ) ) return FORM;
        const auto place = [&]( Node owner ) {
            const Node spot = owner.find( "at" );
            if ( spot.at( 2 ) )
                edits.push_back( { spot.at( 1 ).position(), spot.at( 2 ).end() - spot.at( 1 ).position(),
                    at_text( moved( knot( { spot.value( 1 ), spot.value( 2 ) } ) ) ) } );
        };
        for ( Node p = item.first(); p; p = p.next() )
            if ( p.name() == "property" ) place( p );
        if ( !turn ) {
            place( item );
            continue;
        }

        // A mirrored part turns the other way round. Mirrored twice is turned by half.
        int angle = int( std::lround( at.value( 3 ) ) );
        std::string side( mirror.word( 1 ) );
        if ( *turn == Turn::Left ) {
            angle += side.empty() ? 90 : 270;
        } else if ( side == "x" ) {
            side.clear();
            angle += 180;
        } else {
            side = side.empty() ? "y" : "";
        }
        edits.push_back( { at.position(), at.end() - at.position(), "(at " + at_text( moved( knot( { at.value( 1 ), at.value( 2 ) } ) ) ) + " " +
            std::to_string( angle % 360 ) + ")" + ( side.empty() || mirror ? "" : " (mirror " + side + ")" ) } );
        if ( mirror ) edits.push_back( { mirror.position(), mirror.end() - mirror.position(), side.empty() ? "" : "(mirror " + side + ")" } );
    }
    draft.apply( here.file, std::move( edits ) );

    Schematic sheet;
    if ( !draft.load( sheet ) ) return draft.reason;
    Circuit circuit( sheet );
    const auto error = circuit.follow( index, pins_of( old, index ), part.body );
    if ( !error.empty() ) return error;
    draft.write( circuit );
    draft.place_labels( pins_of( sheet, index ), turn != nullptr );
    for ( const int i : group )
        if ( turn ) draft.place_fields( i );

    // Only a loose pin that lands on something may join nets.
    const Circuit was( old );
    const auto before = was.nets();
    const auto from = pins_of( old, index ), to = pins_of( sheet, index );
    int lands = 0;
    for ( size_t i = 0; i < to.size() && !turn; ++i ) {
        int net = -1, there = 0;
        for ( size_t t = 0; t < was.terminals.size(); ++t )
            if ( was.terminals[t].symbol == index && was.terminals[t].at == from[i] ) net = before[t];
        for ( const int n : before ) there += n == net;
        Knot at;
        const bool loose = there == 1 && was.line_at( point( from[i] ), 0.001f, at ) < 0;
        lands += loose && was.lands( to[i], group );
    }
    const bool in_line = circuit.cut && !turn; // Turning a part connects nothing.
    return draft.commit( before, in_line ? 2 : lands, in_line ? 1 : 0,
        ( part.power ? part.value : part.reference ) + ( turn ? " is turned back" : " is back in its place" ) );
}

std::string Project::move_part( const Place& first, const Place& here, int index, Knot by ) {
    return by == Knot{} ? std::string() : shift_part( first, here, index, by, nullptr );
}

std::string Project::turn_part( const Place& first, const Place& here, int index, Turn turn ) {
    return shift_part( first, here, index, {}, &turn );
}


std::string Project::remove_part( const Place& first, const Place& here, int index ) {
    Draft draft( *this, first, here );
    Walk walk( *this );
    if ( draft.reason.empty() ) walk.visit( first );
    if ( !walk.problem.empty() ) return walk.problem;
    Schematic old;
    Tree tree;
    if ( !draft.reason.empty() || !draft.load( old ) || !draft.parse( here.file, tree ) ) return draft.reason;
    if ( size_t( index ) >= old.symbols.size() ) return "The part is not in the file any more";
    const auto& part = old.symbols[size_t( index )];
    const Node item = item_at( tree.root(), part.source );
    const std::string uuid( item.find( "uuid" ).word( 1 ) );

    // The signs for "not connected" on its pins go too.
    const auto pins = pins_of( old, index );
    std::vector<Draft::Edit> edits{ draft.without( here.file, item ) };
    for ( const auto& sign : old.no_connects )
        if ( std::find( pins.begin(), pins.end(), knot( sign ) ) != pins.end() ) edits.push_back( draft.without( here.file, item_at( tree.root(), sign.source ) ) );
    draft.apply( here.file, std::move( edits ) );

    // In KiCad 6 the first sheet names each use of the part.
    Tree main;
    if ( !draft.parse( first.file, main ) ) return draft.reason;
    std::vector<Draft::Edit> entries;
    std::set<std::string> uses;
    for ( const auto& visit : walk.visits ) {
        const size_t below = visit.path.find( '/', 1 );
        if ( visit.file == here.file ) uses.insert( ( below == std::string::npos ? "" : visit.path.substr( below ) ) + "/" + uuid );
    }
    for ( Node path = main.root().find( "symbol_instances" ).first(); path; path = path.next() ) {
        const auto name = path.name() == "path" ? path.word( 1 ) : std::string_view();
        if ( !uuid.empty() && uses.count( std::string( name ) ) ) entries.push_back( draft.without( first.file, path ) );
    }
    if ( !entries.empty() ) draft.apply( first.file, std::move( entries ) );

    Schematic sheet;
    if ( !draft.load( sheet ) ) return draft.reason;
    Circuit circuit( sheet );
    circuit.tidy( { pins.begin(), pins.end() } );
    draft.write( circuit );

    // Everything but this part keeps its connections.
    const Circuit was( old );
    const auto nets = was.nets();
    std::vector<int> before;
    for ( size_t i = 0; i < nets.size(); ++i ) {
        const auto& t = was.terminals[i];
        const bool sign = t.kind == Circuit::Kind::NoConnect && std::find( pins.begin(), pins.end(), t.at ) != pins.end();
        if ( t.symbol != index && !sign ) before.push_back( nets[i] );
    }
    return draft.commit( before, 0, 0, ( part.power ? part.value : part.reference ) + " is back" );
}


std::string Project::draw_line( const Place& first, const Place& here, Knot from, Knot to ) {
    Draft draft( *this, first, here );
    Schematic sheet;
    if ( !draft.reason.empty() || !draft.load( sheet ) ) return draft.reason;
    Circuit circuit( sheet );
    const auto before = circuit.nets();
    const auto error = circuit.connect( from, to );
    if ( !error.empty() ) return error;
    draft.write( circuit );
    return draft.commit( before, 1, 0, "The last line is gone again" );
}

std::string Project::remove_line( const Place& first, const Place& here, size_t source ) {
    Draft draft( *this, first, here );
    Schematic sheet;
    if ( !draft.reason.empty() || !draft.load( sheet ) ) return draft.reason;
    Circuit circuit( sheet );
    for ( size_t i = 0; i < circuit.lines.size(); ++i )
        if ( circuit.lines[i].source == source ) {
            const auto before = circuit.nets();
            circuit.remove( int( i ) );
            draft.write( circuit );
            return draft.commit( before, 0, int( before.size() ), "The line is back" );
        }
    return "The line is not in the file any more";
}


namespace {

std::string label_problem( const std::string& name ) {
    if ( name.empty() ) return "It cannot be empty";
    if ( name.find_first_of( " \t\n" ) != std::string::npos ) return "The name of a line has no spaces";
    return {};
}

// KiCad stores a slash in a name as a word.
std::string label_text( const std::string& name ) {
    std::string result;
    for ( const char c : name ) result += c == '/' ? "{slash}" : std::string( 1, c );
    return escaped( result );
}

// A name that this app can change, at this place in the file.
Node label_at( Node root, size_t source ) {
    const Node item = item_at( root, source );
    return item.name() == "label" || item.name() == "global_label" ? item : Node{};
}

constexpr const char* NO_LABEL = "The name is not in the file any more";

} // namespace

std::string Project::put_label( const Place& first, const Place& here, Knot at, const std::string& name ) {
    const auto problem = label_problem( name );
    if ( !problem.empty() ) return problem;
    Draft draft( *this, first, here );
    Schematic sheet;
    Tree tree;
    if ( !draft.reason.empty() || !draft.load( sheet ) || !draft.parse( here.file, tree ) ) return draft.reason;

    const Circuit circuit( sheet );
    for ( const auto& t : circuit.terminals )
        if ( t.at == at && t.kind == Circuit::Kind::Label ) return "This place has a name already";
    if ( circuit.unclear( at ) ) return "Lines cross here, put the name beside it";
    Letters letters;
    letters.length = text_width( name ) * letters.height;
    const int angle = best_angle( sheet, circuit, at, letters );
    if ( angle < 0 ) return "A name belongs on a line or a pin";
    // Across a line that goes on beside the letters, the first letter touches that line.
    const bool upright = angle == 90 || angle == 270;
    const bool touches = std::any_of( circuit.lines.begin(), circuit.lines.end(), [&]( const auto& l ) {
        if ( !Circuit::on_line( l, at ) ) return false;
        return upright ? l.a.y == l.b.y && std::min( l.a.x, l.b.x ) < at.x : l.a.x == l.b.x && std::min( l.a.y, l.b.y ) < at.y;
    } );
    const bool crowded = touches || trouble( sheet, at, letters, angle ) > 0;

    draft.apply( here.file, { Draft::behind( tree.root(), { "(label \"" + label_text( name ) + "\" (at " + at_text( at ) + " " + std::to_string( angle ) +
        ") (effects (font (size 1.27 1.27)) (justify " + ( angle >= 180 ? "right" : "left" ) + " bottom)) (uuid " + new_uuid( version_of( tree.root() ) ) + "))" } ) } );
    const auto result = draft.commit( {}, 0, 0, "The name " + name + " is gone again" );
    if ( result.empty() && crowded ) remark_ = "There is little room, so " + name + " touches something";
    return result;
}

std::string Project::rename_label( const Place& first, const Place& here, size_t source, const std::string& name ) {
    const auto problem = label_problem( name );
    if ( !problem.empty() ) return problem;
    Draft draft( *this, first, here );
    Tree tree;
    if ( !draft.reason.empty() || !draft.parse( here.file, tree ) ) return draft.reason;
    const Node item = label_at( tree.root(), source ), text = item.at( 1 ), next = item.at( 2 );
    if ( !item ) return NO_LABEL;
    if ( !text.quoted() || !next ) return FORM;

    // The text in the file can be longer than what it says, because of its signs.
    const auto& content = draft.text( here.file );
    size_t end = text.position();
    while ( end < next.position() && content[end] != '"' ) end += content[end] == '\\' ? 2 : 1;
    const std::string old( text.text() );
    draft.apply( here.file, { { text.position(), end - text.position(), label_text( name ) } } );
    int ignored = 0;
    return draft.commit( {}, 0, 0, name + " is called " + printable( old, ignored ) + " again", true );
}

std::string Project::remove_label( const Place& first, const Place& here, size_t source ) {
    Draft draft( *this, first, here );
    Tree tree;
    if ( !draft.reason.empty() || !draft.parse( here.file, tree ) ) return draft.reason;
    const Node item = label_at( tree.root(), source );
    if ( !item ) return NO_LABEL;
    int ignored = 0;
    const std::string old = printable( item.word( 1 ), ignored );
    draft.apply( here.file, { draft.without( here.file, item ) } );
    return draft.commit( {}, 0, 0, "The name " + old + " is back", true );
}

} // namespace pocketos::koper
