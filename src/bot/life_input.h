#pragma once
#include <cstdint>

namespace requiem {
class LifeInput {
    bool waiting{}, requested{};
    std::uint32_t since{}, pulse{};
public:
    std::uint32_t step(std::uint32_t now,bool dead,bool allowed,bool forward) {
        if (!dead) {
            waiting=requested=false;
            return allowed && forward ? 1u : 0u;
        }
        if (!waiting) {
            waiting=true;
            since=now;
        }
        if (!allowed || now-since<2000) return 0;
        if (requested) return now-pulse<500 ? 0x400 : 0;
        pulse=now;
        requested=true;
        return 0x400;
    }
};
}
