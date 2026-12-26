//
//  PocketOS Labs - RIZZISTA - rules for a board
//

// Includes
#include "rules.h"
#include "board.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace pocketos::koper {

namespace {

constexpr size_t MAX_JSON = 8u * 1024u * 1024u;
constexpr int MAX_DEPTH = 40;
constexpr size_t MAX_PATTERNS = 2000;     // And classes; more is no project of a person.
constexpr size_t MAX_PATTERN = 400;       // Letters.
constexpr size_t MAX_STEPS = 30000000;    // To compare names with patterns.
constexpr float LARGEST = 100; // Millimetres; more than this is no distance.

// Just enough of JSON to look values up.
struct Value {
    enum class Kind : uint8_t { Null, Number, Text, List, Object } kind = Kind::Null;
    double number = 0;
    std::string text;
    std::vector<Value> items;
    std::vector<std::string> names; // Of the items of an object.

    const Value& operator[]( const char* name ) const {
        static const Value NOTHING;
        for ( size_t i = 0; i < names.size(); ++i )
            if ( names[i] == name ) return items[i];
        return NOTHING;
    }
};

class Json {
public:
    explicit Json( const std::string& text ) : text_( text ) {}

    bool read( Value& out ) {
        return value( out, 0 ) && ( blank(), at_ == text_.size() );
    }

private:
    void blank() {
        while ( at_ < text_.size() && ( text_[at_] == ' ' || text_[at_] == '\n' || text_[at_] == '\r' || text_[at_] == '\t' ) ) ++at_;
    }
    bool take( char c ) {
        blank();
        if ( at_ >= text_.size() || text_[at_] != c ) return false;
        ++at_;
        return true;
    }
    bool word( const char* w ) {
        const size_t length = std::string( w ).size();
        if ( text_.compare( at_, length, w ) ) return false;
        at_ += length;
        return true;
    }
    bool string( std::string& out ) {
        if ( !take( '"' ) ) return false;
        while ( at_ < text_.size() && text_[at_] != '"' ) {
            char c = text_[at_++];
            if ( c == '\\' ) {
                if ( at_ >= text_.size() ) return false;
                c = text_[at_++];
                if ( c == 'n' ) c = '\n';
                if ( c == 't' ) c = '\t';
                if ( c == 'u' ) { // Not needed for a distance; the net then has no class.
                    at_ = std::min( at_ + 4, text_.size() );
                    c = '?';
                }
            }
            out += c;
        }
        return at_ < text_.size() && ++at_;
    }
    bool value( Value& out, int depth ) {
        blank();
        if ( depth > MAX_DEPTH || at_ >= text_.size() ) return false;
        const char c = text_[at_];
        if ( c == '"' ) {
            out.kind = Value::Kind::Text;
            return string( out.text );
        }
        if ( c == '{' || c == '[' ) {
            ++at_;
            const char end = c == '{' ? '}' : ']';
            out.kind = c == '{' ? Value::Kind::Object : Value::Kind::List;
            if ( take( end ) ) return true;
            do {
                if ( c == '{' ) {
                    out.names.emplace_back();
                    if ( !string( out.names.back() ) || !take( ':' ) ) return false;
                }
                out.items.emplace_back();
                if ( !value( out.items.back(), depth + 1 ) ) return false;
            } while ( take( ',' ) );
            return take( end );
        }
        if ( word( "null" ) || word( "false" ) ) return true;
        out.kind = Value::Kind::Number;
        out.number = 1;
        if ( word( "true" ) ) return true;
        char* end = nullptr;
        out.number = std::strtod( text_.c_str() + at_, &end );
        const size_t length = size_t( end - text_.c_str() ) - at_;
        at_ += length;
        return length > 0;
    }

