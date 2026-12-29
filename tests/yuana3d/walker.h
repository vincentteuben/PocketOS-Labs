//
//  PocketOS Labs - YUANA 3D - a player that finds its own way through a level
//
//  It tries moves of eight steps with the real rules and goes on with the most
//  promising one. What it finds is a list of hands that anyone can play again.
//

#pragma once

// Includes
#include "../../src/apps/yuana3d/walk.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <queue>
#include <tuple>
#include <unordered_set>
#include <vector>

struct Walker {
    static constexpr int MOVE = 8;
    std::vector<yuana3d::Hold> hands; // One for each step.

    static void play( yuana3d::Walk& walk, yuana3d::Hold hold ) {
        for ( int i = 0; i < MOVE; ++i ) walk.step( hold ), hold.jump = false;
    }

    // Goes on until `done`, without losing a heart. False when there is no way.
    template <typename Done, typename Far>
    bool reach( yuana3d::Walk& walk, Done done, Far far, size_t most = 60000 ) {
        using namespace yuana3d;
        struct Node { Walk walk; int from, moves; Hold hold; };
        std::vector<Node> nodes{ { walk, -1, 0, {} } };
        std::unordered_set<uint64_t> seen;
        using Entry = std::tuple<double, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
        open.emplace( 0, 0 );
        while ( !open.empty() && nodes.size() < most ) {
            const int number = std::get<1>( open.top() );
            open.pop();
            for ( int way = 0; way < 18; ++way ) {
                constexpr int X[9]{ 0, 100, 71, 0, -71, -100, -71, 0, 71 }, Z[9]{ 0, 0, 71, 100, 71, 0, -71, -100, -71 };
                const Hold hold{ X[way % 9], Z[way % 9], way >= 9 };
                Walk next = nodes[size_t( number )].walk;
                if ( hold.jump && next.in_air() ) continue;
                play( next, hold );
                if ( next.hearts < walk.hearts || next.over ) continue;
                const uint64_t mood = next.slide >= 0 ? 1 : next.liana >= 0 ? 2 : next.ground ? 0 : 3;
                uint64_t key = mood;
                for ( const int part : { next.at.x / 500, next.at.z / 500, next.at.y / 500 + 8, next.vx / 50 + 8, next.vz / 50 + 8, next.rise / 60 + 8 } ) key = key * 97 + uint64_t( part );
                if ( !seen.insert( key ).second ) continue;
                const int moves = nodes[size_t( number )].moves + 1;
                nodes.push_back( { next, number, moves, hold } );
                if ( done( next ) ) {
                    std::vector<Hold> found;
                    for ( int i = int( nodes.size() ) - 1; nodes[size_t( i )].from >= 0; i = nodes[size_t( i )].from ) found.push_back( nodes[size_t( i )].hold );
                    for ( auto one = found.rbegin(); one != found.rend(); ++one )
                        for ( int i = 0; i < MOVE; ++i ) hands.push_back( { one->x, one->z, one->jump && !i } );
                    walk = next;
                    return true;
                }
                open.emplace( moves + 1.6 * far( next ) / ( WALK_SPEED * MOVE ), int( nodes.size() ) - 1 );
            }
        }
        return false;
    }

    // Every mango, the nearest first, and then the lighthouse.
    bool finish( yuana3d::Walk& walk ) {
        using namespace yuana3d;
        const auto distance = []( const Walk& w, const Point& p ) { return std::hypot( double( w.at.x - p.x ), double( w.at.z - p.z ), 2.0 * ( w.at.y - p.y ) ); };
        std::vector<char> given_up( walk.items.size() );
        for ( ;; ) {
            int best = -1;
            for ( size_t i = 0; i < walk.items.size(); ++i )
                if ( walk.items[i].kind == 'm' && !given_up[i] && ( best < 0 || distance( walk, walk.items[i].at ) < distance( walk, walk.items[size_t( best )].at ) ) ) best = int( i );
            if ( best < 0 ) break;
            const Point goal = walk.items[size_t( best )].at;
            if ( reach( walk, [&]( const Walk& w ) { return !w.items[size_t( best )].kind && ( w.ground || w.slide >= 0 ); }, [&]( const Walk& w ) { return distance( w, goal ); } ) ) {
                std::fill( given_up.begin(), given_up.end(), 0 );
                continue;
            }
            // Perhaps from another place.
            given_up[size_t( best )] = 1;
        }
        for ( const Item& item : walk.items )
            if ( item.kind == 'm' ) return std::printf( "No way to the mango at %d,%d\n", item.at.x / CELL, walk.level->rows - 1 - item.at.z / CELL ), false;
        Point tower;
        for ( const Item& item : walk.items ) if ( item.kind == 'F' ) tower = item.at;
        return reach( walk, []( const Walk& w ) { return w.ready; }, [&]( const Walk& w ) { return distance( w, tower ); } );
    }
};
