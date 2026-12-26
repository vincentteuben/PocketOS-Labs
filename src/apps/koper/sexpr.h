//
//  ####  ### ##### ##### ###  #### #####  ###
//  #   #  #     #     #   #  #       #   #   #
//  ####   #    #     #    #   ###    #   #####
//  #  #   #   #     #     #      #   #   #   #
//  #   # ### ##### ##### ### ####    #   #   #
//
//  PocketOS Labs - RIZZISTA - S-expression reader
//
//  Reads the text format shared by all KiCad 6+ files into one flat array.
//  Nodes refer to the text itself, so a file costs its own size plus 24 bytes
//  for each node. Written from the public format description only.
//

#pragma once

// Includes
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The largest file. A device with less memory than a computer sets a lower number.
#ifndef KOPER_MAX_MEGABYTES
#define KOPER_MAX_MEGABYTES 16
#endif

namespace pocketos::koper {

class Tree;

// A light reference to one node. A missing node is valid to ask questions:
// it has no text, no children and the number zero.
class Node {
public:
    Node() = default;
    Node( const Tree* tree, uint32_t index ) : tree_( tree ), index_( index ) {}

    explicit operator bool() const { return tree_ != nullptr; }

    bool list() const;
    std::string_view text() const;
    float number() const;

    // Where the text starts in the file, and whether it stands in quotes. The
    // start is behind the opening quote.
    size_t position() const;
    bool quoted() const;

    // Behind the last letter: the closing bracket of a list. Not for a text in
    // quotes, which can be longer in the file than here.
    size_t end() const;

    // First word of a list, such as "wire".
    std::string_view name() const;

    Node first() const;
    Node next() const;

    // Child by position: 0 is the name, 1 the first value.
    Node at( size_t position ) const;

    // First child list with this name.
    Node find( std::string_view name ) const;

    // Shorthand for values: (at 10 20 90) has values 1, 2 and 3.
    std::string_view word( size_t position ) const { return at( position ).text(); }
    float value( size_t position ) const { return at( position ).number(); }

    // True for (hide yes), (hide) and a bare hide. A quoted "hide" is content.
    bool flag( std::string_view name ) const;

private:
    const Tree* tree_ = nullptr;
    uint32_t index_ = 0;
};


class Tree {
public:
    static constexpr size_t MAX_BYTES = size_t( KOPER_MAX_MEGABYTES ) * 1024u * 1024u;
    static constexpr size_t MAX_DEPTH = 128;

    // Takes ownership of the text. Returns null, or a readable reason.
    const char* parse( std::string text );

    Node root() const { return records_.empty() ? Node{} : Node{ this, 0 }; }

    // The list whose bracket stands at (position) in the file, or a missing node.
    Node list_at( size_t position ) const;
    size_t size() const { return records_.size(); }
    size_t memory() const { return text_.capacity() + records_.capacity() * sizeof( Record ); }

private:
    friend class Node;

    static constexpr uint32_t NONE = 0xffffffffu;

    struct Record {
        uint32_t begin = 0;
        uint32_t length = 0;
        uint32_t child = NONE;
        uint32_t next = NONE;
        bool list = false;
        bool quoted = false;
    };

    std::string text_;
    std::vector<Record> records_;
};

} // namespace pocketos::koper
