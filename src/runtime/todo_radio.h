//
//  PocketOS Labs - fixed-size authenticated TODO messages over NEITH
//
#pragma once

#include "todo.h"

namespace rod {

constexpr unsigned TodoFrame = 9 + TodoResult + 8;
constexpr unsigned TodoPeers = 7;

inline uint64_t todo_get64( const uint8_t* p ) {
    uint64_t v = 0;
    for ( unsigned i = 0; i < 8; ++i ) v |= uint64_t( p[i] ) << ( i * 8 );
    return v;
}

inline void todo_put64( uint8_t* p, uint64_t v ) {
    for ( unsigned i = 0; i < 8; ++i ) p[i] = uint8_t( v >> ( i * 8 ) );
}

// SipHash-2-4, 128-bit session key, 64-bit tag. Authentication, not encryption.
inline uint64_t todo_rot( uint64_t v, unsigned n ) { return ( v << n ) | ( v >> ( 64 - n ) ); }

inline uint64_t todo_mac( const uint8_t* key, const uint8_t* bytes, unsigned n ) {
    const uint64_t k0 = todo_get64( key ), k1 = todo_get64( key + 8 );
    uint64_t a = k0 ^ 0x736f6d6570736575ULL, b = k1 ^ 0x646f72616e646f6dULL;
    uint64_t c = k0 ^ 0x6c7967656e657261ULL, d = k1 ^ 0x7465646279746573ULL;
    auto round = [&]() {
        a += b; b = todo_rot( b, 13 ); b ^= a; a = todo_rot( a, 32 );
        c += d; d = todo_rot( d, 16 ); d ^= c;
        a += d; d = todo_rot( d, 21 ); d ^= a;
        c += b; b = todo_rot( b, 17 ); b ^= c; c = todo_rot( c, 32 );
    };
    unsigned i = 0;
    for ( ; n - i >= 8; i += 8 ) {
        const auto m = todo_get64( bytes + i );
        d ^= m; round(); round(); a ^= m;
    }
    uint64_t last = uint64_t( n & 255 ) << 56;
    for ( unsigned j = 0; i + j < n; ++j ) last |= uint64_t( bytes[i + j] ) << ( j * 8 );
    d ^= last; round(); round(); a ^= last; c ^= 255;
    round(); round(); round(); round();
    return a ^ b ^ c ^ d;
}

class TodoRadio {
public:
    // Only the trusted host may provision a fresh directional boot-session key.
    // No network command can install or replace a peer.
    bool pair( uint64_t peer, const uint8_t* key, bool controller ) {
        if ( !peer || peer == UINT64_MAX || find( peer ) ) return false;
        uint8_t nonzero = 0;
        for ( unsigned i = 0; i < 16; ++i ) nonzero |= key[i];
        if ( !nonzero ) return false;
        for ( auto& p : peers_ ) if ( !p.address ) {
            p.address = peer; p.controller = controller;
            for ( unsigned i = 0; i < 16; ++i ) p.key[i] = key[i];
            return true;
        }
        return false;
    }

    bool active() const {
        for ( const auto& p : peers_ ) if ( p.address ) return true;
        return false;
    }

    static bool reserved( const uint8_t* data, unsigned n ) {
        return n >= 4 && data[0] == 'T' && data[1] == 'O' && data[2] == 'D' && data[3] == '1';
    }

    template<class Send>
    bool request( uint64_t local, uint64_t peer, unsigned action, const uint8_t* data, unsigned n, Send send ) {
        if ( reply_size_ ) return false;
        for ( const auto& peer_state : peers_ ) if ( peer_state.waiting ) return false;
        auto* p = find( peer );
        if ( !p || !p->controller || action < TodoAdd || action > TodoRemove || n > TodoTitle ||
             p->sequence == UINT32_MAX ) return false;
        const uint32_t seq = ++p->sequence;
        uint8_t frame[TodoFrame]{};
        const unsigned size = encode( frame, *p, local, peer, uint8_t( action ), seq, data, n );
        if ( !send( peer, frame, size ) ) return false;
        p->waiting = seq; p->action = uint8_t( action );
        return true;
    }

