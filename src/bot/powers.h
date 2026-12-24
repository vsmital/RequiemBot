#pragma once
#include <algorithm>
#include <cmath>

namespace requiem {
enum class Power { none, exorcist, brimstone, healing };
struct Powers {
    unsigned retry{}, offense{}, heal{};
    Power choose(unsigned now,unsigned hp,unsigned maximum,unsigned essence,
                 unsigned attackMask,unsigned defenseMask,int pushCost,
                 bool aimed,float range) const {
        if (!hp || now<retry) return Power::none;
        if ((defenseMask&1) && hp<=55 && hp<maximum && now>=heal && essence>=60)
            return Power::healing;
        if (!aimed || now<offense || !std::isfinite(range)) return Power::none;
        if ((attackMask&4) && range>=42 && range<=135 && essence>=60)
            return Power::brimstone;
        if ((attackMask&1) && range>=3 && range<42 && pushCost>0 &&
            essence>=unsigned(pushCost)+20) return Power::exorcist;
        return Power::none;
    }
    void spent(unsigned now,Power power) {
        retry=now+1200;
        if (power==Power::healing) heal=now+12000;
        else offense=now+(power==Power::brimstone ? 5500 : 4000);
    }
};
}
