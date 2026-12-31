#pragma once
#include <algorithm>
namespace flash {
struct Clock {
    bool active=false;
    int percent=20,tint=12;
    bool realtime=false;
    float resolve(float normal,float held,float menu) {
        realtime=active && held<=0 && menu<=0;
        if (held>0) return held;
        if (menu>0) return menu;
        return active ? float(std::clamp(percent,1,99))*.01f : normal;
    }
    unsigned tintAlpha() const {
        return active ? unsigned((std::clamp(tint,0,35)*255+50)/100) : 0u;
    }
    void off() { active=false; realtime=false; }
};
inline Clock clock;
} // namespace flash