    const std::string& text_;
    size_t at_ = 0;
};

bool take( const Value& from, const char* name, float& to ) {
    const auto& v = from[name];
    if ( v.kind != Value::Kind::Number || !( v.number >= 0 && v.number < double( LARGEST ) ) ) return false;
    to = float( v.number );
    return true;
}

std::u32string letters( const std::string& text ) {
    std::u32string result;
    for ( size_t i = 0; i < text.size(); ) {
        const auto lead = uint8_t( text[i++] );
        const int more = lead >= 0xf0 ? 3 : lead >= 0xe0 ? 2 : lead >= 0xc0 ? 1 : 0;
        char32_t code = more ? lead & ( 0x3fu >> more ) : lead;
        for ( int k = 0; k < more && i < text.size(); ++k ) code = code << 6 | ( uint8_t( text[i++] ) & 0x3f );
        result += code;
    }
    return result;
}

// KiCad reads a pattern in two ways, and one that fits is enough. In the first
// * is anything and ? is one letter.
bool plain_match( const std::u32string& pattern, const std::u32string& name, size_t& steps ) {
    size_t p = 0, n = 0, star = pattern.npos, from = 0;
    while ( n < name.size() ) {
        ++steps;
        if ( p < pattern.size() && pattern[p] == '*' ) star = p++, from = n;
        else if ( p < pattern.size() && ( pattern[p] == '?' || pattern[p] == name[n] ) ) ++p, ++n;
        else if ( star != pattern.npos ) p = star + 1, n = ++from;
        else return false;
    }
    while ( p < pattern.size() && pattern[p] == '*' ) ++p;
    return p == pattern.size();
}

// The second is a regular expression that begins at the first letter, with a $
// behind it. It walks along all its ways at once, so no pattern takes long.
class Expression {
public:
    explicit Expression( std::u32string text ) : text_( std::move( text ) ) {
        text_ += U'$';
        const auto whole = choice();
        good_ = !failed_ && at_ == text_.size();
        if ( !good_ ) return;
        start_ = whole.first;
        link( whole.second, add( { Kind::Done, 0, -1, -1 } ) );
    }

    bool unknown() const { return unknown_; } // It has something that is not followed here.

    bool matches( const std::u32string& name, size_t& steps ) const {
        if ( !good_ ) return false;
        std::vector<int> now, next;
        std::vector<size_t> seen( states_.size(), size_t( -1 ) );
        for ( size_t i = 0; i <= name.size(); ++i ) {
            next.clear();
            if ( !i ) now.assign( 1, start_ );
            // (now) grows while states without a letter are followed.
            for ( size_t k = 0; k < now.size(); ++k ) {
                const int number = now[k];
                if ( number < 0 || seen[size_t( number )] == i ) continue;
                seen[size_t( number )] = i;
                ++steps;
                const auto& s = states_[size_t( number )];
                const auto letter = i < name.size() ? name[i] : U'\0';
                switch ( s.kind ) {
                case Kind::Done: return true;
                case Kind::Split: now.push_back( s.one ), now.push_back( s.other ); break;
                case Kind::Begin: if ( i == 0 ) now.push_back( s.one ); break;
                case Kind::End: if ( i == name.size() ) now.push_back( s.one ); break;
                case Kind::Any: if ( i < name.size() ) next.push_back( s.one ); break;
                case Kind::Letter: if ( i < name.size() && letter == s.letter ) next.push_back( s.one ); break;
                case Kind::Set: if ( i < name.size() && sets_[s.letter].has( letter ) ) next.push_back( s.one ); break;
                }
            }
            now.swap( next );
        }
        return false;
    }

private:
    enum class Kind : uint8_t { Letter, Any, Set, Split, Begin, End, Done };
    struct State {
        Kind kind;
        char32_t letter; // Or the number of its set.
        int one, other;
    };
    struct Letters {
        bool turned = false;
        std::vector<std::pair<char32_t, char32_t>> ranges;
        bool has( char32_t c ) const {
            return turned != std::any_of( ranges.begin(), ranges.end(), [&]( const auto& r ) { return c >= r.first && c <= r.second; } );
        }
    };
    // The first state of a part, and the ways out of it that lead nowhere yet.
    using Ends = std::vector<std::pair<int, bool>>;
    using Piece = std::pair<int, Ends>;

