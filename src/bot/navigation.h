#pragma once
#include <cmath>
#include <cstdint>

namespace requiem {
struct PointXZ { float x,z; };
struct Steering {
    unsigned mask{};
    float turn{};
    const char* event{};
};

class Roam {
    enum class Mode { start, advance, reverse, sidestep };
    Mode mode=Mode::start;
    PointXZ anchor{};
    std::uint32_t since{};
    unsigned stalls{}, clearWindows{};
public:
    Steering step(std::uint32_t now,PointXZ p) {
        const auto dt=now-since;
        if (mode==Mode::start) {
            mode=Mode::advance;
            since=now;
            anchor=p;
            return {1,0,"advance"};
        }
        if (mode==Mode::reverse) {
            if (dt<400) return {2};
            mode=Mode::sidestep;
            since=now;
            return {stalls%2 ? 16u : 32u,0,"sidestep"};
        }
        if (mode==Mode::sidestep) {
            if (dt<450) return {stalls%2 ? 16u : 32u};
            mode=Mode::advance;
            since=now;
            anchor=p;
            return {1,stalls%3 ? 90.f : 150.f,"redirect"};
        }
        if (dt<800) return {1};
        const float dx=p.x-anchor.x, dz=p.z-anchor.z;
        since=now;
        anchor=p;
        if (dx*dx+dz*dz<4.f) {
            ++stalls;
            clearWindows=0;
            mode=Mode::reverse;
            return {2,0,"blocked"};
        }
        if (++clearWindows==7) {
            clearWindows=0;
            return {1,-45,"explore"};
        }
        return {1,0,"progress"};
    }
};

// Calibration is confined to the first ten seconds of the navigation test.
class NavigationTest {
    Roam roam;
    unsigned phase{};
public:
    Steering step(std::uint32_t now,PointXZ p) {
        if (now>=10000) return roam.step(now,p);
        if (now<1500) return {};
        const unsigned n=(now-1500)/1700;
        constexpr unsigned commands[]={1,2,16,32,1};
        if ((now-1500)%1700>=1000) return {};
        if (phase==n+1) return {commands[n]};
        phase=n+1;
        return {commands[n],n==4 ? 90.f : 0.f,"probe"};
    }
};
}
