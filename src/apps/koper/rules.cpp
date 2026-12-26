//
//  PocketOS Labs - RIZZISTA - rules for a board
//

// Includes
#include "rules.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace pocketos::koper {

namespace {

constexpr size_t MAX_JSON = 8u * 1024u * 1024u;
constexpr int MAX_DEPTH = 40;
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

// A pattern of KiCad: * is anything, ? is one letter.
bool matches( const std::string& pattern, const std::string& name ) {
    size_t p = 0, n = 0, star = pattern.npos, from = 0;
    while ( n < name.size() ) {
        if ( p < pattern.size() && pattern[p] == '*' ) star = p++, from = n;
        else if ( p < pattern.size() && ( pattern[p] == '?' || pattern[p] == name[n] ) ) ++p, ++n;
        else if ( star != pattern.npos ) p = star + 1, n = ++from;
        else return false;
    }
    while ( p < pattern.size() && pattern[p] == '*' ) ++p;
    return p == pattern.size();
}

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
    for ( const auto& p : nets["netclass_patterns"].items ) patterns_.push_back( { p["pattern"].text, p["netclass"].text } );
    const auto& assigned = nets["netclass_assignments"];
    for ( size_t i = 0; i < assigned.names.size(); ++i ) {
        if ( assigned.items[i].kind == Value::Kind::Text ) assigned_[assigned.names[i]].push_back( assigned.items[i].text );
        for ( const auto& name : assigned.items[i].items ) assigned_[assigned.names[i]].push_back( name.text );
    }
    from_project = true;
    return true;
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
    NetClass result;
    if ( !classes_.empty() && classes_[0].name == "Default" ) result = classes_[0];
    std::vector<const Named*> found;
    const auto add = [&]( const std::string& name ) {
        for ( const auto& c : classes_ )
            if ( c.name == name && name != "Default" && std::find( found.begin(), found.end(), &c ) == found.end() ) found.push_back( &c );
    };
    if ( const auto known = assigned_.find( net ); known != assigned_.end() )
        for ( const auto& name : known->second ) add( name );
    for ( const auto& [pattern, name] : patterns_ )
        if ( matches( pattern, net ) ) add( name );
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
    return result;
}

} // namespace pocketos::koper