    int add( State s ) {
        states_.push_back( s );
        return int( states_.size() ) - 1;
    }
    void link( const Ends& ends, int to ) {
        for ( const auto& [state, second] : ends ) ( second ? states_[size_t( state )].other : states_[size_t( state )].one ) = to;
    }
    bool more() const { return !failed_ && at_ < text_.size(); }
    Piece fail( bool unknown = false ) {
        failed_ = true;
        unknown_ = unknown_ || unknown;
        return { -1, {} };
    }

    Piece choice() {
        auto result = row();
        while ( more() && text_[at_] == '|' ) {
            ++at_;
            const auto other = row();
            const int split = add( { Kind::Split, 0, result.first, other.first } );
            result.first = split;
            result.second.insert( result.second.end(), other.second.begin(), other.second.end() );
        }
        return result;
    }
    Piece row() {
        // Something to begin with, also when the row is empty.
        const int first = add( { Kind::Split, 0, -1, -1 } );
        Piece result{ first, { { first, false } } };
        while ( more() && text_[at_] != '|' && text_[at_] != ')' ) {
            const auto next = repeated();
            if ( failed_ ) break;
            link( result.second, next.first );
            result.second = next.second;
        }
        return result;
    }
    Piece repeated() {
        auto one = single();
        while ( more() && ( text_[at_] == '*' || text_[at_] == '+' || text_[at_] == '?' ) ) {
            const char32_t sign = text_[at_++];
            const int split = add( { Kind::Split, 0, one.first, -1 } );
            if ( sign == '?' ) one.second.push_back( { split, true } );
            else link( one.second, split ), one.second = { { split, true } };
            if ( sign != '+' ) one.first = split;
            if ( more() && text_[at_] == '?' ) ++at_; // As few as possible: here the same.
        }
        return one;
    }
    Piece single() {
        const char32_t c = text_[at_++];
        const auto state = [&]( Kind kind, char32_t letter = 0 ) {
            const int s = add( { kind, letter, -1, -1 } );
            return Piece{ s, { { s, false } } };
        };
        if ( c == '.' ) return state( Kind::Any );
        if ( c == '^' ) return state( Kind::Begin );
        if ( c == '$' ) return state( Kind::End );
        if ( c == '*' || c == '+' || c == '?' ) return fail();
        if ( c == '(' ) {
            if ( more() && text_[at_] == '?' ) {
                if ( at_ + 1 >= text_.size() || text_[at_ + 1] != ':' ) return fail( true );
                at_ += 2;
            }
            if ( ++depth_ > 50 ) return fail( true );
            const auto inside = choice();
            --depth_;
            if ( !more() || text_[at_] != ')' ) return fail();
            ++at_;
            return inside;
        }
        if ( c == '[' ) {
            Letters set;
            if ( more() && text_[at_] == '^' ) set.turned = true, ++at_;
            for ( bool first = true; ; first = false ) {
                if ( !more() ) return fail();
                char32_t from = text_[at_++];
                if ( from == ']' && !first ) break;
                if ( from == '[' && more() && ( text_[at_] == ':' || text_[at_] == '.' || text_[at_] == '=' ) ) return fail( true );
                if ( from == '\\' ) {
                    if ( !more() ) return fail();
                    from = text_[at_++];
                    if ( known_set( from, set ) ) continue;
                    if ( is_letter( from ) ) return fail( true );
                }
                char32_t to = from;
                if ( at_ + 1 < text_.size() && text_[at_] == '-' && text_[at_ + 1] != ']' ) to = text_[at_ + 1], at_ += 2;
                set.ranges.push_back( { from, to } );
            }
            sets_.push_back( std::move( set ) );
            return state( Kind::Set, char32_t( sets_.size() - 1 ) );
        }
        if ( c == '\\' ) {
            if ( !more() ) return fail();
            const char32_t next = text_[at_++];
            Letters set;
            if ( next == 'D' || next == 'W' || next == 'S' ) set.turned = true;
            if ( known_set( set.turned ? next + 32 : next, set ) ) {
                sets_.push_back( std::move( set ) );
                return state( Kind::Set, char32_t( sets_.size() - 1 ) );
            }
            return is_letter( next ) ? fail( true ) : state( Kind::Letter, next );
        }
        return state( Kind::Letter, c );
    }
    static bool is_letter( char32_t c ) { return ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ); }
    static bool known_set( char32_t c, Letters& set ) {
        if ( c == 'd' || c == 'w' ) set.ranges.push_back( { '0', '9' } );
        if ( c == 'w' ) set.ranges.insert( set.ranges.end(), { { 'a', 'z' }, { 'A', 'Z' }, { '_', '_' } } );
        if ( c == 's' ) set.ranges.insert( set.ranges.end(), { { ' ', ' ' }, { '\t', '\r' } } );
        return c == 'd' || c == 'w' || c == 's';
    }