    template<class Send>
    bool receive( Todo& todo, uint64_t local, uint64_t source, uint64_t destination,
                  const uint8_t* data, unsigned n, Send send ) {
        if ( !reserved( data, n ) || n < 17 || n > TodoFrame || destination != local ) return false;
        auto* p = find( source );
        if ( !p ) return false;
        const uint64_t tag = mac( *p, source, local, data, n - 8 );
        uint8_t difference = 0;
        for ( unsigned i = 0; i < 8; ++i ) difference |= uint8_t( tag >> ( i * 8 ) ) ^ data[n - 8 + i];
        if ( difference ) return false;
        const unsigned action = data[4], length = n - 17;
        const uint32_t seq = todo_get32( data + 5 );
        if ( p->controller ) {
            if ( !p->waiting || seq != p->waiting || action != ( p->action | 128u ) || !length ) return false;
            p->waiting = 0;
            reply_source_ = source; reply_action_ = p->action; reply_size_ = length;
            for ( unsigned i = 0; i < length; ++i ) reply_[i] = data[9 + i];
            return true;
        }
        if ( action < TodoAdd || action > TodoRemove || seq <= p->sequence ) return false;
        p->sequence = seq;
        uint8_t result[TodoResult]{}, frame[TodoFrame]{};
        const unsigned size = todo.apply( action, data + 9, length, result );
        const unsigned frame_size = encode( frame, *p, local, source, uint8_t( action | 128u ), seq, result, size );
        // A failed send is not a failed mutation. Caller can inspect with LIST.
        send( source, frame, frame_size );
        return true;
    }

    void cancel() {
        for ( auto& p : peers_ ) p.waiting = 0;
        reply_size_ = 0;
    }

    // Each received reply contains peer EUID, action, then the TODO result.
    unsigned reply( uint8_t* out ) {
        if ( !reply_size_ ) return 0;
        todo_put64( out, reply_source_ ); out[8] = reply_action_;
        for ( unsigned i = 0; i < reply_size_; ++i ) out[9 + i] = reply_[i];
        const unsigned n = 9 + reply_size_;
        reply_size_ = 0;
        return n;
    }

private:
    struct Peer {
        uint64_t address = 0;
        uint32_t sequence = 0, waiting = 0;
        uint8_t key[16]{}, action = 0;
        bool controller = false;
    };
    Peer peers_[TodoPeers]{};
    uint64_t reply_source_ = 0;
    uint8_t reply_[TodoResult]{}, reply_action_ = 0;
    unsigned reply_size_ = 0;

    Peer* find( uint64_t address ) {
        if ( address ) for ( auto& p : peers_ ) if ( p.address == address ) return &p;
        return nullptr;
    }

    static uint64_t mac( const Peer& p, uint64_t from, uint64_t to, const uint8_t* data, unsigned n ) {
        uint8_t bytes[16 + TodoFrame]{};
        todo_put64( bytes, from ); todo_put64( bytes + 8, to );
        for ( unsigned i = 0; i < n; ++i ) bytes[16 + i] = data[i];
        return todo_mac( p.key, bytes, 16 + n );
    }

    static unsigned encode( uint8_t* out, const Peer& p, uint64_t from, uint64_t to, uint8_t action,
                            uint32_t seq, const uint8_t* data, unsigned n ) {
        out[0] = 'T'; out[1] = 'O'; out[2] = 'D'; out[3] = '1';
        out[4] = action; todo_put32( out + 5, seq );
        for ( unsigned i = 0; i < n; ++i ) out[9 + i] = data[i];
        todo_put64( out + 9 + n, mac( p, from, to, out, 9 + n ) );
        return 17 + n;
    }
};

} // namespace rod
