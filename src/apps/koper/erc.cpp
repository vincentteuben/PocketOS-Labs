//
//  PocketOS Labs - RIZZISTA - electrical check
//

// Includes
#include "erc.h"
#include "walk.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numeric>
#include <set>

namespace pocketos::koper {

namespace {

constexpr int MAX_FAULTS = 2000;     // Errors, and as many warnings.
constexpr size_t MAX_MEMBERS = 1024; // Lines in one bus.
constexpr size_t MAX_SIZE = 500000;  // Lines, pins, names and members of buses together. A browser has no room for more.
constexpr size_t MAX_NAMES = 4;      // Pins or names in one sentence.
constexpr size_t MAX_DETAIL = 240;   // Letters in one sentence.

// Kinds of pins, in the order of the table below.
enum class Type : uint8_t { Input, Output, Bidirectional, TriState, Passive, Free, Unspecified, PowerIn, PowerOut, OpenCollector, OpenEmitter, NotConnected };
constexpr int TYPES = 12;
constexpr std::array<const char*, TYPES> TYPE_WORDS = { "input", "output", "bidirectional", "tri_state", "passive", "free",
    "unspecified", "power_in", "power_out", "open_collector", "open_emitter", "no_connect" };
constexpr std::array<const char*, TYPES> TYPE_NAMES = { "input", "output", "two-way pin", "three-state output", "passive pin", "free pin",
    "pin of unknown kind", "supply input", "supply output", "open collector", "open emitter", "unused pin" };

// What KiCad says when two kinds meet, in the same order: a dot is good, w a
// warning, E an error. A pin that is not connected inside has its own rule.
constexpr std::array<const char*, TYPES> MEET = {
    "......w.....",
    ".E.w..w.EEE.",
    "......w.w.w.",
    ".w....wwEww.",
    "......w.....",
    "............",
    "wwwww.wwwww.",
    "...w..w.....",
    ".EwE..w.EEE.",
    ".E.w..w.E...",
    ".Eww..w.E...",
    "............" };

// Old files say unconnected where newer ones say no_connect.
Type type_of( const std::string& word ) {
    const auto found = std::find( TYPE_WORDS.begin(), TYPE_WORDS.end(), word );
    if ( found != TYPE_WORDS.end() ) return Type( found - TYPE_WORDS.begin() );
    return word == "unconnected" ? Type::NotConnected : Type::Unspecified;
}

// Groups of numbers that belong together.
class Groups {
public:
    int add() {
        parent_.push_back( int( parent_.size() ) );
        return parent_.back();
    }
    int root( int n ) {
        while ( parent_[size_t( n )] != n ) n = parent_[size_t( n )] = parent_[size_t( parent_[size_t( n )] )];
        return n;
    }
    void join( int a, int b ) { parent_[size_t( root( a ) )] = root( b ); }

private:
    std::vector<int> parent_;
};


// The lines in a bus such as "D[0..7]", "USB{DP DM}" or a group with its own
// name in (aliases). Empty when (name) is a plain name.
class Members {
public:
    explicit Members( const std::map<std::string, std::vector<std::string>>& aliases ) : aliases_( aliases ) {}

    std::vector<std::string> of( const std::string& name ) const {
        std::vector<std::string> result;
        group( name, "", result, 0 );
        if ( result.empty() ) range( name, "", result );
        return result;
    }

    // Where the group begins. A brace after ~ _ ^ or $ is about the looks of a name,
    // as in "I2C_{SYS}{SDA SCL}".
    static size_t start( const std::string& name ) {
        size_t open = name.find( '{' );
        while ( open != name.npos && open && std::string_view( "~_^$" ).find( name[open - 1] ) != std::string_view::npos ) open = name.find( '{', open + 1 );
        return open;
    }

private:
    static bool number( std::string_view text, int& value ) {
        if ( text.empty() || text.size() > 6 || text.find_first_not_of( "0123456789" ) != text.npos ) return false;
        value = std::atoi( std::string( text ).c_str() );
        return true;
    }

    // PREFIX[from..to]SUFFIX
    static bool range( const std::string& name, const std::string& before, std::vector<std::string>& result ) {
        const size_t open = name.find( '[' ), dots = name.find( "..", open ), close = name.find( ']', dots );
        int from = 0, to = 0;
        if ( open == name.npos || dots == name.npos || close == name.npos ) return false;
        const std::string_view text = name;
        if ( !number( text.substr( open + 1, dots - open - 1 ), from ) || !number( text.substr( dots + 2, close - dots - 2 ), to ) ) return false;
        for ( int i = std::min( from, to ); i <= std::max( from, to ) && result.size() < MAX_MEMBERS; ++i )
            result.push_back( before + name.substr( 0, open ) + std::to_string( i ) + name.substr( close + 1 ) );
        return true;
    }

    // NAME{A B C[0..3]}; the members of a group with a name are called NAME.A.
    bool group( const std::string& name, const std::string& before, std::vector<std::string>& result, int depth ) const {
        const size_t open = start( name );
        if ( depth > 4 || open == name.npos || name.back() != '}' ) return false;
        const std::string prefix = open ? before + name.substr( 0, open ) + "." : before;
        const std::string inside = name.substr( open + 1, name.size() - open - 2 );

        for ( size_t at = 0; at < inside.size(); ) {
            const size_t end = std::min( inside.find_first_of( " ,", at ), inside.size() );
            const auto word = inside.substr( at, end - at );
            at = end + 1;
            if ( word.empty() ) continue;
            const auto alias = aliases_.find( word );
            if ( alias != aliases_.end() )
                for ( const auto& member : alias->second ) one( member, prefix, result );
            else one( word, prefix, result );
        }
        return true;
    }

    void one( const std::string& word, const std::string& prefix, std::vector<std::string>& result ) const {
        if ( !range( word, prefix, result ) && result.size() < MAX_MEMBERS ) result.push_back( prefix + word );
    }

    const std::map<std::string, std::vector<std::string>>& aliases_;
};


class Check {
public:
    Check( const Project& project, Electrical& result ) : project_( project ), result_( result ) {}
    void run( const Place& first );

private:
    using Kind = Circuit::Kind;

    // One use of one sheet.
    struct Page {
        Place place;
        Schematic sheet;
        std::vector<Circuit::Terminal> terminals;
        std::vector<Circuit::Line> lines;
        std::vector<int> nets;       // Of each terminal, in (groups_).
        std::vector<int> line_nets;
        std::vector<bool> on_bus;    // For each terminal.
    };

    // A pin, label or cross on a net: page and number of the terminal.
    struct Item {
        const Page* page = nullptr;
        size_t terminal = 0;
        const Symbol* part = nullptr;
        const Pin* pin = nullptr;
        const Label* label = nullptr;
        const SheetPin* sheet_pin = nullptr;
        Type type = Type::Passive;
        int piece = 0; // In (pieces_).

        Point at() const { return point( page->terminals[terminal].at ); }
    };

    // Everything on one net of the project, or on the part of it on one sheet.
    struct Group {
        std::vector<Item> pins, labels, crosses, sheet_pins;
        std::vector<std::pair<const Page*, size_t>> lines;
        std::vector<std::pair<const Page*, size_t>> loose_name; // Names with nothing below them.
        bool named_here = true; // Its names do something on their own sheet.
        int near_net = 0;       // What it reaches without a bus.
    };

