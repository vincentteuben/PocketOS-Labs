#pragma once
#include "guest_channel.h"
#include <chrono>
#include <thread>
#include <cstdlib>

namespace labs_android {
class GuestWorker {
    using Clock=std::chrono::steady_clock;
    Clock::time_point epoch=Clock::now();
    uint64_t elapsed=0;
    bool active=false;
    static uint64_t milliseconds(Clock::duration d) {
        return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(d).count());
    }
public:
    GuestChannel channel;
    uint32_t ticks() const {return uint32_t(elapsed+(active?milliseconds(Clock::now()-epoch):0));}
    uint16_t wait_active() {
        for(;;){
            uint32_t cmd=channel.command();
            if(cmd&GuestStop)std::exit(0);
            if(cmd&GuestActive){
                if(!active){epoch=Clock::now();active=true;}
                return uint16_t(cmd);
            }
            if(active){elapsed+=milliseconds(Clock::now()-epoch);active=false;}
            std::this_thread::sleep_for(std::chrono::milliseconds(12));
        }
    }
};
}
