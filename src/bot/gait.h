#pragma once
#include <cmath>

namespace requiem {
struct FirePose {
    unsigned remaining{};
    float phase{};
    bool moving{},started{};
    void shot() {
        if (!remaining) started=false;
        remaining=440;
    }
    bool step(unsigned dt,bool walk,float rate,float end) {
        if (!remaining || dt>=remaining || dt>200 || !std::isfinite(rate) ||
            !std::isfinite(end) || rate<=0 || end<=0) {
            *this={};
            return false;
        }
        // Extend across bursts without restarting the stride on each round.
        if (!started || moving!=walk) {
            started=true;
            moving=walk;
            phase=walk || end<15 ? 0.f : 10.f;
        }
        remaining-=dt;
        phase=std::fmod(phase+rate*dt,end);
        return true;
    }
};

// Host positions arrive in steps. Hold the measured speed between updates.
struct Gait {
    float x{},z{};
    unsigned elapsed{};
    bool initialized{},moving{};
    bool update(float px,float pz,unsigned dt) {
        if (!std::isfinite(px) || !std::isfinite(pz)) {
            *this={};
            return false;
        }
        if (!initialized || dt>200) {
            *this={px,pz,0,true,false};
            return false;
        }
        elapsed+=dt;
        float dx=px-x,dz=pz-z;
        float distance=std::hypot(dx,dz);
        if (distance>=.5f || elapsed>=180) {
            moving=elapsed && distance<12 && distance>elapsed*.01f;
            x=px;
            z=pz;
            elapsed=0;
        }
        return moving;
    }
};
}
