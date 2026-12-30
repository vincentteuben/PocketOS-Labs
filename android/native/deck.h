#pragma once

// Android device Touch Deck, using the existing Gamepad contract bit layout.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace labs_android {

struct Pad {
    uint32_t buttons = 0;
    int lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0;
};
constexpr int Limit = 32767;
constexpr uint32_t A = 1, B = 2, X = 4, Y = 8, L1 = 256, Down = 32, R1 = 512, Start = 1024;
enum class Profile { None, Casibari, Gravitom, Yuana, Classic, Fenix, Kart };
inline Profile profile(const char* app) {
    if (!std::strcmp(app, "CASIBARI")) return Profile::Casibari;
    if (!std::strcmp(app, "GRAVITOM")) return Profile::Gravitom;
    if (!std::strcmp(app, "YUANA")) return Profile::Yuana;
    if (!std::strcmp(app, "DOOM") || !std::strcmp(app, "WOLF3D")) return Profile::Classic;
    if (!std::strcmp(app, "NEVERBALL")) return Profile::Fenix;
    if (!std::strcmp(app, "STK")) return Profile::Kart;
    return Profile::None;
}
struct Button {
    int x, y, w, h;
    const char* label;
    Pad pad;
    bool contains(int px, int py) const {
        return px >= x && px < x+w && py >= y && py < y+h;
    }
};
constexpr Button Move[] = {
    {88, 510, 68, 68, "^", {0,0,Limit}},
    {16, 582, 68, 68, "<", {0,-Limit}},
    {88, 582, 68, 68, "V", {0,0,-Limit}},
    {160,582, 68, 68, ">", {0,Limit}}
};
constexpr Button ClassicMove[] = {
    {88,510,68,68,"^",{0,0,Limit}}, {16,582,68,68,"<",{0,0,0,-Limit}},
    {88,582,68,68,"V",{0,0,-Limit}}, {160,582,68,68,">",{0,0,0,Limit}}
};
constexpr Button Classic[] = {
    {1000,510,124,68,"FIRE",{R1}}, {1128,510,136,68,"USE",{X}},
    {1000,582,124,68,"MENU",{Start}}, {1128,582,136,68,"OK",{A}}
};
constexpr Button Fenix[] = {
    {1000,510,124,68,"CAM<",{L1}}, {1128,510,136,68,"CAM>",{R1}},
    {1000,582,124,68,"MENU",{Start}}, {1128,582,136,68,"OK",{A}}
};
constexpr Button Kart[] = {
    {1000,510,124,68,"NITRO",{L1}}, {1128,510,136,68,"FIRE",{R1}},
    {1000,582,124,68,"MENU",{Start}}, {1128,582,136,68,"OK",{A}}
};
inline uint16_t kart_extra(const Pad& p) {
    return uint16_t((bool(p.buttons&L1)<<8)|(bool(p.buttons&Y)<<9)|
        (bool(p.buttons&X)<<10)|(bool(p.buttons&R1)<<11));
}
inline uint32_t guest_pointer(int x,int y,int w,int h,bool down) {
    // Match the exact ALL IN ONE letterboxing transform.
    if(w<1||h<1)return 0;
    int dw=std::min(1280,720*w/h),dh=std::min(720,1280*h/w);
    if(dw<1||dh<1)return 0;
    x=std::clamp(x-(1280-dw)/2,0,dw-1)*1280/dw;
    y=std::clamp(y-(720-dh)/2,0,dh-1)*720/dh;
    return uint32_t(x)|(uint32_t(y)<<11)|(down?1u<<22:0);
}
constexpr Button Casibari[] = {
    {1000,510,124,68,"BITE",{X}}, {1128,510,136,68,"OK",{A}},
    {1000,582,124,68,"RETRY",{Y}}, {1128,582,136,68,"MAP",{B}}
};
constexpr Button Gravitom[] = {
    {1000,510,128,68,"-",{0,0,0,0,-Limit}}, {1132,510,132,68,"+",{0,0,0,0,Limit}},
    {1080,582,184,68,"NEXT",{A}}
};
constexpr Button Yuana[] = {
    {1000,510,128,68,"JUMP",{A}}, {1132,510,132,68,"X",{X}},
    {1080,582,184,68,"MENU",{Start}}
};
inline const Button* button(Profile p, int i) {
    if (p == Profile::None || i < 0 || i > 7) return nullptr;
    if (i < 4) return p==Profile::Classic ? &ClassicMove[i] : &Move[i];
    i -= 4;
    if (p == Profile::Casibari) return &Casibari[i];
    if (p == Profile::Classic) return &Classic[i];
    if (p == Profile::Fenix) return &Fenix[i];
    if (p == Profile::Kart) return &Kart[i];
    if (i >= 3) return nullptr;
    return p == Profile::Gravitom ? &Gravitom[i] : &Yuana[i];
}
inline int hit(Profile p, int x, int y) {
    for (int i=0; i<8; ++i) {
        const auto* b = button(p,i);
        if (b && b->contains(x,y)) return i;
    }
    return -1;
}
inline Pad merge(Pad a, Pad b) {
    auto add = [](int l,int r) { return std::clamp(l+r,-Limit,Limit); };
    return {a.buttons|b.buttons,add(a.lx,b.lx),add(a.ly,b.ly),
            add(a.rx,b.rx),add(a.ry,b.ry),std::max(a.lt,b.lt),std::max(a.rt,b.rt)};
}
class Deck {
    struct Contact { int id=-1, key=-1; uint64_t since=0, until=0; };
    std::array<Contact,16> contacts{};
public:
    bool down(int id,int key,uint64_t now) {
        if (key<0 || key>=8) return false;
        held(now);
        for (auto& c:contacts) if (c.id==id) {
            c={id,key,now,UINT64_MAX}; return true;
        }
        for (auto& c:contacts) if (c.id<0) {
            c={id,key,now,UINT64_MAX}; return true;
        }
        return false;
    }
    bool owns(int id) const {
        for (const auto& c:contacts) if (c.id==id) return true;
        return false;
    }
    bool up(int id,uint64_t now) {
        for (auto& c:contacts) if (c.id==id) {
            c.until=std::max(now,c.since+85);
            return true;
        }
        return false;
    }
    void clear() { contacts={}; }
    uint32_t held(uint64_t now) {
        uint32_t mask=0;
        for (auto& c:contacts) {
            if (c.id>=0 && now>=c.until) c={};
            if (c.id>=0) mask|=1u<<c.key;
        }
        return mask;
    }
    Pad sample(Profile p,uint64_t now,Pad hardware={}) {
        const auto bits=held(now);
        Pad virtual_pad{};
        for (int i=0;i<8;++i) if (bits&(1u<<i)) {
            const auto* b=button(p,i);
            if (!b) continue;
            Pad v=b->pad;
            if (p==Profile::Yuana && i==2) v={Down};
            virtual_pad=merge(virtual_pad,v);
        }
        return merge(virtual_pad,hardware);
    }
};
}
