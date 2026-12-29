//
//  PocketOS Labs - HELLYARD - the computer as opponent
//
//  Rules C of doc/HELLYARD-CONTRACT.md. It gives hands like a player does. It only
//  uses what a player in its place could see or hear, and what lies in the arena.
//

#pragma once

// Includes
#include "rules.h"
#include <vector>

namespace hellyard {

// Everywhere one can stand, a metre apart, and how to get from one place to the next.
class Ways {
public:
    struct Place { Spot at; std::vector<int> next; bool pad = false; };
    explicit Ways( const Arena& arena );

    const std::vector<Place>& places() const { return places_; }
    int nearest( Spot at ) const;
    // For every place the number of steps to `goal`, or -1.
    std::vector<int> toward( int goal ) const;

private:
    std::vector<Place> places_;
    std::vector<std::vector<int>> back_;
};

struct Skill {
    int notices; // Steps before it does something with what it sees.
    int turns;   // How far it can turn in a step.
    int misses;  // How far it aims beside, at most.
    int rests;   // Of 100 moments, how many it does not shoot.
    int pace;    // How fast it steps aside in a fight, of 100.
    int hops;    // How often it jumps in a fight, of 1000 steps.
};
constexpr Skill SKILLS[3]{ { 60, 300, 4600, 65, 35, 0 }, { 24, 850, 1300, 25, 70, 3 }, { 8, 2200, 260, 0, 100, 10 } }; // Rustig, gewoon, pittig.

class Rival {
public:
    void start( const Arena& arena, const Ways& ways, int me, Skill skill, uint32_t seed );
    Hands think( const Fight& fight );
    bool sees() const { return seen_ > 0; }

private:
    int roll( int most );
    void choose( const Fight& fight );
    bool visible( const Fight& fight ) const;

    const Arena* arena_ = nullptr;
    const Ways* ways_ = nullptr;
    int me_ = 1;
    Skill skill_{};
    uint32_t chance_ = 1;
    Hands hands_;
    int seen_ = 0, since_ = 999, goal_ = -1, goal_steps_ = 0, dodge_ = 1, dodge_steps_ = 0, off_yaw_ = 0, off_pitch_ = 0, stuck_ = 0, rests_ = 0, lost_ = 0;
    uint16_t lost_way_ = 0;
    Spot last_{}, before_{}; // Where it saw the other one, and where it was itself.
    std::vector<int> far_;
    uint32_t taken_[MOST_STORES]{};
};

} // namespace hellyard