    std::u32string text_;
    size_t at_ = 0;
    int depth_ = 0;
    bool failed_ = false, good_ = false, unknown_ = false;
    int start_ = -1;
    std::vector<State> states_;
    std::vector<Letters> sets_;
};

} // namespace


bool Rules::load( const std::string& text ) {
    *this = {};
    auto root = std::make_unique<Value>();
    if ( text.size() > MAX_JSON || !Json( text ).read( *root ) || root->kind != Value::Kind::Object ) return false;

    const auto& least = ( *root )["board"]["design_settings"]["rules"];
    take( least, "min_clearance", clearance );
    take( least, "min_track_width", track );
    take( least, "min_via_diameter", via );
    take( least, "min_via_annular_width", ring );
    take( least, "min_through_hole_diameter", hole );
    take( least, "min_copper_edge_clearance", edge );
    take( least, "min_hole_clearance", hole_to_copper );
    take( least, "min_hole_to_hole", hole_to_hole );

    const auto& levels = ( *root )["board"]["design_settings"]["rule_severities"];
    for ( size_t i = 0; i < levels.names.size(); ++i ) {
        const auto& word = levels.items[i].text;
        levels_[levels.names[i]] = word == "ignore" ? Level::Ignore : word == "warning" ? Level::Warning : word == "error" ? Level::Error : Level::Usual;
    }

    const auto& nets = ( *root )["net_settings"];
    for ( const auto& c : nets["classes"].items ) {
        if ( classes_.size() == MAX_PATTERNS ) {
            strange_ = "more than " + std::to_string( MAX_PATTERNS ) + " classes";
            break;
        }
        Named n;
        n.name = c["name"].text;
        n.has_clearance = take( c, "clearance", n.clearance );
        n.has_track = take( c, "track_width", n.track );
        n.has_via = take( c, "via_diameter", n.via );
        n.has_drill = take( c, "via_drill", n.drill );
        n.has_gap = take( c, "diff_pair_gap", n.gap );
        n.priority = c["priority"].kind == Value::Kind::Number ? long( std::clamp( c["priority"].number, -1.0, 2147483647.0 ) ) : long( classes_.size() );
        if ( n.name == "Default" ) classes_.insert( classes_.begin(), n );
        else classes_.push_back( n );
        // KiCad up to 6 keeps the nets with their class.
        for ( const auto& net : c["nets"].items ) assigned_[net.text].push_back( n.name );
    }
    for ( const auto& p : nets["netclass_patterns"].items ) {
        if ( patterns_.size() == MAX_PATTERNS ) {
            strange_ = "more than " + std::to_string( MAX_PATTERNS ) + " patterns";
            break;
        }
        patterns_.push_back( { p["pattern"].text, p["netclass"].text } );
    }
    const auto& assigned = nets["netclass_assignments"];
    for ( size_t i = 0; i < assigned.names.size(); ++i ) {
        if ( assigned.items[i].kind == Value::Kind::Text ) assigned_[assigned.names[i]].push_back( assigned.items[i].text );
        for ( const auto& name : assigned.items[i].items ) assigned_[assigned.names[i]].push_back( name.text );
    }
    from_project = true;
    return true;
}

