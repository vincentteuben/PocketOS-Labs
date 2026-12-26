//
//  PocketOS Labs - TODO, a bounded node-local maintenance list
//
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace rod {

constexpr unsigned TodoCapacity = 6;
constexpr unsigned TodoTitle = 24;
constexpr unsigned TodoResult = 1 + TodoCapacity * ( 6 + TodoTitle );

enum TodoAction : uint8_t { TodoAdd = 1, TodoList, TodoSet, TodoRemove };
enum TodoState : uint8_t { Pending, Running, Done, Failed };
enum TodoStatus : uint8_t { TodoOk, TodoInvalid, TodoFull, TodoMissing, TodoExhausted };

inline uint32_t todo_get32( const uint8_t* p ) {
    uint32_t v = 0;
    for ( unsigned i = 0; i < 4; ++i ) v |= uint32_t( p[i] ) << ( 8 * i );
    return v;
}

inline void todo_put32( uint8_t* p, uint32_t v ) {
    for ( unsigned i = 0; i < 4; ++i ) p[i] = uint8_t( v >> ( 8 * i ) );
}

inline bool todo_title( const uint8_t* p, unsigned n ) {
    if ( !n || n > TodoTitle ) return false;
    bool visible = false;
    for ( unsigned i = 0; i < n; ++i ) {
        if ( p[i] < 32 || p[i] > 126 ) return false;
        if ( p[i] != ' ' ) visible = true;
    }
    return visible;
}

class Todo {
public:
    unsigned count() const {
        unsigned n = 0;
        for ( const auto& item : items_ ) if ( item.id ) ++n;
        return n;
    }

    unsigned pending() const {
        unsigned n = 0;
        for ( const auto& item : items_ ) if ( item.id && item.state == Pending ) ++n;
        return n;
    }

    // One byte status; ADD returns its ID, LIST returns packed records.
    // Text is data, never a command. No allocation, no hidden scheduler.
    unsigned apply( unsigned action, const uint8_t* data, unsigned n, uint8_t* out ) {
        out[0] = TodoInvalid;
        if ( action == TodoAdd ) {
            if ( !todo_title( data, n ) ) return 1;
            for ( auto& item : items_ ) if ( !item.id ) {
                if ( !next_ ) { out[0] = TodoExhausted; return 1; }
                item = {};
                item.id = next_++;
                item.length = uint8_t( n );
                for ( unsigned i = 0; i < n; ++i ) item.title[i] = data[i];
                out[0] = TodoOk;
                todo_put32( out + 1, item.id );
                return 5;
            }
            out[0] = TodoFull;
            return 1;
        }
        if ( action == TodoList && !n ) {
            unsigned size = 1;
            out[0] = TodoOk;
            for ( const auto& item : items_ ) if ( item.id ) {
                todo_put32( out + size, item.id );
                out[size + 4] = item.state;
                out[size + 5] = item.length;
                for ( unsigned i = 0; i < item.length; ++i ) out[size + 6 + i] = item.title[i];
                size += 6 + item.length;
            }
            return size;
        }
        if ( ( action == TodoSet && n == 5 && data[4] <= Failed ) ||
             ( action == TodoRemove && n == 4 ) ) {
            const uint32_t id = todo_get32( data );
            if ( !id ) return 1;
            for ( auto& item : items_ ) if ( item.id == id ) {
                if ( action == TodoSet ) item.state = data[4];
                else item = {};
                out[0] = TodoOk;
                return 1;
            }
            out[0] = TodoMissing;
        }
        return 1;
    }

private:
    struct Item {
        uint32_t id = 0;
        uint8_t state = Pending, length = 0, title[TodoTitle]{};
    };
    Item items_[TodoCapacity]{};
    uint32_t next_ = 1;
};

} // namespace rod
