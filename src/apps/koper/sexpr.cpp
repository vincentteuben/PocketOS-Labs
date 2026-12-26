//
//  PocketOS Labs - RIZZISTA - S-expression reader
//

// Includes
#include "sexpr.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#define LETTERS( value ) #value
#define WORDS( value ) LETTERS( value )

namespace pocketos::koper {

namespace {

bool blank( char c ) {
    return c == ' ' || c == '\n' || c == '\t' || c == '\r';
}

} // namespace


bool Node::list() const {
    return tree_ && tree_->records_[index_].list;
}

std::string_view Node::text() const {
    if ( !tree_ ) return {};

    const auto& record = tree_->records_[index_];
    if ( record.list ) return {};
    return std::string_view( tree_->text_ ).substr( record.begin, record.length );
}

float Node::number() const {
    const auto value = text();
    char buffer[40];
    if ( value.empty() || value.size() >= sizeof( buffer ) ) return 0.0f;

    value.copy( buffer, value.size() );
    buffer[value.size()] = 0;
    const double result = std::strtod( buffer, nullptr );

    // No drawing is larger than ten kilometres. This also rejects nan and inf.
    return std::fabs( result ) < 1e7 ? float( result ) : 0.0f;
}

size_t Node::position() const {
    return tree_ ? tree_->records_[index_].begin : 0;
}

size_t Node::end() const {
    return tree_ ? size_t( tree_->records_[index_].begin ) + tree_->records_[index_].length : 0;
}

bool Node::quoted() const {
    return tree_ && tree_->records_[index_].quoted;
}

std::string_view Node::name() const {
    return list() ? first().text() : std::string_view{};
}

Node Node::first() const {
    if ( !tree_ ) return {};

    const auto child = tree_->records_[index_].child;
    return child == Tree::NONE ? Node{} : Node{ tree_, child };
}

Node Node::next() const {
    if ( !tree_ ) return {};

    const auto next = tree_->records_[index_].next;
    return next == Tree::NONE ? Node{} : Node{ tree_, next };
}

Node Node::at( size_t position ) const {
    Node node = first();
    while ( node && position-- ) node = node.next();
    return node;
}

Node Node::find( std::string_view name ) const {
    for ( Node node = first(); node; node = node.next() )
        if ( node.list() && node.name() == name ) return node;

    return {};
}

bool Node::flag( std::string_view name ) const {
    for ( Node node = first(); node; node = node.next() ) {
        if ( !node.list() && !tree_->records_[node.index_].quoted && node.text() == name ) return true;
        if ( node.list() && node.name() == name ) return node.word( 1 ) != "no";
    }

    return false;
}


Node Tree::list_at( size_t position ) const {
    // The records are in the order of the file.
    const auto found = std::lower_bound( records_.begin(), records_.end(), position,
        []( const Record& record, size_t place ) { return record.begin < place; } );
    if ( found == records_.end() || found->begin != position || !found->list ) return {};
    return { this, uint32_t( found - records_.begin() ) };
}

const char* Tree::parse( std::string text ) {
    records_.clear();
    text_ = std::move( text );
    if ( text_.size() > MAX_BYTES ) return "File is larger than " WORDS( KOPER_MAX_MEGABYTES ) " MB";

    // last[d] is the newest child at depth d, to link the next one to.
    uint32_t parent[MAX_DEPTH];
    uint32_t last[MAX_DEPTH + 1];
    size_t depth = 0;
    last[0] = NONE;

    const auto append = [&]( const Record& record ) {
        const auto index = uint32_t( records_.size() );
        records_.push_back( record );

        if ( last[depth] != NONE )
            records_[last[depth]].next = index;
        else if ( depth )
            records_[parent[depth - 1]].child = index;

        last[depth] = index;
        return index;
    };

    size_t position = 0;
    const size_t size = text_.size();

    while ( position < size ) {
        const char c = text_[position];

        if ( blank( c ) ) {
            ++position;
        } else if ( c == '(' ) {
            if ( !depth && !records_.empty() ) return "File has text after the end";
            if ( depth == MAX_DEPTH ) return "File is nested too deeply";

            Record record;
            record.list = true;
            record.begin = uint32_t( position );
            parent[depth] = append( record );
            last[++depth] = NONE;
            ++position;
        } else if ( c == ')' ) {
            if ( !depth ) return "File has an unexpected closing bracket";
            --depth;
            ++position;
            auto& closed = records_[parent[depth]];
            closed.length = uint32_t( position - closed.begin );
        } else if ( !depth ) {
            return "This is not a KiCad file";
        } else if ( c == '"' ) {
            // Resolve escapes in place; the result is never longer.
            Record record;
            record.quoted = true;
            record.begin = uint32_t( ++position );
            size_t out = position;

            while ( position < size && text_[position] != '"' ) {
                char value = text_[position++];

                if ( value == '\\' && position < size ) {
                    value = text_[position++];
                    if ( value == 'n' ) value = '\n';
                    if ( value == 't' ) value = '\t';
                    if ( value == 'r' ) value = '\r';
                }

                text_[out++] = value;
            }

            if ( position >= size ) return "File is cut off inside a text";
            record.length = uint32_t( out - record.begin );
            append( record );
            ++position;
        } else {
            Record record;
            record.begin = uint32_t( position );
            while ( position < size && !blank( text_[position] ) && text_[position] != '(' &&
                text_[position] != ')' )
                ++position;

            record.length = uint32_t( position - record.begin );
            append( record );
        }
    }

    if ( records_.empty() ) return "File is empty";
    if ( depth ) return "File is cut off before the end";
    return nullptr;
}

} // namespace pocketos::koper
