//
//  PocketOS Labs - TODO FAST, no compiler/network dependencies beyond C++17
//
#include "../src/runtime/todo_radio.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace rod;

int main() {
    Todo a, b;
    uint8_t out[TodoResult]{}, arg[5]{};
    const uint8_t name[] = "Update firmware";
    const uint8_t max_title[] = "123456789012345678901234";
    assert( a.apply( TodoList, nullptr, 0, out ) == 1 && out[0] == TodoOk );
    assert( a.apply( TodoAdd, name, sizeof( name ) - 1, out ) == 5 && todo_get32( out + 1 ) == 1 );
    assert( a.count() == 1 && a.pending() == 1 && b.count() == 0 );
    todo_put32( arg, 1 ); arg[4] = Running;
    assert( a.apply( TodoSet, arg, 5, out ) == 1 && out[0] == TodoOk && a.pending() == 0 );
    arg[4] = Failed;
    assert( a.apply( TodoSet, arg, 5, out ) == 1 && out[0] == TodoOk );
    arg[4] = Done;
    assert( a.apply( TodoSet, arg, 5, out ) == 1 && out[0] == TodoOk );
    assert( a.apply( TodoList, nullptr, 0, out ) == 1 + 6 + sizeof( name ) - 1 && out[5] == Done );
    arg[4] = 4;
    assert( a.apply( TodoSet, arg, 5, out ) == 1 && out[0] == TodoInvalid );
    assert( a.apply( TodoRemove, arg, 4, out ) == 1 && out[0] == TodoOk );
    assert( a.apply( TodoRemove, arg, 4, out ) == 1 && out[0] == TodoMissing );
    for ( unsigned i = 0; i < TodoCapacity; ++i ) {
        assert( a.apply( TodoAdd, max_title, TodoTitle, out ) == 5 && todo_get32( out + 1 ) == i + 2 );
    }
    assert( a.apply( TodoAdd, name, sizeof( name ) - 1, out ) == 1 && out[0] == TodoFull );
    assert( a.apply( TodoList, nullptr, 0, out ) == TodoResult );
    assert( a.pending() == TodoCapacity );
    assert( b.apply( TodoAdd, reinterpret_cast<const uint8_t*>( " " ), 1, out ) == 1 && out[0] == TodoInvalid );
    assert( b.apply( TodoAdd, reinterpret_cast<const uint8_t*>( "x\n" ), 2, out ) == 1 && out[0] == TodoInvalid );
    assert( b.apply( TodoAdd, max_title, TodoTitle + 1, out ) == 1 && out[0] == TodoInvalid );

    // Published SipHash-2-4 reference vectors, key 00..0f, message 00..N-1.
    uint8_t key[16]{}, msg[64]{}, other_key[16]{};
    for ( unsigned i = 0; i < 16; ++i ) { key[i] = uint8_t( i ); other_key[i] = uint8_t( i + 1 ); }
    for ( unsigned i = 0; i < 64; ++i ) msg[i] = uint8_t( i );
    assert( todo_mac( key, msg, 0 ) == 0x726fdb47dd0e0e31ULL );
    assert( todo_mac( key, msg, 15 ) == 0xa129ca6149be45e5ULL );
    assert( todo_mac( key, msg, 63 ) == 0x958a324ceb064572ULL );

    TodoRadio controller, target, intruder;
    Todo remote;
    constexpr uint64_t A = 0xfedcba9876543210ULL, B = 2, C = 3;
    assert( controller.pair( B, key, true ) && target.pair( A, key, false ) );
    assert( intruder.pair( B, other_key, true ) && !controller.pair( B, key, true ) );
    uint8_t request[TodoFrame]{}, reply[TodoFrame]{}, bad[TodoFrame]{}, result[9 + TodoResult]{};
    unsigned rn = 0, sn = 0;
    auto tx = [&]( uint64_t peer, const uint8_t* bytes, unsigned n ) {
        assert( peer == B && n <= TodoFrame ); memcpy( request, bytes, n ); rn = n; return true;
    };
    auto rx = [&]( uint64_t peer, const uint8_t* bytes, unsigned n ) {
        assert( peer == A && n <= TodoFrame ); memcpy( reply, bytes, n ); sn = n; return true;
    };
    assert( controller.request( A, B, TodoAdd, name, sizeof( name ) - 1, tx ) );
    memcpy( bad, request, rn ); bad[9] ^= 1;
    assert( !target.receive( remote, B, A, B, bad, rn, rx ) && !remote.count() );
    assert( !target.receive( remote, B, C, B, request, rn, rx ) && !remote.count() );
    assert( !target.receive( remote, B, A, UINT64_MAX, request, rn, rx ) && !remote.count() );
    assert( target.receive( remote, B, A, B, request, rn, rx ) && remote.count() == 1 );
    assert( !target.receive( remote, B, A, B, request, rn, rx ) && remote.count() == 1 );
    assert( !controller.request( A, B, TodoList, nullptr, 0, tx ) );
    memcpy( bad, reply, sn ); bad[sn-1] ^= 1;
    assert( !controller.receive( a, A, B, A, bad, sn, tx ) );
    assert( controller.receive( a, A, B, A, reply, sn, tx ) );
    assert( !controller.receive( a, A, B, A, reply, sn, tx ) );
    assert( controller.reply( result ) == 14 && todo_get64( result ) == B &&
        result[8] == TodoAdd && result[9] == TodoOk && todo_get32( result + 10 ) == 1 );
    assert( !controller.reply( result ) );
    assert( intruder.request( A, B, TodoRemove, arg, 4, tx ) );
    assert( !target.receive( remote, B, A, B, request, rn, rx ) && remote.count() == 1 );
    // An authorized target cannot issue reverse-direction administrative commands.
    assert( !target.request( B, A, TodoList, nullptr, 0, rx ) );

    for ( unsigned i = 1; i < TodoCapacity; ++i ) remote.apply( TodoAdd, max_title, TodoTitle, out );
    assert( controller.request( A, B, TodoList, nullptr, 0, tx ) );
    assert( target.receive( remote, B, A, B, request, rn, rx ) );
    assert( controller.receive( a, A, B, A, reply, sn, tx ) );
    assert( controller.reply( result ) == 9 + TodoResult - ( TodoTitle - sizeof( name ) + 1 ) );
    assert( controller.request( A, B, TodoList, nullptr, 0, tx ) );
    assert( target.receive( remote, B, A, B, request, rn, rx ) );
    controller.cancel();
    assert( !controller.receive( a, A, B, A, reply, sn, tx ) );
    assert( controller.request( A, B, TodoList, nullptr, 0, tx ) );
    TodoRadio fresh; Todo new_boot;
    assert( !fresh.receive( new_boot, B, A, B, request, rn, rx ) );
    assert( fresh.pair( A, other_key, false ) );
    assert( !fresh.receive( new_boot, B, A, B, request, rn, rx ) && !new_boot.count() );
    printf( "PASS TODO capacity=%u, title=%u, max response=%u, store=%zu bytes, session auth=%zu bytes\n",
            TodoCapacity, TodoTitle, TodoFrame, sizeof( Todo ), sizeof( TodoRadio ) );
}