void Rules::follow( const Board& board ) {
    if ( board.classes.empty() ) return;
    // KiCad then leaves everything of the project but how serious a rule is.
    auto levels = std::move( levels_ );
    *this = {};
    levels_ = std::move( levels );
    const auto set = []( float& to, float value ) { if ( value >= 0 ) to = std::min( value, 1000.0f ); return value >= 0; };
    set( track, board.least_track ), set( via, board.least_via ), set( hole, board.least_drill );
    for ( const auto& c : board.classes ) {
        auto known = std::find_if( classes_.begin(), classes_.end(), [&]( const Named& n ) { return n.name == c.name; } );
        if ( known == classes_.end() ) {
            if ( classes_.size() >= MAX_PATTERNS ) {
                strange_ = "more than " + std::to_string( MAX_PATTERNS ) + " classes";
                break;
            }
            Named n;
            n.name = c.name;
            n.priority = long( classes_.size() );
            known = classes_.insert( c.name == "Default" ? classes_.begin() : classes_.end(), n );
        }
        known->has_clearance = set( known->clearance, c.clearance );
        known->has_track = set( known->track, c.track );
        known->has_via = set( known->via, c.via );
        known->has_drill = set( known->drill, c.drill );
        for ( const auto& net : c.nets ) assigned_[net] = { c.name };
    }
    from_project = true;
}

std::string Rules::partner( const std::string& net ) {
    if ( net.size() < 2 ) return {};
    std::string other = net;
    char& last = other.back();
    if ( last == '+' || last == '-' ) last = last == '+' ? '-' : '+';
    else if ( ( last == 'P' || last == 'N' ) && net[net.size() - 2] == '_' ) last = last == 'P' ? 'N' : 'P';
    else return {};
    return other;
}

Rules::Level Rules::level( const char* rule ) const {
    const auto known = levels_.find( rule );
    return known == levels_.end() ? Level::Usual : known->second;
}

// A net can be in several classes; for each measure the first one that has it counts.
NetClass Rules::of( const std::string& net ) const {
    if ( const auto known = known_.find( net ); known != known_.end() ) return known->second;
    NetClass result;
    if ( !classes_.empty() && classes_[0].name == "Default" ) result = classes_[0];
    std::vector<const Named*> found;
    const auto add = [&]( const std::string& name ) {
        for ( const auto& c : classes_ )
            if ( c.name == name && name != "Default" && std::find( found.begin(), found.end(), &c ) == found.end() ) found.push_back( &c );
    };
    if ( const auto known = assigned_.find( net ); known != assigned_.end() )
        for ( const auto& name : known->second ) add( name );
    const auto own = letters( net );
    for ( const auto& [text, name] : patterns_ ) {
        const auto pattern = letters( text );
        bool strange = pattern.size() > MAX_PATTERN || steps_ > MAX_STEPS;
        if ( !strange && !pattern.empty() ) {
            const Expression expression( pattern );
            if ( plain_match( pattern, own, steps_ ) || expression.matches( own, steps_ ) ) add( name );
            strange = expression.unknown();
            steps_ += pattern.size();
        }
        if ( strange && strange_.empty() ) strange_ = "the pattern " + text.substr( 0, 40 );
    }
    std::stable_sort( found.begin(), found.end(), []( const Named* a, const Named* b ) { return a->priority > b->priority; } );
    for ( const auto* c : found ) {
        result.name = c->name;
        if ( c->has_clearance ) result.clearance = c->clearance;
        if ( c->has_track ) result.track = c->track;
        if ( c->has_via ) result.via = c->via;
        if ( c->has_drill ) result.drill = c->drill;
        if ( c->has_gap ) result.gap = c->gap;
    }
    result.clearance = std::max( result.clearance, clearance );
    result.track = std::max( result.track, track );
    result.via = std::max( result.via, via );
    result.drill = std::max( result.drill, hole );
    result.via = std::max( result.via, result.drill + 2 * ring );
    return known_[net] = result;
}

} // namespace pocketos::koper
