#pragma once

namespace requiem {
struct GunPoint { float x,y,z; };

// MC part 13. Keep the handle and its seam fixed. Shape the receiver
// and forward rings in hand space, always from the original mesh.
inline GunPoint gunPoint(GunPoint v,unsigned index,unsigned weapon) {
    if (index==1 || index==2 || index==5 || index==8 || index==11 ||
        index==14 || index==18 || index==21) return v;
    const bool front=index>=22;
    float width, height, length;
    switch (weapon) {
    case 1:
        width=.72f; height=.62f; length=.57f;
        break;
    case 2:
        width=front ? .58f : .95f;
        height=front ? .42f : .87f;
        length=v.y>0 ? 1.65f : 1.52f;
        break;
    case 5:
        width=front ? 2.85f : 2.15f;
        height=front ? 1.7f : 1.31f;
        length=v.y>0 ? 2.15f : 1.3f;
        break;
    default: return v;
    }
    return {-.09f+(v.x+.09f)*width,v.y*length,.39f+(v.z-.39f)*height};
}
}