    static std::string pin_name( const Item& item, bool alone );
    std::string net_name( const Group& net ) const;
    void load( const Place& first, const std::vector<Place>& visits );
    bool fits( size_t more );
    bool buses_fit();
    void connect();
    void bus( Page& page );
    int name( const std::string& key );
    std::string own( const std::string& path, const std::string& name ) const { return "s" + path + " " + name; }
    static bool global( const Item& item );
    static std::string name_of( const Item& item );

    void sort();
    void pins( const Group& net );
    void piece( const Group& here, const Group& net );
    void far( const Group& net );
    void join_jumpers( const Page& page, const Circuit& circuit );
    void bus_names( const Group& here );
    void bus_entries( const Page& page );
    void pins_twice();
    void grounds();
    void units();
    void names();
    void line_ends( const Page& page );
    void sheets( const Page& page );
    void parts();

    void add( Rule rule, bool error, const Page& page, Point at, std::string detail );
    static std::vector<Item> single( const std::vector<Item>& pins );
    static std::vector<Item> connecting( const std::vector<Item>& pins );
    static std::string list( const std::vector<Item>& pins );
    static std::string words( const Item& pin );

    const Project& project_;
    Electrical& result_;
    std::vector<std::unique_ptr<Page>> pages_;
    std::map<std::string, const Page*> by_path_;
    std::map<std::string, int> names_;
    Groups groups_;
    size_t size_ = 0;
    std::map<std::string, std::vector<std::string>> aliases_; // Of all sheets together.
    std::map<int, Group> nets_, pieces_; // By number; a piece is the part on one sheet.
    std::vector<int> piece_net_;         // The net of the project for each number.
    std::set<std::string> known_;        // Faults that are listed already.
};


// Counts the work; false when the project is too large.
bool Check::fits( size_t more ) {
    if ( ( size_ += more ) > MAX_SIZE ) result_.problem = "This project is too large to check here";
    return result_.problem.empty();
}

bool Check::buses_fit() {
    const Members members( aliases_ );
    for ( const auto& page : pages_ ) {
        for ( const auto& l : page->sheet.labels )
            if ( !fits( members.of( unescape( l.name ) ).size() ) ) return false;
        for ( const auto& p : page->sheet.sheet_pins )
            if ( !fits( members.of( unescape( p.name ) ).size() ) ) return false;
    }
    return true;
}

void Check::load( const Place& first, const std::vector<Place>& visits ) {
    Uses uses;
    for ( const auto& visit : visits ) {
        std::string text;
        auto page = std::make_unique<Page>();
        page->place = visit;
        if ( !project_.read( visit.file, text ) || page->sheet.load( std::move( text ), visit.path, visit.path == first.path ? nullptr : &uses ) ) continue;
        if ( visit.path == first.path ) uses = page->sheet.uses;

        Circuit circuit( page->sheet );
        if ( !fits( circuit.lines.size() + circuit.terminals.size() ) ) return;
        std::vector<int> lines;
        const auto nets = circuit.nets( Circuit::Reading::KiCad10, &lines );
        std::map<int, int> numbers;
        const auto number = [&]( int n ) {
            const auto [found, fresh] = numbers.insert( { n, 0 } );
            if ( fresh ) found->second = groups_.add();
            return found->second;
        };
        for ( const int n : lines ) page->line_nets.push_back( number( n ) );

        // A cross belongs to what is exactly below it.
        std::map<Knot, int> places;
        for ( size_t i = 0; i < nets.size(); ++i )
            if ( nets[i] >= 0 && circuit.terminals[i].kind != Kind::Flag ) places[circuit.terminals[i].at] = number( nets[i] );
        std::set<int> buses;
        for ( size_t i = 0; i < circuit.lines.size(); ++i ) {
            const auto& l = circuit.lines[i];
            if ( l.bus ) buses.insert( page->line_nets[i] );
            else places[l.a] = places[l.b] = page->line_nets[i];
        }
        for ( size_t i = 0; i < nets.size(); ++i ) {
            const auto place = places.find( circuit.terminals[i].at );
            page->nets.push_back( nets[i] >= 0 ? number( nets[i] ) : place != places.end() ? place->second : groups_.add() );
            page->on_bus.push_back( buses.count( page->nets.back() ) > 0 );
        }
        // Both ends of an entry are one line, unless that end is on the bus.
        const size_t first_entry = size_t( std::find_if( circuit.terminals.begin(), circuit.terminals.end(), []( const auto& t ) { return t.kind == Kind::BusEntry; } ) - circuit.terminals.begin() );
        for ( size_t i = first_entry; i + 1 < nets.size() && circuit.terminals[i].kind == Kind::BusEntry; i += 2 )
            if ( !page->on_bus[i] && !page->on_bus[i + 1] ) groups_.join( page->nets[i], page->nets[i + 1] );

        join_jumpers( *page, circuit );
        if ( !result_.problem.empty() ) return;

        for ( const auto& j : circuit.joints )
            if ( circuit.differs( j.at, true ) ) add( Rule::Unclear, false, *page, point( j.at ), "A dot halfway a line: KiCad 10 connects there, KiCad 7 does not" );
        for ( const auto& t : circuit.terminals )
            if ( t.kind == Kind::Label && circuit.differs( t.at, false ) ) add( Rule::Unclear, false, *page, point( t.at ), "A name where lines cross: KiCad 10 connects them, KiCad 7 does not" );

        for ( const auto& t : circuit.terminals ) {
            if ( t.kind != Kind::Flag ) continue;
            const auto holds = [&]( const auto& o ) { return o.kind != Kind::Flag && o.kind != Kind::NoConnect && o.at == t.at; };
            const Point p = point( t.at );
            const auto edge = [&]( const auto& e ) {
                const auto far = []( Point a, Point b ) { return std::hypot( a.x - b.x, a.y - b.y ); };
                return far( e.first, p ) + far( p, e.second ) - far( e.first, e.second ) < 0.001f;
            };
            if ( std::any_of( page->sheet.rule_edges.begin(), page->sheet.rule_edges.end(), edge ) ) continue;
            if ( std::none_of( circuit.lines.begin(), circuit.lines.end(), [&]( const auto& l ) { return Circuit::on_line( l, t.at ); } ) && std::none_of( circuit.terminals.begin(), circuit.terminals.end(), holds ) )
                add( Rule::NameLoose, true, *page, point( t.at ), "A sign with rules for a line" );
        }
        const auto below = [&]( Knot at, bool bus ) { return std::any_of( circuit.lines.begin(), circuit.lines.end(), [&]( const auto& l ) { return l.bus == bus && Circuit::on_line( l, at ); } ); };
        for ( const auto& t : circuit.terminals )
            if ( t.kind == Kind::Label && below( t.at, true ) && below( t.at, false ) ) add( Rule::BusMix, true, *page, point( t.at ), "A name where a line meets a bus" );
        for ( const auto& j : circuit.joints )
            if ( below( j.at, true ) && below( j.at, false ) ) add( Rule::BusMix, true, *page, point( j.at ), "A dot where a line meets a bus; use an entry instead" );
        const auto variable = [&]( const std::string& name, Point at ) {
            if ( name.find( "${" ) != name.npos ) add( Rule::Unclear, false, *page, at, name + " holds a variable, which KiCad fills in; it can then meet another name" );
        };
        for ( const auto& l : page->sheet.labels ) variable( l.name, l );
        for ( const auto& p : page->sheet.sheet_pins ) variable( p.name, p );
        for ( const auto& s : page->sheet.symbols )
            if ( s.power && !s.pins.empty() ) variable( page->sheet.power_by_pin ? s.pins[0].name : s.stored_value, s.pins[0].end );

        page->terminals = std::move( circuit.terminals );
        page->lines = std::move( circuit.lines );
        aliases_.insert( page->sheet.aliases.begin(), page->sheet.aliases.end() );
        by_path_[visit.path] = page.get();
        pages_.push_back( std::move( page ) );
    }
}

// A jumper is one connection inside its part.
void Check::join_jumpers( const Page& page, const Circuit& circuit ) {
    for ( size_t i = 0; i < circuit.terminals.size() && circuit.terminals[i].kind == Kind::Pin; ) {
        const auto& part = page.sheet.symbols[size_t( circuit.terminals[i].symbol )];
        std::map<std::string, int> known;
        for ( size_t pin = 0; pin < part.pins.size() && i < circuit.terminals.size(); ++pin, ++i ) {
            const auto& number = part.pins[pin].number;
            const auto join = [&]( const std::string& key ) {
                if ( const auto [found, fresh] = known.insert( { key, page.nets[i] } ); !fresh ) groups_.join( page.nets[i], found->second );
            };
            if ( part.same_number_joined ) join( "n" + number );
            if ( !part.jumpers ) continue;
            const auto groups = part.jumpers->find( number );
            if ( groups == part.jumpers->end() ) continue;
            if ( !fits( groups->second.size() ) ) return;
            for ( const int group : groups->second ) join( "g" + std::to_string( group ) );
        }
        if ( part.pins.empty() ) ++i;
    }
}

int Check::name( const std::string& key ) {
    const auto [found, fresh] = names_.insert( { key, 0 } );
    if ( fresh ) found->second = groups_.add();
    return found->second;
}

// A name for the whole project instead of one sheet.
bool Check::global( const Item& item ) {
    if ( item.label ) return item.label->kind == "global_label";
    return item.pin && item.type == Type::PowerIn && ( item.part->power ? !item.part->local_power : item.pin->hidden );
}

// The name that an item gives to its net, or empty.
std::string Check::name_of( const Item& item ) {
    if ( item.label ) return unescape( item.label->name );
    if ( !item.pin || item.type != Type::PowerIn ) return {};
    if ( item.part->power && !item.page->sheet.power_by_pin ) return unescape( item.part->stored_value );
    return item.part->power || item.pin->hidden ? unescape( item.pin->name ) : std::string();
}

// In a name of a net a slash is between two sheets, so another one is written out.
static std::string without_slash( std::string name ) {
    for ( size_t at = name.find( '/' ); at != name.npos; at = name.find( '/', at ) ) name.replace( at, 1, "{slash}" );
    return name;
}

// A net without a name has that of a pin.
std::string Check::pin_name( const Item& item, bool alone ) {
    const auto& pins = item.part->pins;
    const auto name = without_slash( item.pin->name );
    const bool named = !name.empty() && name != "~" && name != item.pin->number;
    const bool twice = std::count_if( pins.begin(), pins.end(), [&]( const Pin& p ) { return p.name == item.pin->name; } ) > 1;
    std::string result = ( alone ? "unconnected-(" : "Net-(" ) + item.part->stored_reference;
    if ( item.part->units > 1 ) result += item.part->reference.substr( std::min( item.part->part.size(), item.part->reference.size() ) );
    if ( named ) result += "-" + name;
    if ( !named || twice || alone ) result += "-Pad" + item.pin->number;
    return result + ")";
}

// What KiCad calls this net: by a name for the whole project, by one of the highest
// sheet, or by a pin.
std::string Check::net_name( const Group& net ) const {
    struct Name {
        int rank;
        size_t depth;
        std::string text;
        bool operator<( const Name& o ) const { return rank != o.rank ? rank < o.rank : depth != o.depth ? depth < o.depth : text < o.text; }
    };
    std::vector<Name> names;
    const auto path = [&]( const Item& item ) {
        // The names of the sheets on the way, from below the first one.
        const auto& own_path = item.page->place.path;
        std::string result = "/";
        for ( size_t at = own_path.find( '/', 1 ); at != own_path.npos; at = own_path.find( '/', at + 1 ) ) {
            const auto above = by_path_.find( own_path.substr( 0, at ) );
            const auto uuid = own_path.substr( at + 1, own_path.find( '/', at + 1 ) - at - 1 );
            if ( above == by_path_.end() ) continue;
            for ( const auto& s : above->second->sheet.sheets )
                if ( s.uuid == uuid ) result += s.name + "/";
        }
        return result;
    };
    const auto depth = [&]( const Item& item ) { return size_t( std::count( item.page->place.path.begin(), item.page->place.path.end(), '/' ) ); };
    for ( const auto& p : net.pins ) {
        if ( name_of( p ).empty() ) continue;
        const auto name = without_slash( p.part->power && !p.page->sheet.power_by_pin ? p.part->stored_value : p.pin->name );
        names.push_back( { global( p ) ? 0 : 1, depth( p ), global( p ) ? name : path( p ) + name } );
    }
    for ( const auto& l : net.labels ) {
        const auto name = without_slash( l.label->name );
        const bool everywhere = l.label->kind == "global_label";
        names.push_back( { everywhere ? 0 : l.label->kind == "label" ? 2 : 3, everywhere ? 0 : depth( l ), everywhere ? name : path( l ) + name } );
    }
    for ( const auto& p : net.sheet_pins )
        names.push_back( { 4, depth( p ), path( p ) + p.page->sheet.sheets[size_t( p.sheet_pin->sheet )].name + "/" + without_slash( p.sheet_pin->name ) } );
    if ( !names.empty() ) return std::min_element( names.begin(), names.end() )->text;

    // A pin with a name of its own goes before one that needs its number.
    std::vector<std::pair<bool, std::string>> pins;
    for ( const auto& p : net.pins )
        if ( !p.part->power ) {
            const auto name = pin_name( p, net.pins.size() == 1 );
            pins.push_back( { name.find( "-Pad" ) != name.npos, name } );
        }
    return pins.empty() ? "" : std::min_element( pins.begin(), pins.end() )->second;
}

// Fills the pieces: what belongs together on each sheet by its lines.
void Check::sort() {
    for ( const auto& page : pages_ ) {
        size_t pin = 0, label = 0, sheet_pin = 0;
        int part = NO_OWNER;
        for ( size_t i = 0; i < page->terminals.size(); ++i ) {
            const auto& t = page->terminals[i];
            Item item;
            item.page = page.get();
            item.terminal = i;
            auto& piece = pieces_[item.piece = groups_.root( page->nets[i] )];
            switch ( t.kind ) {
            case Kind::Pin:
                pin = t.symbol == part ? pin + 1 : 0;
                part = t.symbol;
                item.part = &page->sheet.symbols[size_t( part )];
                item.pin = &item.part->pins[pin];
                item.type = type_of( item.pin->type );
                piece.pins.push_back( item );
                break;
            case Kind::Label:
                item.label = &page->sheet.labels[label++];
                piece.labels.push_back( item );
                break;
            case Kind::SheetPin:
                item.sheet_pin = &page->sheet.sheet_pins[sheet_pin++];
                piece.sheet_pins.push_back( item );
                break;
            case Kind::NoConnect: piece.crosses.push_back( item ); break;
            case Kind::BusEntry:
            case Kind::Flag: break;
            }
        }
        for ( size_t i = 0; i < page->lines.size(); ++i ) pieces_[groups_.root( page->line_nets[i] )].lines.push_back( { page.get(), i } );
    }
}

// The members of a bus have no line of their own; their names connect them.
void Check::bus( Page& page ) {
    const Members members( aliases_ );
    struct Named {
        std::vector<std::string> plain; // Without the name of the group.
        std::vector<int> numbers;
        std::vector<int> own;           // The same names on this sheet, for a sheet pin.
        bool vector = false;
        size_t terminal = 0;
    };
    std::map<int, std::vector<Named>> buses;
    size_t label = 0, sheet_pin = 0;

    for ( size_t i = 0; i < page.terminals.size(); ++i ) {
        const Kind kind = page.terminals[i].kind;
        if ( kind != Kind::Label && kind != Kind::SheetPin ) continue;
        const Label* l = kind == Kind::Label ? &page.sheet.labels[label++] : nullptr;
        const SheetPin* p = l ? nullptr : &page.sheet.sheet_pins[sheet_pin++];
        const std::string text = unescape( l ? l->name : p->name );
        const auto names = members.of( text );
        if ( names.empty() ) continue;

        Named named;
        named.vector = Members::start( text ) == text.npos;
        named.terminal = i;
        const size_t prefix = named.vector || text.front() == '{' ? 0 : Members::start( text ) + 1;
        for ( const auto& member : names ) {
            named.plain.push_back( member.substr( prefix ) );
            if ( p ) {
                named.numbers.push_back( name( "b" + page.place.path + "/" + page.sheet.sheets[size_t( p->sheet )].uuid + " " + member ) );
                named.own.push_back( name( own( page.place.path, member ) ) );
                continue;
            }
            const int here = name( own( page.place.path, member ) );
            if ( l->kind == "global_label" ) groups_.join( here, name( "g" + member ) );
            if ( l->kind == "hierarchical_label" ) groups_.join( here, name( "b" + page.place.path + " " + member ) );
            named.numbers.push_back( here );
        }
        buses[groups_.root( page.nets[i] )].push_back( std::move( named ) );
    }

    const auto unclear = [&]( const Named& n, const std::string& why ) { add( Rule::Unclear, false, page, point( page.terminals[n.terminal].at ), why ); };

    // D[0..7] and A[0..7] on one bus connect in order; groups by the names inside.
    for ( const auto& [net, list] : buses ) {
        std::map<std::string, int> known; // The names inside a group so far.
        if ( !list[0].vector )
            for ( size_t m = 0; m < list[0].numbers.size(); ++m ) known.insert( { list[0].plain[m], list[0].numbers[m] } );
        // Without a label the sheet pin gives the bus its names.
        if ( page.on_bus[list[0].terminal] && std::all_of( list.begin(), list.end(), []( const Named& n ) { return !n.own.empty(); } ) )
            for ( size_t k = 0; k < list[0].own.size(); ++k ) groups_.join( list[0].own[k], list[0].numbers[k] );
        for ( size_t i = 1; i < list.size(); ++i )
            for ( size_t k = 0; k < list[i].numbers.size(); ++k ) {
                // KiCad ties the members of a group together here, which nobody means.
                if ( list[i].vector != list[0].vector ) {
                    unclear( list[i], "This bus is a row of numbers in one place and a group of names in another" );
                    break;
                }
                if ( list[i].vector ) {
                    if ( k < list[0].numbers.size() ) groups_.join( list[i].numbers[k], list[0].numbers[k] );
                    continue;
                }
                const auto [found, fresh] = known.insert( { list[i].plain[k], list[i].numbers[k] } );
                if ( !fresh ) groups_.join( list[i].numbers[k], found->second );
                else unclear( list[i], list[i].plain[k] + " is not in every name of this bus" );
            }
    }
}

void Check::connect() {
    const auto each = [&]( auto use ) {
        for ( const auto& [number, piece] : pieces_ )
            for ( const auto* items : { &piece.pins, &piece.labels } )
                for ( const auto& item : *items )
                    if ( const auto text = name_of( item ); !text.empty() ) use( number, item, text );
    };
    // First what meets on one sheet. A name there needs a pin, or two sheets, or to be
    // a name for more than this sheet.
    each( [&]( int number, const Item& item, const std::string& text ) { groups_.join( number, name( own( item.page->place.path, text ) ) ); } );
    std::map<int, size_t> pins, sheet_pins;
    for ( const auto& [number, piece] : pieces_ ) {
        const int here = groups_.root( number );
        pins[here] += connecting( piece.pins ).size() +
            size_t( std::count_if( piece.labels.begin(), piece.labels.end(), []( const Item& l ) { return l.label->kind != "label"; } ) );
        sheet_pins[here] += piece.sheet_pins.size();
    }
    const Members members( aliases_ );
    for ( const auto& [number, piece] : pieces_ ) {
        const size_t ways = piece.sheet_pins.size() +
            size_t( std::count_if( piece.labels.begin(), piece.labels.end(), []( const Item& l ) { return l.label->kind != "label"; } ) );
        if ( !ways ) continue;
        const auto& path = ( piece.sheet_pins.empty() ? piece.labels : piece.sheet_pins )[0].page->place.path;
        std::set<std::string> lines;
        for ( const auto* items : { &piece.labels, &piece.sheet_pins } )
            for ( const auto& item : *items )
                for ( auto& member : members.of( unescape( item.label ? item.label->name : item.sheet_pin->name ) ) ) lines.insert( std::move( member ) );
        for ( const auto& line : lines )
            if ( const auto known = names_.find( own( path, line ) ); known != names_.end() ) sheet_pins[groups_.root( known->second )] += ways;
    }
    for ( auto& [number, piece] : pieces_ ) piece.named_here = pins[groups_.root( number )] > 0 || sheet_pins[groups_.root( number )] > 1;

    each( [&]( int number, const Item& item, const std::string& text ) {
        if ( global( item ) ) groups_.join( number, name( "g" + text ) );
        if ( item.label && item.label->kind == "hierarchical_label" ) groups_.join( number, name( "h" + item.page->place.path + " " + text ) );
    } );
    for ( const auto& [number, piece] : pieces_ )
        for ( const auto& p : piece.sheet_pins )
            groups_.join( number, name( "h" + p.page->place.path + "/" + p.page->sheet.sheets[size_t( p.sheet_pin->sheet )].uuid + " " + unescape( p.sheet_pin->name ) ) );
    for ( auto& [number, piece] : pieces_ ) piece.near_net = groups_.root( number );
    for ( auto& page : pages_ ) bus( *page );

    for ( const auto& [number, piece] : pieces_ ) {
        auto& net = nets_[groups_.root( number )];
        net.pins.insert( net.pins.end(), piece.pins.begin(), piece.pins.end() );
        net.labels.insert( net.labels.end(), piece.labels.begin(), piece.labels.end() );
        net.crosses.insert( net.crosses.end(), piece.crosses.begin(), piece.crosses.end() );
        net.sheet_pins.insert( net.sheet_pins.end(), piece.sheet_pins.begin(), piece.sheet_pins.end() );
        if ( piece.labels.size() == 1 && members.of( name_of( piece.labels[0] ) ).empty() && piece.lines.empty() && piece.pins.empty() && piece.sheet_pins.empty() && piece.crosses.empty() )
            net.loose_name.push_back( { piece.labels[0].page, piece.labels[0].terminal } );
    }
}


// The same place on a sheet that is used more than once is one fault.
void Check::add( Rule rule, bool error, const Page& page, Point at, std::string detail ) {
    const Knot k = knot( at );
    const auto key = std::to_string( int( rule ) ) + " " + std::to_string( k.x ) + " " + std::to_string( k.y ) + " " + page.place.file +
        ( rule == Rule::TwoNames || rule == Rule::SameName ? detail : "" );
    if ( !known_.insert( key ).second ) return;
    if ( ++( error ? result_.errors : result_.warnings ) > MAX_FAULTS ) {
        ++result_.left_out;
        return;
    }
    if ( detail.size() > MAX_DETAIL ) detail = detail.substr( 0, MAX_DETAIL ) + "...";
    // A line above a name is written as ~{NAME}.
    for ( size_t at = detail.find( "~{" ); at != detail.npos; at = detail.find( "~{", at ) ) {
        const size_t end = detail.find( '}', at );
        if ( end != detail.npos ) detail.erase( end, 1 );
        detail.erase( at, 2 );
    }
    int ignored = 0;
    result_.faults.push_back( { rule, error, page.place, at, printable( detail, ignored ) } );
}

std::string Check::words( const Item& item ) {
    if ( item.part->power ) return item.part->value;
    std::string result = item.part->reference + " pin " + item.pin->number;
    if ( !item.pin->name.empty() && item.pin->name != "~" && item.pin->name != item.pin->number ) result += " (" + item.pin->name + ")";
    return result;
}

std::string Check::list( const std::vector<Item>& pins ) {
    std::vector<std::string> names;
    for ( const auto& p : pins )
        if ( const auto text = words( p ); std::find( names.begin(), names.end(), text ) == names.end() ) names.push_back( text );
    std::string result;
    for ( size_t i = 0; i < std::min( names.size(), MAX_NAMES ); ++i ) result += ( i ? ", " : "" ) + names[i];
    if ( names.size() > MAX_NAMES ) result += " and " + std::to_string( names.size() - MAX_NAMES ) + " more";
    return result;
}

// Some parts have several pins on one place, which count as one.
std::vector<Check::Item> Check::single( const std::vector<Item>& pins ) {
    std::vector<Item> result;
    std::set<std::pair<const Symbol*, Knot>> places;
    for ( const auto& p : pins )
        if ( places.insert( { p.part, p.page->terminals[p.terminal].at } ).second ) result.push_back( p );
    return result;
}

// Without those that have no connection inside their part.
std::vector<Check::Item> Check::connecting( const std::vector<Item>& pins ) {
    auto result = single( pins );
    result.erase( std::remove_if( result.begin(), result.end(), []( const Item& p ) { return p.type == Type::NotConnected; } ), result.end() );
    return result;
}

// What the pins of one net do to each other.
void Check::pins( const Group& net ) {
    std::array<std::vector<Item>, TYPES> kinds;
    const auto all_pins = single( net.pins );
    for ( const auto& p : all_pins ) kinds[size_t( p.type )].push_back( p );
    const auto has = [&]( Type type ) { return !kinds[size_t( type )].empty(); };

    // One line for each two kinds that should not meet.
    for ( size_t a = 0; a < TYPES; ++a )
        for ( size_t b = a; b < TYPES; ++b ) {
            const char verdict = MEET[a][b];
            if ( verdict == '.' || kinds[a].empty() || kinds[b].size() < ( a == b ? 2u : 1u ) ) continue;
            auto both = kinds[a];
            if ( a != b ) both.insert( both.begin() + 1, kinds[b].begin(), kinds[b].end() );
            const auto& place = kinds[b].back();
            add( Rule::PinsFight, verdict == 'E', *place.page, place.at(), std::string( TYPE_NAMES[a] ) + " and " + TYPE_NAMES[b] + ": " + list( both ) );
        }

    if ( !net.crosses.empty() ) return;
    if ( has( Type::PowerIn ) ) {
        if ( !has( Type::PowerOut ) ) {
            const auto& all = kinds[size_t( Type::PowerIn )];
            const auto sign = std::find_if( all.begin(), all.end(), []( const Item& p ) { return p.part->power; } );
            const Item& place = sign != all.end() ? *sign : all.front();
            add( Rule::PowerMissing, true, *place.page, place.at(), "No supply output feeds " + ( sign != all.end() ? place.part->value : list( all ) ) + ". Put the part Power flag where the power comes in" );
        }
    } else if ( has( Type::Input ) && !has( Type::Output ) && !has( Type::Bidirectional ) && !has( Type::TriState ) && !has( Type::Passive ) && !has( Type::PowerOut ) ) {
        const auto& place = kinds[size_t( Type::Input )].front();
        add( Rule::InputOpen, true, *place.page, place.at(), "Nothing gives a signal to " + list( kinds[size_t( Type::Input )] ) );
    }
}

// What hangs together on one sheet, (here), as part of the whole (net).
void Check::piece( const Group& here, const Group& net ) {
    const bool bus = std::any_of( here.lines.begin(), here.lines.end(), []( const auto& l ) { return l.first->lines[l.second].bus; } );
    bus_names( here );
    if ( bus ) return;

    const auto real = connecting( here.pins );
    const bool named = !here.labels.empty() || !here.sheet_pins.empty();

    // Signs that only meet each other are one fault, wherever they are.
    const auto sign = []( const Item& p ) { return p.part->power && p.type != Type::PowerOut; };
    const bool signs = !real.empty() && !named && !here.lines.empty() && std::all_of( real.begin(), real.end(), sign );
    const bool used = signs && std::any_of( net.pins.begin(), net.pins.end(), []( const Item& p ) { return !p.part->power && p.type != Type::NotConnected; } );
    const auto first = std::find_if( net.pins.begin(), net.pins.end(), [&]( const Item& p ) { return sign( p ) && !pieces_.at( p.piece ).lines.empty(); } );
    const bool other = signs && first != net.pins.end() && ( first->page != real[0].page || first->terminal != real[0].terminal );
    if ( ( real.size() == 1 || signs ) && !named && here.crosses.empty() && real[0].type != Type::Free && !used && !other ) {
        const auto& p = real[0];
        const bool by_name = p.pin->hidden && p.type == Type::PowerIn && !p.part->power && net.pins.size() > 1;
        if ( !by_name ) add( Rule::PinOpen, true, *p.page, p.at(), words( p ) );
    }

    if ( here.sheet_pins.size() == 1 && here.lines.empty() && here.labels.empty() && here.pins.empty() && here.crosses.empty() ) {
        const auto& p = here.sheet_pins[0];
        add( Rule::PinOpen, true, *p.page, p.at(), "Pin " + p.sheet_pin->name + " of sheet " + p.page->sheet.sheets[size_t( p.sheet_pin->sheet )].name );
    }

    for ( const auto& p : here.pins )
        if ( p.type == Type::NotConnected && ( !here.lines.empty() || single( here.pins ).size() > 1 ) )
            add( Rule::CrossUsed, false, *p.page, p.at(), words( p ) + " has no connection inside its part" );
    if ( !here.crosses.empty() ) {
        const auto& cross = here.crosses.back();
        const auto all = connecting( net.pins );
        if ( real.empty() && !named && ( here.pins.empty() || !here.lines.empty() ) ) add( Rule::CrossLoose, false, *cross.page, cross.at(), "" );
        else if ( real.size() > 1 ) add( Rule::CrossUsed, false, *cross.page, cross.at(), list( real ) );
        else if ( all.size() > 1 && here.sheet_pins.empty() ) add( Rule::CrossUsed, false, *cross.page, cross.at(), "By its name also " + list( all ) );
    }

    if ( real.empty() && !named && !here.lines.empty() ) {
        const auto [page, number] = here.lines.front();
        add( Rule::LineLoose, true, *page, point( page->lines[number].a ), "" );
    }

    for ( const auto& l : here.labels ) {
        const auto text = name_of( l );
        if ( !Members( aliases_ ).of( text ).empty() ) continue; // A bus.
        // One name on nothing at all is the fault to solve first.
        const auto loose = std::find_if( net.loose_name.begin(), net.loose_name.end(), [&]( const auto& n ) { return n.first == l.page; } );
        if ( loose != net.loose_name.end() ) {
            if ( loose->second == l.terminal ) add( Rule::NameLoose, true, *l.page, l.at(), text );
            continue;
        }
        const auto all = connecting( net.pins );
        const auto pins = std::count_if( net.pins.begin(), net.pins.end(), []( const Item& p ) { return p.type != Type::NotConnected; } );
        if ( all.empty() || ( !here.named_here && all.size() > 1 && net.crosses.empty() ) ) add( Rule::NameLoose, true, *l.page, l.at(), text );
        else if ( all.size() == 1 && pins == 1 && net.crosses.empty() ) add( Rule::NameAlone, false, *l.page, l.at(), text + " only reaches " + words( all[0] ) );
    }

    // Two names that are put on the same lines.
    std::map<std::string, const Item*> own;
    for ( const auto* items : { &here.pins, &here.labels } )
        for ( const auto& item : *items )
            if ( const auto text = name_of( item ); !text.empty() ) own.insert( { text, &item } );
    if ( own.size() > 1 ) {
        std::string all;
        for ( const auto& [text, item] : own ) all += ( all.empty() ? "" : " and " ) + text;
        const Item& last = *own.rbegin()->second;
        add( Rule::TwoNames, false, *last.page, last.at(), all );
        for ( const auto& p : last.page->sheet.sheet_pins )
            if ( own.count( unescape( p.name ) ) && std::none_of( net.sheet_pins.begin(), net.sheet_pins.end(), [&]( const Item& o ) { return o.sheet_pin == &p; } ) )
                add( Rule::Unclear, false, *last.page, last.at(), "A sheet also has a pin " + unescape( p.name ) + "; KiCad may connect them" );
    }
}

// A name for the whole project that meets another one, or a bus, on another sheet.
void Check::far( const Group& net ) {
    // The parts of the net that such a name does reach.
    std::map<std::string, std::set<int>> where;
    std::set<int> parts;
    const Item* last = nullptr;
    for ( const auto* items : { &net.pins, &net.labels } )
        for ( const auto& item : *items ) {
            const int piece = item.page->nets[item.terminal];
            parts.insert( pieces_.at( item.piece ).near_net );
            if ( !global( item ) ) continue;
            where[name_of( item )].insert( piece );
            last = &item;
        }
    if ( where.empty() ) return;
    std::set<int> reached = where.begin()->second;
    for ( size_t before = 0; before != reached.size(); ) {
        before = reached.size();
        for ( const auto& [text, places] : where )
            if ( std::any_of( places.begin(), places.end(), [&]( int n ) { return reached.count( n ) > 0; } ) ) reached.insert( places.begin(), places.end() );
    }
    std::string all;
    bool apart = parts.size() > 1;
    for ( const auto& [text, places] : where ) {
        all += ( all.empty() ? "" : " and " ) + text;
        apart |= !reached.count( *places.begin() );
    }
    if ( apart ) add( Rule::Unclear, false, *last->page, last->at(), all + ( where.size() > 1 ? " meet by way of a sheet or a bus" : " also goes through a bus" ) + "; KiCad may keep them apart" );
}

// Names that are easily mixed up.
void Check::names() {
    std::map<std::string, const Item*> global_names;
    std::map<std::string, std::vector<std::pair<std::string, const Item*>>> spellings;
    const auto each = [&]( auto use ) {
        for ( const auto& [number, piece] : pieces_ )
            for ( const auto* items : { &piece.pins, &piece.labels } )
                for ( const auto& item : *items )
                    if ( const auto text = name_of( item ); !text.empty() ) use( item, text );
    };
    each( [&]( const Item& item, const std::string& text ) {
        if ( global( item ) ) global_names.insert( { text, &item } );
        std::string low = text;
        std::transform( low.begin(), low.end(), low.begin(), []( unsigned char c ) { return char( std::tolower( c ) ); } );
        auto& known = spellings[low];
        const auto same = [&]( const auto& k ) { return k.first == text && k.second->page == item.page && global( *k.second ) == global( item ); };
        if ( std::none_of( known.begin(), known.end(), same ) ) known.push_back( { text, &item } );
    } );
    std::set<std::string> told;
    each( [&]( const Item& item, const std::string& text ) {
        if ( item.label && item.label->kind == "label" && global_names.count( text ) && told.insert( text ).second )
            add( Rule::LocalAndGlobal, false, *item.page, item.at(), text + " is a name on this sheet and one for the whole project" );
    } );
    // Names of one sheet only on two sheets never meet.
    const auto local = []( const Item& item ) { return item.label && item.label->kind == "label"; };
    for ( const auto& [low, items] : spellings )
        for ( size_t i = 1; i < items.size(); ++i ) {
            const auto& [name, item] = items[i];
            const auto other = std::find_if( items.begin(), items.begin() + long( i ), [&, n = &name, it = item]( const auto& o ) {
                return o.first != *n && ( o.second->page == it->page || !local( *o.second ) || !local( *it ) );
            } );
            if ( other == items.begin() + long( i ) ) continue;
            add( Rule::AlmostSame, false, *item->page, item->at(), other->first + " and " + name );
            break;
        }
}

void Check::line_ends( const Page& page ) {
    std::map<Knot, int> ends;
    for ( const auto& l : page.lines )
        if ( !l.bus ) ++ends[l.a], ++ends[l.b];
    std::set<Knot> held;
    for ( const auto& t : page.terminals ) held.insert( t.at );
    for ( const auto& j : page.sheet.junctions ) held.insert( knot( j ) );
    for ( const auto& l : page.lines )
        for ( const Knot k : { l.a, l.b } )
            if ( !l.bus && !( l.a == l.b ) && ends[k] == 1 && !held.count( k ) ) add( Rule::LineEnd, false, page, point( k ), "" );
}

// The short slanted lines between a bus and a line.
void Check::bus_entries( const Page& page ) {
    std::set<int> lines;
    for ( size_t i = 0; i < page.lines.size(); ++i )
        if ( !page.lines[i].bus ) lines.insert( groups_.root( page.line_nets[i] ) );
    size_t i = 0;
    while ( i < page.terminals.size() && page.terminals[i].kind != Kind::BusEntry ) ++i;
    const Members members( aliases_ );
    for ( ; i + 1 < page.terminals.size() && page.terminals[i].kind == Kind::BusEntry; i += 2 ) {
        const bool first = page.on_bus[i], second = page.on_bus[i + 1];
        const size_t free = first ? i + 1 : i, bus = first ? i : i + 1;
        const auto& at = page.terminals[free].at;
        const auto net = nets_.find( groups_.root( page.nets[free] ) );
        const bool pin = net != nets_.end() && !net->second.pins.empty();
        const bool line = std::any_of( page.lines.begin(), page.lines.end(), [&]( const auto& l ) { return !l.bus && Circuit::on_line( l, at ); } );
        if ( !line && ( first || second ) ) {
            add( Rule::LineEnd, false, page, point( at ), "The other end is on a bus" );
            if ( !pin ) add( Rule::LineLoose, true, page, point( at ), "It only touches a bus" );
        }
        if ( first == second || !pin ) continue;

        // Of two names KiCad takes the first in the alphabet. A name for the whole
        // project may leave the bus.
        std::set<std::string> inside, names;
        std::string title;
        bool whole = false, elsewhere = false;
        const int bus_piece = groups_.root( page.nets[bus] );
        for ( size_t k = 0, label = 0, sheet_pin = 0; k < page.terminals.size(); ++k ) {
            const Kind kind = page.terminals[k].kind;
            if ( kind != Kind::Label && kind != Kind::SheetPin ) continue;
            const auto text = unescape( kind == Kind::Label ? page.sheet.labels[label++].name : page.sheet.sheet_pins[sheet_pin++].name );
            if ( groups_.root( page.nets[k] ) != bus_piece ) continue;
            for ( const auto& member : members.of( text ) ) inside.insert( member );
            title = text;
        }
        for ( const auto* items : { &net->second.pins, &net->second.labels } )
            for ( const auto& item : *items )
                if ( const auto text = name_of( item ); !text.empty() ) {
                    if ( global( item ) || item.page == &page ) names.insert( text ), whole |= global( item );
                    else elsewhere |= inside.count( text ) > 0;
                }
        for ( const auto& p : net->second.sheet_pins ) elsewhere |= inside.count( unescape( p.sheet_pin->name ) ) > 0;
        if ( whole || elsewhere || ( !names.empty() && inside.count( *names.begin() ) ) ) continue;
        add( Rule::NotInBus, false, page, point( at ), ( names.empty() ? "It has no name" : *names.begin() + " is not one of its names" ) + ( title.empty() ? ", and neither has the bus" : ", the bus is " + title ) );
    }
}

// A bus has a name such as D[0..7], a line has not.
void Check::bus_names( const Group& here ) {
    if ( here.lines.empty() ) return;
    const bool bus = std::any_of( here.lines.begin(), here.lines.end(), []( const auto& l ) { return l.first->lines[l.second].bus; } );
    const Members members( aliases_ );
    std::set<std::string> names;
    const Item* last = nullptr;
    for ( const auto* items : { &here.labels, &here.sheet_pins } )
        for ( const auto& item : *items ) {
            const auto text = unescape( item.label ? item.label->name : item.sheet_pin->name );
            const bool of_bus = !members.of( text ).empty() || text == "{}";
            if ( of_bus != bus ) add( Rule::BusMix, true, *item.page, item.at(), text + ( bus ? " is the name of one line, but it is on a bus" : " is the name of a bus, but it is on one line" ) );
            if ( bus && item.label && names.insert( text ).second ) last = &item;
        }
    if ( names.size() < 2 ) return;
    std::string all;
    for ( const auto& n : names ) all += ( all.empty() ? "" : " and " ) + n;
    add( Rule::TwoNames, false, *last->page, last->at(), all );
}

// Two names that KiCad takes for one.
static bool alike( std::string a, std::string b ) {
    for ( auto* s : { &a, &b } ) {
        std::transform( s->begin(), s->end(), s->begin(), []( unsigned char c ) { return char( std::tolower( c ) ); } );
        s->erase( 0, s->find_first_not_of( ' ' ) );
        s->erase( s->find_last_not_of( ' ' ) + 1 );
    }
    return a == b;
}

// Signs on the edge of a sheet against the labels inside.
void Check::sheets( const Page& page ) {
    std::map<int, std::vector<const SheetPin*>> own_pins;
    for ( const auto& p : page.sheet.sheet_pins ) own_pins[p.sheet].push_back( &p );
    for ( size_t i = 0; i < page.sheet.sheets.size(); ++i ) {
        const auto& sheet = page.sheet.sheets[i];
        const auto inside = by_path_.find( page.place.path + "/" + sheet.uuid );
        if ( inside == by_path_.end() ) continue;
        const Page& child = *inside->second;
        for ( size_t k = 0; k < i; ++k )
            if ( alike( page.sheet.sheets[k].name, sheet.name ) ) {
                add( Rule::SheetTwice, true, page, sheet.box.center(), sheet.name + "; KiCad mixes up the names inside them" );
                break;
            }
        std::set<std::string> names, pins;
        for ( const auto& l : child.sheet.labels )
            if ( l.kind == "hierarchical_label" ) names.insert( unescape( l.name ) );
        for ( const auto* p : own_pins[int( i )] ) {
            pins.insert( unescape( p->name ) );
            if ( !names.count( unescape( p->name ) ) ) add( Rule::SheetPin, true, page, *p, p->name + " has no label inside " + sheet.name );
        }
        for ( const auto& l : child.sheet.labels )
            if ( l.kind == "hierarchical_label" && !pins.count( unescape( l.name ) ) )
                add( Rule::SheetPin, true, child, l, l.name + " has no pin on the sheet symbol of " + sheet.name );
    }
}

void Check::parts() {
    struct Seen {
        const Page* page;
        const Symbol* part;
    };
    std::map<std::string, std::vector<Seen>> parts;
    for ( const auto& page : pages_ )
        for ( const auto& s : page->sheet.symbols ) {
            if ( s.power || s.stored_reference.empty() || s.stored_reference[0] == '#' ) continue;
            const Point at = s.box.empty() ? Point{} : s.box.center();
            if ( !s.drawn ) add( Rule::NoDrawing, false, *page, at, s.reference + " has no drawing in this file, so its connections are not checked" );
            if ( s.stored_reference.back() == '?' || s.stored_reference.find_first_of( "0123456789" ) == std::string::npos ) {
                add( Rule::NoNumber, true, *page, at, s.stored_reference + " " + s.value );
                continue;
            }
            parts[s.stored_reference].push_back( { page.get(), &s } );
        }
    for ( const auto& [name, uses] : parts )
        for ( size_t i = 1; i < uses.size(); ++i ) {
            const auto &a = uses[0], &b = uses[i];
            const Point at = b.part->box.empty() ? Point{} : b.part->box.center();
            const bool units = a.part->units > 1 && b.part->units > 1;
            const bool twice = !units || std::any_of( uses.begin(), uses.begin() + long( i ), [&]( const Seen& s ) { return s.part->reference == b.part->reference; } );
            if ( twice ) add( Rule::SameName, true, *b.page, at, b.part->reference + " is used for more than one part" );
            else {
                if ( a.part->stored_value != b.part->stored_value )
                    add( Rule::UnitValues, true, *b.page, at, a.part->reference + " is " + a.part->value + ", " + b.part->reference + " is " + b.part->value );
                if ( !a.part->footprint.empty() && !b.part->footprint.empty() && a.part->footprint != b.part->footprint )
                    add( Rule::UnitFootprints, true, *b.page, at, a.part->reference + " has " + a.part->footprint + ", " + b.part->reference + " has " + b.part->footprint );
            }
        }
}

// Units that nobody placed. Their supply pins stay without a supply.
void Check::units() {
    struct Chip {
        const Page* page = nullptr;
        const Symbol* part = nullptr;
        std::set<int> placed;
    };
    std::map<std::string, Chip> chips;
    for ( const auto& page : pages_ )
        for ( const auto& s : page->sheet.symbols ) {
            if ( s.units < 2 || s.stored_reference.empty() || s.stored_reference.back() == '?' ) continue;
            auto& chip = chips[s.stored_reference];
            if ( !chip.part ) chip.page = page.get(), chip.part = &s;
            chip.placed.insert( s.unit );
        }
    for ( const auto& [name, chip] : chips ) {
        std::string missing, power, input;
        int number = 0;
        const auto& needs = chip.part->needs;
        for ( int unit = 1; unit <= chip.part->units; ++unit ) {
            if ( chip.placed.count( unit ) || unit >= int( needs.size() ) ) continue;
            std::string letters;
            for ( int n = unit; n > 0; n = ( n - 1 ) / 26 ) letters.insert( letters.begin(), char( 'A' + ( n - 1 ) % 26 ) );
            const int need = needs[size_t( unit )] | needs[0];
            for ( auto* list : { &missing, need & Symbol::NeedsPower ? &power : nullptr, need & ( Symbol::NeedsInput | Symbol::NeedsTwoWay ) ? &input : nullptr } )
                if ( list ) *list += ( list->empty() ? "" : ", " ) + letters;
            ++number;
        }
        if ( missing.empty() ) continue;
        std::string detail = chip.part->part + ( number == 1 ? " misses unit " : " misses units " ) + missing;
        if ( !power.empty() ) detail += "; the supply pins are in " + power;
        else if ( !input.empty() ) detail += "; there are inputs in " + input;
        add( Rule::UnitMissing, !power.empty(), *chip.page, chip.part->box.empty() ? Point{} : chip.part->box.center(), detail );
    }
}

// Two units can share a pin, and then it has to be one connection.
void Check::pins_twice() {
    std::map<std::pair<std::string, std::string>, std::vector<std::pair<int, const Item*>>> seen;
    for ( const auto& [number, net] : nets_ )
        for ( const auto& p : net.pins )
            if ( !p.part->stored_reference.empty() && p.part->stored_reference.back() != '?' ) seen[{ p.part->stored_reference, p.pin->number }].push_back( { p.type == Type::NotConnected ? -1 : number, &p } );
    for ( const auto& [name, uses] : seen )
        for ( size_t i = 1; i < uses.size(); ++i ) {
            const Item &a = *uses[0].second, &b = *uses[i].second;
            const bool same_part = a.part == b.part, units = a.part->units > 1 && b.part->units > 1 && a.part->unit != b.part->unit;
            // The same unit twice is a fault of its own.
            if ( ( uses[i].first == uses[0].first && uses[0].first >= 0 ) || !( same_part || units ) ) continue;
            add( Rule::PinTwice, true, *b.page, b.at(), "Pin " + name.second + " of " + a.part->part + " is drawn more than once, on connections that differ" );
        }
}

// A ground pin beside others that do go to ground. The names are those of KiCad.
void Check::grounds() {
    const auto ground = []( std::string name ) {
        std::transform( name.begin(), name.end(), name.begin(), []( unsigned char c ) { return char( std::toupper( c ) ); } );
        return name.find( "GND" ) != name.npos || name.find( "VSS" ) != name.npos || name.find( "EARTH" ) != name.npos;
    };
    std::map<const Symbol*, std::pair<bool, std::vector<const Item*>>> parts;
    for ( const auto& [number, net] : nets_ ) {
        const auto named = [&]( const Item& i ) { return ground( name_of( i ) ); };
        const bool good = std::any_of( net.pins.begin(), net.pins.end(), named ) || std::any_of( net.labels.begin(), net.labels.end(), named );
        for ( const auto& p : net.pins ) {
            if ( p.part->power || p.type != Type::PowerIn ) continue;
            auto& part = parts[p.part];
            part.first |= good;
            if ( !good && ground( p.pin->name ) && ( net.pins.size() > 1 || !net.labels.empty() ) ) part.second.push_back( &p );
        }
    }
    for ( const auto& [part, found] : parts )
        if ( found.first )
            for ( const Item* p : found.second ) add( Rule::GroundPin, false, *p->page, p->at(), words( *p ) + " is on another connection than ground" );
}

void Check::run( const Place& first ) {
    Walk walk( project_ );
    walk.visit( first );
    if ( !( result_.problem = walk.problem ).empty() ) return;
    load( first, walk.visits );
    if ( !result_.problem.empty() || !buses_fit() ) return;
    if ( pages_.empty() ) {
        result_.problem = first.file + " is not among the opened files";
        return;
    }

    sort();
    connect();
    for ( const auto& [number, net] : nets_ ) pins( net );
    for ( const auto& [number, here] : pieces_ ) piece( here, nets_[groups_.root( number )] );
    for ( const auto& [number, net] : nets_ ) far( net );
    names();
    parts();
    units();
    pins_twice();
    grounds();
    std::set<std::string> missing;
    for ( const auto& page : pages_ ) {
        line_ends( *page );
        bus_entries( *page );
        sheets( *page );
        for ( const auto& s : page->sheet.sheets )
            if ( !by_path_.count( page->place.path + "/" + s.uuid ) ) missing.insert( base_name( s.file ) );
    }
    result_.missing.assign( missing.begin(), missing.end() );

    for ( const auto& [number, net] : nets_ ) {
        Net known;
        const auto unused = []( const Item& p ) { return p.pin && p.type == Type::NotConnected; };
        for ( const auto& p : net.pins )
            // A line to such a pin ends nowhere.
            if ( unused( p ) ) result_.nets.push_back( { { { p.part->stored_reference, p.pin->number } }, pin_name( p, true ), { { p.page->place, p.at() } } } );
            else if ( !p.part->stored_reference.empty() && p.part->stored_reference[0] != '#' && !p.part->power ) known.ends.push_back( { p.part->stored_reference, p.pin->number } );
        std::sort( known.ends.begin(), known.ends.end() );
        known.ends.erase( std::unique( known.ends.begin(), known.ends.end() ), known.ends.end() );
        for ( const auto* items : { &net.pins, &net.labels, &net.crosses, &net.sheet_pins } )
            for ( const auto& item : *items )
                if ( !unused( item ) ) known.places.push_back( { item.page->place, item.at() } );
        known.name = net_name( net );
        if ( !known.places.empty() ) result_.nets.push_back( std::move( known ) );
    }

    std::stable_sort( result_.faults.begin(), result_.faults.end(), []( const Fault& a, const Fault& b ) { return a.error > b.error; } );
}

} // namespace


const char* describe( Rule rule ) {
    switch ( rule ) {
    case Rule::PinOpen: return "This pin is not connected";
    case Rule::InputOpen: return "An input without a signal";
    case Rule::PowerMissing: return "Nothing feeds this supply";
    case Rule::PinsFight: return "These pins should not meet";
    case Rule::CrossUsed: return "Marked as not connected, but it is";
    case Rule::CrossLoose: return "This cross is on nothing";
    case Rule::NameLoose: return "This name is on nothing";
    case Rule::NameAlone: return "A name with one pin only";
    case Rule::LineLoose: return "This line connects nothing";
    case Rule::LineEnd: return "This line ends on nothing";
    case Rule::TwoNames: return "Two names on one connection";
    case Rule::LocalAndGlobal: return "One name, used in two ways";
    case Rule::AlmostSame: return "Names that differ in capitals only";
    case Rule::SheetPin: return "Sheet and label do not match";
    case Rule::SameName: return "Two parts have this name";
    case Rule::NoNumber: return "This part has no number yet";
    case Rule::UnitValues: return "One chip with two values";
    case Rule::UnitFootprints: return "One chip with two footprints";
    case Rule::UnitMissing: return "Not all of this chip is placed";
    case Rule::PinTwice: return "One pin on two connections";
    case Rule::SheetTwice: return "Two sheets have this name";
    case Rule::BusMix: return "A bus and a line are mixed up";
    case Rule::NotInBus: return "This line is not in the bus";
    case Rule::GroundPin: return "A ground pin that is not on ground";
    case Rule::NoDrawing: return "The pins of this part are unknown";
    case Rule::Unclear: return "Not every KiCad reads this the same";
    }
    return "";
}

Electrical electrical_check( const Project& project, const Place& first ) {
    Electrical result;
    Check( project, result ).run( first );
    return result;
}

} // namespace pocketos::koper
