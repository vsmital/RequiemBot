#pragma once
#include "navigation.h"
#include <array>
#include <algorithm>
#include <vector>

namespace requiem {
struct Location {
    float x,y,z;
    float range(Location b) const { return std::hypot(x-b.x,z-b.z); }
    bool nearFloor(Location b) const { return std::abs(y-b.y)<8; }
};
struct Item {
    unsigned id,type;
    Location p;
    bool available;
    bool contested{};
};
struct PickupRoute {
    // Keep an ordered trail for local backtracking.
    struct Node { Location p; unsigned room; };
    std::array<Node,256> nodes{};
    unsigned count{},goal{},kind{},collected{};
    Location target{},waypoint{};
    float best{};
    unsigned lastGain{},avoidUntil{},failures{},skip{},skipUntil{},lastHp{};
    bool detour{};
    Roam scout;

    void observe(Location p,unsigned room) {
        if (count && room==nodes[count-1].room && p.nearFloor(nodes[count-1].p)
            && p.range(nodes[count-1].p)<6) return;
        if (count==nodes.size()) {
            std::move(nodes.begin()+1,nodes.end(),nodes.begin());
            --count;
        }
        nodes[count++]={p,room};
    }
    Steering step(unsigned now,Location p,float yaw,unsigned hp,unsigned room,
                  const std::vector<Item>& items) {
        observe(p,room);
        const unsigned prior=lastHp;
        lastHp=hp;
        auto seek=[&](Location q,const char* event) {
            float heading=std::atan2(q.x-p.x,q.z-p.z)*57.2957795f;
            float turn=std::remainder(heading-yaw,360.f);
            return Steering{1,std::abs(turn)>1 ? turn : 0.f,event};
        };
        const Item* chosen=nullptr;
        for (const auto& item:items) {
            if (goal && item.id==goal) {
                if (!item.available && hp==prior+(kind==11 ? 40u : 10u) &&
                    p.range(target)<8 && p.nearFloor(target)) {
                    ++collected;
                    goal=0;
                    detour=false;
                    return {0,0,"collected"};
                }
                if (item.available && item.p.nearFloor(p)) chosen=&item;
            }
        }
        if (goal && !chosen) {
            goal=0;
            detour=false;
            return {0,0,"lost"};
        }
        if (hp>=170) { goal=0; detour=false; return {0}; }
        if (!goal) {
            for (const auto& item:items) {
                if (!item.available || !p.nearFloor(item.p) ||
                    (item.id==skip && now<skipUntil)) continue;
                if (!chosen || p.range(item.p)<p.range(chosen->p)) chosen=&item;
            }
            if (!chosen) return scout.step(now,{p.x,p.z});
            goal=chosen->id;
            kind=chosen->type;
            target=chosen->p;
            best=p.range(target);
            lastGain=now;
            failures=0;
            scout={};
            return seek(target,"goal");
        }
        if (detour) {
            if (now<avoidUntil && p.range(waypoint)>3) return seek(waypoint,nullptr);
            detour=false;
            lastGain=now;
            best=p.range(target);
            return seek(target,"resume");
        }
        float d=p.range(target);
        if (d<best-1) { best=d; lastGain=now; }
        if (now-lastGain>=850) {
            if (++failures>4) {
                skip=goal;
                skipUntil=now+8000;
                goal=0;
                return {0,0,"defer"};
            }
            // Try alternating lateral approaches, then backtrack to a visited point.
            float scale=(failures%2 ? 1.f : -1.f)*16.f/(std::max)(d,1.f);
            waypoint={p.x+(target.z-p.z)*scale,p.y,p.z-(target.x-p.x)*scale};
            if (failures==3)
                for (unsigned i=count;i>0;--i) {
                    auto n=nodes[i-1];
                    if (n.room==room && p.nearFloor(n.p) && p.range(n.p)>9 && p.range(n.p)<26) {
                        waypoint=n.p;
                        break;
                    }
                }
            detour=true;
            avoidUntil=now+950;
            return seek(waypoint,"detour");
        }
        return seek(target,nullptr);
    }
};
}
