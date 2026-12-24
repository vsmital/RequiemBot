#pragma once
#include "gear.h"

namespace requiem {
// A native DM1 start can be shared by multiple players. Retry only on entry.
inline bool spawnConflict(Location a,Location b) {
    return a.range(b)<12 && std::abs(a.y-b.y)<10;
}
template<class Occupied,class Reroll>
unsigned separateSpawn(Occupied occupied,Reroll reroll) {
    unsigned tries=0;
    while (tries<16 && occupied()) {
        reroll();
        ++tries;
    }
    return tries;
}

// Keep the visible opponent until a challenger is appreciably closer.
inline float targetRank(float distance,bool incumbent) {
    return std::isfinite(distance) && distance>0 ? (incumbent ? 1.25f : 1.f)/distance : 0.f;
}
struct Aim {
    Location eye,center;
    float distance,yaw,pitch;
    bool valid;
};
inline Aim aimAt(Location p,Location q) {
    p.y+=5.5f;
    q.y+=3.5f;
    const float d=p.range(q);
    constexpr float deg=57.2957795f;
    float yaw=std::atan2(q.x-p.x,q.z-p.z)*deg;
    if (yaw<0) yaw+=360;
    const float pitch=std::atan2(p.y-q.y,d)*deg;
    return {p,q,d,yaw,pitch,std::isfinite(d) && std::isfinite(p.y) &&
            std::isfinite(q.y) && d>0.1f && std::abs(pitch)<85};
}
// Approximate the barrel from the standing eye and actual firing angles.
inline Location muzzlePoint(Location eye,float yaw,float pitch,unsigned weapon) {
    constexpr float rad=0.01745329252f;
    const float length=weapon==2 ? 3.5f : 2.5f;
    const float reach=length*std::cos(pitch*rad);
    return {eye.x+reach*std::sin(yaw*rad),eye.y-.5f-length*std::sin(pitch*rad),
            eye.z+reach*std::cos(yaw*rad)};
}
inline unsigned ammoSlot(unsigned choice) { return choice==5 ? 2 : 0; }
inline unsigned chooseWeapon(const Inventory& inv,float distance=0,bool lane=false) {
    if (lane && distance>=48 && distance<=200 && (inv.weapons&32) && inv.ammo[2]) return 5;
    if (!inv.ammo[0]) return 0;
    if (inv.weapons&4) return 2;
    return inv.weapons&2 ? 1 : 0;
}

struct Facing {
    unsigned last{};
    float yaw{},pitch{};
    bool steer(unsigned now,float current,float tilt,float target,float elevation,bool combat) {
        // Limit catch-up after a stall. Angles are degrees, time is game milliseconds.
        float dt=float(last ? (std::min)(now-last,50u) : 20u);
        last=now;
        auto step=[dt](float delta,float rate) {
            float limit=dt*rate;
            return (std::max)(-limit,(std::min)(limit,delta));
        };
        float dx=std::remainder(target-current,360.f);
        float dy=std::remainder(elevation-tilt,360.f);
        float x=step(dx,combat ? .36f : .26f), y=step(dy,.20f);
        yaw=std::fmod(current+x+360.f,360.f);
        pitch=std::remainder(tilt+y,360.f);
        return std::abs(dx-x)<.1f && std::abs(dy-y)<.1f;
    }
};

inline float listenerRange(Location shooter,Location host) {
    return std::hypot(shooter.range(host),shooter.y-host.y);
}
inline bool closeEffect(unsigned weapon,int id,float distance) {
    return distance>0 && distance<=67 &&
        ((weapon==1 && id==282) || (weapon==2 && id==112));
}

struct RifleBurst {
    unsigned rounds{},last{};
    bool continuing(unsigned now) const { return rounds && now-last<250; }
    unsigned fired(unsigned now) {
        if (!continuing(now)) rounds=0;
        last=now;
        if (++rounds<3) return 0; // Requiem enforces its own cooldown.
        rounds=0;
        return 500;
    }
};

struct Burst {
    unsigned last{},count{};
    unsigned delay(unsigned now) {
        if (now-last>=950) count=0;
        last=now;
        if (++count<3) return 350;
        count=0;
        return 950;
    }
};

// Keep aim independent of travel. Recompute the local keys as the body turns.
struct CombatDrive {
    Location anchor{};
    unsigned last{},since{},until{},check{},prior{};
    float heading{},bodyAtCheck{},driven{},failed{};
    unsigned avoidUntil{},previousUntil{};
    float previousFailed{},retreat{};
    unsigned retreatUntil{};
    bool reverse{};
    Steering steer(unsigned now,Location p,float body,Steering wanted,
                   const Passage& clear,const Passage& low,unsigned delay=165,bool tight=false,const RecentTrail* recent=nullptr) {
        if (!last || now-last>160 || std::abs(anchor.y-p.y)>4) {
            *this={};
            anchor=p;
            since=now;
        }
        last=now;
        if (p.range(anchor)>1.5f || std::abs(anchor.y-p.y)>1.5f) {
            if (tight && p.range(anchor)>1.5f) {
                retreat=aimAt(p,anchor).yaw;
                retreatUntil=now+450;
            }
            anchor=p;
            since=now;
        }
        const bool pinned=now-since>=delay;
        if (!pinned && now<check && (!until || now<until) && wanted.mask==prior &&
            std::abs(std::remainder(body-bodyAtCheck,360.f))<15)
            return now<until ? Steering{routeMask(heading-body),0,"sidestep"} : wanted;
        check=now+80;
        prior=wanted.mask;
        bodyAtCheck=body;
        auto fits=[&](float yaw,float depth=6.f) {
            float a=yaw*.017453293f,x=std::sin(a),z=std::cos(a);
            const float shoulder=tight ? 3.5f : 2.f;
            for (float side:{0.f,shoulder,-shoulder}) {
                Location q{p.x+depth*x+side*z,p.y,p.z+depth*z-side*x};
                if (!low(q) || !clear(q)) return false;
            }
            return true;
        };
        auto angle=[&](unsigned mask) {
            float x=mask&32 ? 1.f : mask&16 ? -1.f : 0.f;
            float z=mask&1 ? 1.f : mask&2 ? -1.f : 0.f;
            return body+std::atan2(x,z)*57.29578f;
        };
        auto center=[&](float yaw) {
            float a=yaw*.017453293f;
            Location q{p.x+4*std::sin(a),p.y,p.z+4*std::cos(a)};
            return low(q) && clear(q);
        };
        // Keep a narrow escape until the center closes or progress stops.
        if (now<until && !pinned && (now<avoidUntil ? center(angle(routeMask(heading-body)))
                                                   : fits(angle(routeMask(heading-body))))) {
            driven=angle(routeMask(heading-body));
            return {routeMask(heading-body),0,"sidestep"};
        }
        const float requested=angle(wanted.mask);
        if (pinned) {
            if (tight && now<avoidUntil) {
                previousFailed=failed;
                previousUntil=avoidUntil;
            }
            failed=driven;
            avoidUntil=now+650;
            reverse=!reverse;
            since=now;
            anchor=p;
        }
        auto rejected=[&](float yaw) {
            return (now<avoidUntil && std::abs(std::remainder(yaw-failed,360.f))<60) ||
                   (now<previousUntil && std::abs(std::remainder(yaw-previousFailed,360.f))<60);
        };
        until=0;
        // A hit can stop us on the first frame of a fight, before drive has an anchor.
        if (tight && pinned && recent) {
            for (unsigned j=0;j<recent->count && j<3;++j) {
                auto q=recent->trail[(recent->count-1-j)%recent->trail.size()];
                if (std::abs(p.y-q.y)>2 || p.range(q)>20) break;
                if (p.range(q)<5) continue;
                unsigned back=routeMask(aimAt(p,q).yaw-body);
                // Check the actual eight-way command as well as the trail point.
                if (rejected(angle(back)) || !center(angle(back)) || !fits(angle(back),5.f) ||
                    !clear(q) || !low(q)) continue;
                heading=driven=angle(back);
                until=now+310;
                return {back,0,"retrace"};
            }
        }
        if (tight && pinned && now<retreatUntil && (rejected(requested) || !fits(requested,11))) {
            const unsigned back=routeMask(retreat-body);
            if (!rejected(angle(back)) && fits(angle(back),5.f)) {
                heading=driven=angle(back);
                until=now+260;
                return {back,0,"sidestep"};
            }
        }
        if (wanted.mask && !rejected(requested) && fits(requested)) {
            driven=requested;
            return wanted;
        }
        // Prefer a long clear lane over the first opening beside the obstacle.
        unsigned best=0;
        float score=-1000;
        for (float delta:{45.f,-45.f,90.f,-90.f,135.f,-135.f,180.f,0.f}) {
            unsigned mask=routeMask(requested+(reverse ? -delta : delta)-body);
            float yaw=angle(mask);
            if (rejected(yaw) || !fits(yaw)) continue;
            float quality=(fits(yaw,11) ? 70.f : 0.f)-std::abs(delta);
            // Back away diagonally from a pinned shoulder on DM1.
            if (tight && pinned && std::abs(std::remainder(yaw-failed,360.f))>120) quality+=60;
            if (quality>score) { score=quality; best=mask; }
        }
        // At a narrow corner, compare all eight actual commands before committing.
        if (tight && !best && now<avoidUntil) {
            for (float delta:{180.f,135.f,-135.f,90.f,-90.f,45.f,-45.f,0.f}) {
                unsigned mask=routeMask(failed+delta-body);
                float yaw=angle(mask);
                if (rejected(yaw) || !center(yaw)) continue;
                float a=yaw*.017453293f;
                Location end{p.x+9*std::sin(a),p.y,p.z+9*std::cos(a)};
                float quality=(low(end) && clear(end) ? 100.f : 0.f)+std::abs(delta)*.25f;
                if (quality>score) { score=quality; best=mask; }
            }
        }
        if (!best && now<avoidUntil) {
            // A narrow passage may fail both shoulder probes. Try the center
            // of a short retreat instead of pushing into the same obstruction.
            for (float delta:{180.f,90.f,-90.f}) {
                unsigned mask=routeMask(failed+delta-body);
                if (!rejected(angle(mask)) && center(angle(mask))) { best=mask; break; }
            }
        }
        if (!best) { driven=requested; return wanted; }
        heading=driven=angle(best);
        until=now+(pinned ? 390 : 230);
        return {best,0,"sidestep"};
    }
};

struct Skirmish {
    CombatDrive drive{};
    Burst burst{};
    Facing facing{};
    unsigned stride{},changed{},seenAt{};
    Location seen{},anchor{};
    float bestRange{};
    unsigned gainAt{},resumeChase{};
    unsigned expires{},switchAt{},dodgeUntil{},checkAt{},hp{},armor{};
    bool right{},hurt{};
    void observe(unsigned now,const Inventory& inv,bool sustain=false) {
        hurt=hp && (inv.hp<hp || inv.armor<armor);
        hp=inv.hp;
        armor=inv.armor;
        if (hurt && now>=dodgeUntil) {
            // Preserve a moving strafe through the hit. Track still probes the lane.
            if (sustain && now-seenAt<160 && (stride&48)) right=bool(stride&32);
            else if (now-changed>=350) right=!right;
            dodgeUntil=now+650;
            switchAt=now+950;
        }
    }
    // Keep aiming at the current visible target while moving in local axes.
    template<class Clear>
    Steering track(unsigned now,Location p,Location target,Clear clear,float error=0) {
        if (now-seenAt>=160) stride=0;
        seen=target;
        seenAt=now;
        checkAt=0;
        expires=now+3200;
        const float d=p.range(target);
        if (d<0.1f) return {};
        const float dx=(target.x-p.x)/d,dz=(target.z-p.z)/d;
        // Probe in the actual body frame while turning toward the opponent.
        float angle=error*.017453293f;
        float fx=dx*std::cos(angle)+dz*std::sin(angle);
        float fz=dz*std::cos(angle)-dx*std::sin(angle);
        auto freePath=[&](float f,float s) {
            return clear(Location{p.x+f*fx+s*fz,p.y,p.z+f*fz-s*fx});
        };
        if (now>=switchAt && (!stride || now-changed>=350)) {
            right=!right;
            switchAt=now+1400+now%450;
        }
        auto choose=[&](unsigned mask,const char* event) {
            if (mask!=stride) changed=now;
            stride=mask;
            return Steering{mask,0,event};
        };
        bool dodge=now<dodgeUntil;
        // Preserve the approach through a turn instead of a short sideways tap.
        const bool forward=freePath(8,0);
        const bool diagonalStride=(stride&1) && (stride&48);
        const bool settle=now-changed<250 && (stride&48) && d>=18;
        if (settle && !hurt && std::abs(error)<60 && right==bool(stride&32)) {
            const float s=right ? 6.f : -6.f;
            if (freePath(0,s) && (!diagonalStride || (forward && freePath(6,s))))
                return choose(stride,dodge ? "evade" : diagonalStride ? "advance" : "strafe");
        }
        if (!dodge && d>(stride==1 ? 23 : 34) && forward &&
            (!stride || stride==1 || std::abs(error)<40))
            return choose(1,"close");
        if (!dodge && std::abs(error)<55 && d<(stride==2 ? 18 : 12) && freePath(-7,0))
            return choose(2,"retreat");
        // Approach on a diagonal through a dodge if both axes and the corner are clear.
        bool advance=std::abs(error)<35 && d>((stride&1) ? 20 : 28) && forward;
        auto diagonal=[&] { return freePath(6,right ? 6.f : -6.f); };
        if (!freePath(0,right ? 7.f : -7.f)) {
            right=!right;
            switchAt=now+950;
            if (!freePath(0,right ? 7.f : -7.f))
                return freePath(-7,0) ? choose(2,"retreat") : choose(0,nullptr);
        }
        unsigned side=right ? 32u : 16u;
        if (advance && diagonal()) return choose(side|1u,dodge ? "evade" : "advance");
        return choose(side,dodge ? "evade" : "strafe");
    }
    template<class Clear>
    Steering pursue(unsigned now,Location p,float yaw,Clear clear,bool yield=false) {
        if (now<resumeChase || now>=expires || p.range(seen)<5) { expires=0; return {}; }
        if (now-seenAt<160 && (stride&48)) {
            float a=yaw*.017453293f,s=(stride&32) ? 5.f : -5.f;
            auto open=[&](float f,float lateral) {
                return clear(Location{p.x+f*std::sin(a)+lateral*std::cos(a),p.y,
                                      p.z+f*std::cos(a)-lateral*std::sin(a)});
            };
            if (open(0,s) && (!(stride&1) || (open(5,0) && open(5,s))))
                return {stride,0,"coast"};
        }
        // Both bots can keep moving around a pillar without closing on the last sighting.
        float distance=p.range(seen);
        if (!checkAt || distance+3<bestRange) {
            bestRange=distance;
            gainAt=now;
        }
        const bool breakPair=yield && now-seenAt>=550 && distance<48;
        if (breakPair || now-gainAt>=950) {
            // A brief glimpse permits firing but should not restart the same blind chase.
            resumeChase=now+1650;
            expires=0;
            return {0,0,breakPair ? "yield" : "no-gain"};
        }
        if (now>=checkAt) {
            if (checkAt && p.range(anchor)<2) { expires=0; return {}; }
            anchor=p;
            checkAt=now+500;
        }
        float desired=aimAt(p,seen).yaw;
        for (float offset:{0.f,35.f,-35.f,70.f,-70.f}) {
            float angle=(desired+offset)*0.017453293f;
            if (clear(Location{p.x+7*std::sin(angle),p.y,p.z+7*std::cos(angle)}))
                return {1,std::remainder(desired+offset-yaw,360.f),"pursue"};
        }
        expires=0;
        return {};
    }
};

// Keep progress history across changes of target, but never across a fight or respawn.
struct StuckRecovery {
    struct Sample { Location p; unsigned ms; };
    std::array<Sample,30> history{};
    unsigned count{},sampleAt{},escapeUntil{},checkAt{},holdUntil{};
    float heading{},side=1;
    unsigned backUntil{};
    float backHeading{};
    Location blocked{};
    unsigned blockedUntil{};
    Location anchor{};
    unsigned anchorAt{},lastDrive{},slideUntil{};
    bool pressed(unsigned now,Location p,unsigned delay=230) {
        bool reset=!lastDrive || now-lastDrive>180 || p.range(anchor)>1.3f ||
                   std::abs(p.y-anchor.y)>1;
        lastDrive=now;
        if (reset) { anchorAt=now; anchor=p; }
        return now-anchorAt>=delay;
    }
    // Predict a return along the current tangent. Optionally include narrow out-and-back paths.
    bool closingLoop(unsigned now,Location p,bool includeReturns=false) const {
        if (count<6 || now<sampleAt || now<escapeUntil || now-sampleAt>150) return false;
        auto last=history[(count-1)%history.size()].p;
        float speed=p.range(last);
        if (speed<2 || speed>10) return false;
        float dx=(p.x-last.x)/speed,dz=(p.z-last.z)/speed;
        float area=0,length=0;
        bool excursion=false;
        Location prev=p;
        for (unsigned j=0;j<count && j<history.size();++j) {
            auto a=history[(count-1-j)%history.size()];
            if (std::abs(a.p.y-p.y)>2 || now-a.ms>5200) break;
            float x=a.p.x-p.x,z=a.p.z-p.z;
            area+=(prev.x-p.x)*z-(prev.z-p.z)*x;
            length+=prev.range(a.p);
            prev=a.p;
            float forward=x*dx+z*dz;
            // A narrow out-and-back has almost no area. Look for an earlier
            // pass ahead of us, separated by a trip beyond the junction.
            if (includeReturns && excursion && now-a.ms>=1800 && forward>=7 &&
                forward<=15 && std::abs(x*dz-z*dx)<6) return true;
            excursion|=p.range(a.p)>18;
            if (now-a.ms<1200 || forward<5 || forward>18 || std::abs(x*dz-z*dx)>10) continue;
            float perimeter=length+p.range(a.p);
            if (std::abs(area)>110 && 6.283185f*std::abs(area)>.32f*perimeter*perimeter)
                return true;
        }
        return false;
    }
    const char* observe(unsigned now,Location p,float yaw=0,bool exiting=false) {
        if (now<sampleAt || now<escapeUntil) return nullptr;
        if (count && now-sampleAt>350) count=0;
        sampleAt=now+200;
        bool excursion=false,loop=false,stuck=false;
        float retreat=yaw+180;
        bool found=false;
        for (unsigned i=0;i<count && i<history.size();++i) {
            auto a=history[(count-1-i)%history.size()];
            const float d=p.range(a.p);
            if (!found && d>=8 && d<=16 && std::abs(p.y-a.p.y)<4) {
                retreat=aimAt(p,a.p).yaw;
                found=true;
            }
            if (now-a.ms>=2000 && excursion && d<7 && std::abs(p.y-a.p.y)<3) loop=true;
            excursion|=d>17;
        }
        if (count>=4) {
            stuck=true;
            for (unsigned i=0;i<4;++i) {
                auto a=history[(count-1-i)%history.size()].p;
                if (p.range(a)>=4 || std::abs(p.y-a.y)>=3) stuck=false;
            }
        }
        history[count++%history.size()]={p,now};
        if (!stuck && (!loop || exiting)) return nullptr;
        if (stuck) {
            blocked=p;
            blockedUntil=now+8000;
            backHeading=retreat;
            backUntil=now+440;
        }
        count=checkAt=holdUntil=0;
        side=-side;
        escapeUntil=now+1600;
        return stuck ? "stall" : "loop";
    }

    // Test a short fan at body width. Commit briefly to one side of a corner.
    template<class Clear>
    float steer(unsigned now,Location p,float desired,Clear clear,const RecentTrail* recent=nullptr,
                const Passage& low={},bool dm1=true,Waypoints* survey=nullptr,bool dm3=false,bool dm5=false,bool roaming=false) {
        if (now<backUntil) return backHeading;
        const bool pinned=low && pressed(now,p,survey ? 175u : 230u) && now>=slideUntil;
        auto aheadOf=[&](float angle) {
            float a=angle*.017453293f;
            return Location{p.x+12*std::sin(a),p.y,p.z+12*std::cos(a)};
        };
        // Learn the direction actually driven, including patrol, pursuit and ramp approaches.
        if (pinned && survey) survey->cornerFailure(now,p,aheadOf(heading));
        // DM1 east lip. The open approach runs north before turning east (191541).
        if (dm1 && survey && recent && low && std::abs(p.y-1004)<2 &&
            p.x>2383 && p.x<2397 && p.z>1472 && p.z<1492 &&
            (pinned || std::cos(desired*.017453293f)>.1f)) {
            Location exit{2394,1004,1468};
            if (clear(exit) && low(exit)) {
                holdUntil=checkAt=0;
                desired=aimAt(p,exit).yaw;
            }
        }
        // DM5 eastbound approaches. Stay on the open side of the two lips in 125818.
        if (dm5 && survey && recent && low && p.y>=1024 && p.y<1031 &&
            std::sin(desired*.017453293f)>.15f) {
            auto through=[&](Location q) {
                if (clear(q) && low(q)) desired=aimAt(p,q).yaw;
            };
            if (p.x>2094 && p.x<2105 && p.z>1580 && p.z<1591)
                through({2102,1024,1593});
            if (p.x>2372 && p.x<2381 && p.z>1471 && p.z<1480)
                through({2383,1024,1481});
        }
        // Westbound DM5 slope. Cross the lip east of the snag seen in 122354.
        if (dm5 && survey && recent && low && p.y>=1024 && p.y<1030 &&
            p.x>2397 && p.x<2416 && p.z>1561 && p.z<1576 &&
            std::sin(desired*.017453293f)<-.35f && std::cos(desired*.017453293f)>.1f) {
            Location gate{2403,1027,1578};
            if (clear(gate) && low(gate)) desired=aimAt(p,gate).yaw;
        }
        // DM5 rocket ramp. Leave along the upper lane seen in 121934.
        if (dm5 && survey && recent && low && std::abs(p.y-1064)<1 &&
            p.x>2568 && p.x<2589 && p.z>1435 && p.z<1445 &&
            std::sin(desired*.017453293f)<-.45f) {
            Location gate{2564,1064,1442};
            if (clear(gate) && low(gate)) desired=aimAt(p,gate).yaw;
        }
        // DM3 lower bend. Clear the shoulder at X 2188 before cutting west.
        if (dm3 && recent && low && std::abs(p.y-976)<1 && p.x>=2187 && p.x<2199 &&
            p.z>1478 && p.z<1492 && std::sin(desired*.017453293f)<-.35f &&
            std::cos(desired*.017453293f)<.15f) {
            Location gate{2191,976,1476};
            if (clear(gate) && low(gate)) desired=aimAt(p,gate).yaw;
        }
        // DM1 east passage. Center before the turn as in the 095211 crossings.
        if (dm1 && recent && low && std::abs(p.y-1004)<1 && p.x>=2383 && p.x<2396 &&
            p.z>1638 && p.z<1656 && std::cos(desired*.017453293f)<-.3f) {
            Location gate{2389.5f,1004,1636};
            if (clear(gate) && low(gate)) desired=aimAt(p,gate).yaw;
        }
        // Cross the middle-floor lip through the opening seen in 151037.
        if (dm1 && recent && low && std::abs(p.y-1004)<1 && p.x>=2217 && p.x<2227 &&
            std::abs(p.z-1549)<10) {
            float dz=std::cos(desired*.017453293f);
            if (std::abs(dz)>.3f && (1549-p.z)*dz>=0) {
                Location gate{2229,1004,dz>0 ? 1553.f : 1545.f};
                if (clear(gate)) desired=aimAt(p,gate).yaw;
            }
        }
        // Lower corridor in DM1. Approach the rise above the snag at z=1485
        // from the clear strip recorded in 145221, before the shoulder catches.
        if (dm1 && recent && low && p.y>=979 && p.y<=981 && p.x>=2392 && p.x<2406 &&
            p.z>1480 && p.z<1493 && std::sin(desired*.017453293f)<-.35f) {
            Location entry{2391,981,1477};
            if (clear(entry)) desired=aimAt(p,entry).yaw;
        }
        if (!pinned && now<checkAt && (now<holdUntil || std::abs(std::remainder(desired-heading,360.f))<20))
            return heading;
        checkAt=now+95;
        auto lane=[&](float angle,float depth,float width) {
            float a=angle*.017453293f,x=std::sin(a),z=std::cos(a);
            if (now<blockedUntil && p.nearFloor(blocked) && p.range(blocked)>5 &&
                Location{p.x+x*depth,p.y,p.z+z*depth}.range(blocked)<5) return false;
            for (float s:{0.f,width,-width})
                if (!clear(Location{p.x+x*depth+z*s,p.y,p.z+z*depth-x*s})) return false;
            return true;
        };
        // Check the near corners of the body separately from the longer eye ray.
        auto fits=[&](float angle,float depth=5.5f) {
            if (!low) return true;
            float a=angle*.017453293f,x=std::sin(a),z=std::cos(a);
            for (float s:{0.f,2.4f,-2.4f})
                if (!low({p.x+x*depth+z*s,p.y,p.z+depth*z-x*s})) return false;
            return true;
        };
        if (!pinned && now<holdUntil && lane(heading,7,1.6f) && fits(heading)) return heading;
        const bool straight=!pinned && lane(desired,8,1.8f) && fits(desired);
        bool returning=false;
        if (straight && recent && now<escapeUntil) {
            const float a=desired*.017453293f;
            returning=recent->avoidCorner(now,{p.x+16*std::sin(a),p.y,p.z+16*std::cos(a)});
        }
        // Leave a repeated corridor through a clear side lane during free patrol.
        if (straight && roaming && recent && survey && !returning) {
            auto ahead=[&](float a) {
                float rad=a*.017453293f;
                return Location{p.x+19*std::sin(rad),p.y,p.z+19*std::cos(rad)};
            };
            auto dest=ahead(desired);
            if (recent->closesArc(p,dest) || recent->retrace(p,dest)>.6f) {
                for (float turn:{45.f,-45.f,75.f,-75.f,100.f,-100.f}) {
                    float a=desired+turn*side;
                    auto q=ahead(a);
                    if (recent->overlap(q)>.2f || recent->closesArc(p,q) ||
                        recent->avoidCorner(now,q) || survey->risky(now,p,aheadOf(a)) ||
                        !lane(a,16,2.6f) || !fits(a,10)) continue;
                    holdUntil=now+350;
                    return heading=a;
                }
            }
        }
        if (straight && !returning && survey && survey->risky(now,p,aheadOf(desired))) {
            // Prefer a small correction. Keep the only open lane usable.
            for (float turn:{35.f,-35.f,60.f,-60.f}) {
                float a=desired+turn*side;
                if (!survey->risky(now,p,aheadOf(a)) && lane(a,12,2.6f) && fits(a) && fits(a,10)) {
                    holdUntil=now+200;
                    return heading=a;
                }
            }
        }
        if (straight && !returning) {
            // Start a shallow turn early when only one shoulder will clip the wall.
            if (low && recent && (!lane(desired,13,2.6f) || !fits(desired,10))) {
                for (float delta:{18.f,-18.f,35.f,-35.f}) {
                    float a=desired+delta*side;
                    if (lane(a,13,2.6f) && fits(a) && fits(a,10)) {
                        if (survey && dm3) holdUntil=now+170;
                        return heading=a;
                    }
                }
            }
            return heading=desired;
        }
        float best=-1e9f,chosen=desired,bias=side;
        for (float turn:{30.f,-30.f,60.f,-60.f,90.f,-90.f,130.f,-130.f,180.f}) {
            float a=desired+turn*side;
            if ((pinned && std::abs(turn)<90) || !lane(a,7,1.5f) || !fits(a)) continue;
            float score=-std::abs(turn)+(turn>0 ? 10.f : 0.f)+(lane(a,15,2) ? 48.f : 0.f);
            if (recent) {
                const float rad=a*.017453293f;
                Location ahead{p.x+16*std::sin(rad),p.y,p.z+16*std::cos(rad)};
                if (!pinned && now>=escapeUntil) score+=32*recent->alignment(p,ahead);
                if (!fits(a,10)) score-=35;
                score-=80*recent->overlap(ahead);
                if (!pinned && survey) {
                    if (recent->closesArc(p,ahead)) score-=65;
                    score-=85*recent->backtrack(now,p,ahead);
                }
                if (recent->avoidCorner(now,ahead)) score-=120;
            }
            if (survey) {
                if (survey->risky(now,p,aheadOf(a))) score-=85;
                if (lane(a,11,3.2f) && fits(a,9)) score+=24;
            }
            if (score>best) { best=score; chosen=a; bias=turn>0 ? side : -side; }
        }
        if (best>-1e9f) {
            side=bias;
            holdUntil=now+(pinned ? (survey ? 315 : 390) : 300);
            if (pinned) slideUntil=holdUntil;
            return heading=chosen;
        }
        if (pinned) {
            slideUntil=holdUntil=now+310;
            return heading=desired+180;
        }
        // Tight passages may admit only the centre ray.
        if (!lane(desired,4,.5f)) {
            for (float turn:{90.f,-90.f,180.f})
                if (lane(desired+turn*side,4,.5f)) return heading=desired+turn*side;
            return heading=desired+180;
        }
        return heading=desired;
    }
};

// DM1 rung stacks from tools/dm1-ladders.py. Both landings face west.
struct Ladder {
    inline static constexpr Location feet[]={{2170,980,1516},{2466,980,1432}};
    Location base{};
    unsigned start{},retry{},report{},lastGain{},interruptedAt{};
    float peak{},best{};
    bool active{},mounted{},staging{};
    Location approach{};
    // DM3 west shaft. Stage east of the rungs and commit through the top.
    static constexpr Location shaft{2009,976,1729.5f};
    static constexpr Location entry{2017,976,1729.5f};
    bool finishEntry(unsigned now,Location p,float enemyDistance) const {
        return active && !mounted && p.range(entry)<30 && now-lastGain<350 && enemyDistance>95;
    }
    template<class Clear>
    const char* shaftStep(unsigned now,Location p,bool free,Clear clear,float& yaw,unsigned& mask) {
        if (!active) {
            if (!free || now<retry || std::abs(p.y-976)>1 || p.range(entry)>45 ||
                // Keep body-width steering on the obstructed eastern approach.
                p.x>2040 ||
                (p.range(entry)>4 && !clear(entry))) return nullptr;
            active=true;
            mounted=false;
            start=lastGain=now;
            peak=p.y;
            best=100;
        }
        bool done=p.y>=1039.5f && (p.z<1719 || p.x>2025);
        if (done || (!free && !mounted) || now-start>9500 || now-lastGain>(mounted ? 1750u : 950u) ||
            (mounted && p.range(shaft)>14)) {
            active=false;
            const bool interrupted=!done && !free && !mounted;
            const bool repeat=interruptedAt && now-interruptedAt<12000;
            retry=now+(done ? 30000 : interrupted ? (repeat ? 6500 : 2800) : 4000);
            interruptedAt=interrupted ? now : 0;
            return done ? "landed" : "abort";
        }
        if (!mounted && std::abs(p.z-shaft.z)<1.6f && p.x<2020) {
            mounted=true;
            lastGain=now;
            best=100;
        }
        Location dest=mounted ? Location{2002,976,shaft.z} : entry;
        if (p.y>=1039.5f) dest={2018,1040,1718};
        float d=p.range(dest);
        if (d<best-1 || p.y>peak+1) {
            best=(std::min)(best,d);
            peak=(std::max)(peak,p.y);
            lastGain=now;
        }
        yaw=aimAt(p,dest).yaw;
        mask=mounted && p.x<2016 && p.y<1039.5f ? 0x401u : 1u;
        if (mounted && p.y>1000 && p.y<1039.5f) {
            yaw=90;
            mask=p.x<2015 ? 0x401u : 0x400u;
        }
        return mounted ? "climb" : "approach";
    }
    // Approach perpendicular to the rungs. Confirm a landing beyond the lip.
    struct Flight {
        Location foot;
        float dx,dz,top;
        Location point(float d) const { return {foot.x+d*dx,foot.y,foot.z+d*dz}; }
    };
    Flight flight{};
    unsigned lowerReady{},upperReady{};
    template<class Clear>
    const char* cross(unsigned now,Location p,bool free,bool dm2,Clear clear,float& yaw,unsigned& mask,bool dm7=false) {
        if (!active) {
            if (!free || now<retry) return nullptr;
            const bool second=dm7 ? p.x>2016 : dm2 && p.y>960;
            if (now<(second ? upperReady : lowerReady)) return nullptr;
            flight=dm2 ? (p.y<960 ? Flight{{2039.5f,944,1632},1,0,988}
                                   : Flight{{2078,988,1470.5f},0,-1,1024})
                       : Flight{{1982,1034,1559},0,1,1054};
            if (dm7) {
                flight=second ? Flight{{2072,1024,1520.5f},0,-1,1040}
                              : Flight{{1960,1024,1471.5f},0,1,1040};
                if ((p.z-flight.foot.z)*flight.dz>1) return nullptr;
            }
            auto entry=flight.point(-8);
            float d=p.range(entry);
            if (dm2 && p.y<960 && p.x<2018 && std::abs(p.z-entry.z)>4) return nullptr;
            if (std::abs(p.y-entry.y)>1 || d>38 || (d>4 && !clear(entry))) return nullptr;
            active=true;
            mounted=false;
            peak=p.y;
            best=100;
            start=lastGain=now;
        }
        auto f=flight.foot;
        float along=(p.x-f.x)*flight.dx+(p.z-f.z)*flight.dz;
        float lateral=std::abs((p.x-f.x)*flight.dz-(p.z-f.z)*flight.dx);
        // Both DM2 landings need room for the first turn (193857).
        const float runout=dm2 ? (f.y>960 ? 15.f : 11.f) : 5.f;
        bool done=mounted && along>=runout && p.y>=flight.top-.5f && lateral<6;
        bool interrupted=!mounted && !free;
        if (done || interrupted || now-start>7000 || now-lastGain>1250 ||
            p.y<f.y-2 || (mounted && lateral>5)) {
            active=false;
            if (done) ((dm7 ? f.x>2016 : dm2 && f.y>960) ? upperReady : lowerReady)=now+30000;
            retry=now+(done ? 3500 : interrupted ? 3000 : 12000);
            return done ? "landed" : interrupted ? "interrupt" : "abort";
        }
        if (!mounted && lateral<1.8f && along>=-10 && along<=1) {
            mounted=true;
            lastGain=now;
            best=100;
        }
        auto target=flight.point(mounted ? runout+4 : -8.f);
        float d=p.range(target);
        if (d<best-1 || p.y>peak+1) {
            lastGain=now;
            best=(std::min)(best,d);
            peak=(std::max)(peak,p.y);
        }
        yaw=aimAt(p,target).yaw;
        mask=mounted && along>=-6 && p.y<flight.top ? 0x401u : 1u;
        return mounted ? "climb" : "approach";
    }
    static Location entryFor(Location f,Location p) {
        // Clear the east corridor's inside corner before turning toward the rungs.
        if (f.x==2466 && p.z<1424) return {2487,980,1430};
        if (f.x==2170 && p.x>2192 && std::abs(p.z-f.z)>7)
            return {p.x>2202 ? 2208.f : 2195.f,980,1516};
        return {f.x+8,980,f.z};
    }
    template<class Clear>
    const char* step(unsigned now,Location p,bool free,Clear clear,float& yaw,unsigned& mask) {
        if (!active) {
            if (!free || now<retry || std::abs(p.y-980)>1) return nullptr;
            for (auto f:feet) {
                Location entry=entryFor(f,p);
                if (p.x<f.x || p.range(f)>53 || p.range(entry)>46 || std::abs(p.z-f.z)>23 ||
                    (p.range(entry)>4 && !clear(entry))) continue;
                active=true;
                mounted=false;
                base=f;
                approach=entry;
                staging=entry.x!=f.x+8;
                start=lastGain=now;
                peak=p.y;
                best=100;
                break;
            }
            if (!active) return nullptr;
        }
        bool done=p.y>=1003.5f && p.x<=base.x-5 && std::abs(p.z-base.z)<6;
        bool interrupted=!free && !mounted;
        if (done || interrupted || now-start>6500 || now-lastGain>1350 ||
            p.range(base)>55 || (mounted && std::abs(p.z-base.z)>5)) {
            active=false;
            retry=now+(done ? 35000 : interrupted ? 3500 : 18000);
            return done ? "landed" : interrupted ? "interrupt" : "abort";
        }
        float dx=p.x-base.x,dz=p.z-base.z;
        if (staging && (p.range(approach)<3 || std::abs(dz)<4)) {
            staging=false;
            best=100;
            lastGain=now;
        }
        if (!mounted && dx<10 && std::abs(dz)<1.9f) {
            mounted=true;
            lastGain=now;
            best=100;
        }
        Location target=staging ? approach : Location{base.x+(mounted ? -7.f : 8.f),980,base.z};
        float d=p.range(target);
        if (d<best-1 || p.y>peak+1) {
            best=(std::min)(best,d);
            peak=(std::max)(peak,p.y);
            lastGain=now;
        }
        yaw=aimAt(p,target).yaw;
        mask=mounted && dx<6 && p.y<1004 ? 0x401u : 1u;
        return mounted ? "climb" : staging ? "align" : "approach";
    }
};

struct Patrol : RecentTrail {
    // DM2 lower room. Approach the lip through the middle, then stay in
    // the passage to the kits (205723, actor 4 at 22-24 s).
    unsigned southSince{},southUntil{},southRetry{};
    bool southDoor(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) {
        if (p.y<935 || p.y>946 || p.x<1986 || p.x>2082 || p.z<1382 || p.z>1461) {
            southSince=southUntil=0;
            return false;
        }
        if (!southSince && p.z<1428) southSince=now;
        if (now>=southUntil) {
            if (!southSince || now-southSince<2150 || now<southRetry ||
                p.x<2011 || p.x>2061 || p.z<1401 || p.z>1437) return false;
        }
        if (p.z<1421 || std::abs(p.x-2037)>8) gate={2037,938,1423};
        else if (p.z<1433) gate={2037,944,1437};
        else gate={2036,944,1466};
        if (!clear(gate) || !low(gate)) return false;
        if (now>=southUntil) {
            southUntil=now+3100;
            southRetry=now+5500;
        }
        return true;
    }
    // DM4 eastbound descent. Clear the foot before turning up the kit lane (213009).
    unsigned bendStart{},bendEnd{},bendCooldown{};
    bool lowerBend(unsigned now,Location p,bool recovering,const Passage& clear,const Passage& low,Location& gate) {
        if (p.x<1991 || p.x>2020 || p.y<1015 || p.y>1026 || p.z<1504 || p.z>1522) {
            bendStart=bendEnd=0;
            return false;
        }
        if (!bendStart && p.x<2012 && p.z<1516) bendStart=now;
        if (now>=bendEnd && (!bendStart || now<bendCooldown ||
            (!recovering && now-bendStart<550))) return false;
        gate=p.x<2008 ? Location{2010,1016,1512} : p.z<1516 ?
             Location{2015,1016,1519} : Location{2021,1016,1525};
        if (!clear(gate) || !low(gate)) return false;
        if (now>=bendEnd) {
            bendEnd=now+1450;
            bendCooldown=now+3800;
        }
        return true;
    }
    // Optional spectator approach only. The normal gallery logic handles the turn.
    unsigned approachUntil{},approachStep{};
    bool approachGallery(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) {
        if (now<120000 || std::abs(p.y-1064)>1 || galleryRetry) return false;
        if (!approachUntil && p.x>=1888 && p.x<=1912 && p.z>=1477 && p.z<=1506)
            approachUntil=now+6500;
        if (now>=approachUntil) return false;
        constexpr Location points[]={{1907,1064,1506},{1922,1064,1518},{1938,1064,1530},
                                     {1949,1064,1541},{1944,1064,1553},{1931,1064,1564}};
        while (approachStep<6 && p.range(points[approachStep])<4) ++approachStep;
        if (approachStep>=6) return false;
        gate=points[approachStep];
        return p.range(gate)<34 && clear(gate) && low(gate);
    }
    unsigned galleryUntil{},galleryRetry{},forkUntil{};
    bool gallery(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) {
        // Turn at the fork before the eastern dead end (210425, actor 2).
        if (std::abs(p.y-1064)<=1 && p.x>=1932 && p.x<=1963 && p.z>=1512 && p.z<=1545) {
            if (now<galleryUntil && p.x>=1950 && p.z<=1542) {
                forkUntil=now+1450;
                galleryUntil=0;
            }
            if (now<forkUntil) {
                gate=p.x>1947 ? Location{1945,1064,1529} : Location{1931,1064,1508};
                return clear(gate) && low(gate);
            }
        }
        // Leave the DM4 blind end through the diagonal opening (192756).
        if (std::abs(p.y-1064)>1 || p.x<1920 || p.x>1955 || p.z<1534 || p.z>1572) return false;
        if (now>=galleryUntil) {
            if (now<galleryRetry || p.x>1935 || p.z<1559) return false;
            galleryUntil=now+2300;
            galleryRetry=now+6500;
        }
        if (p.z>1561) gate={1935,1064,1557};
        else if (p.x<1940 && p.z>1553) gate={1944,1064,1555};
        else gate=p.z>1544 ? Location{1953,1064,1543} : Location{1960,1064,1536};
        return clear(gate) && low(gate);
    }
    bool ladderExit(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) const {
        // If a recent climber drops back down, clear the narrow passage before turning.
        if (now>=ladder.upperReady || std::abs(p.y-988)>1 || p.x<2072 || p.x>2084 ||
            p.z<1474 || p.z>1509) return false;
        gate=p.z<1494 ? Location{2078,988,1499} : Location{2077,988,1515};
        return clear(gate) && low(gate);
    }
    unsigned kitDecision{};
    bool leaveSouth{};
    bool supplyExit(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) {
        if (now>=exitUntil || p.range(pickup)>38) return false;
        // DM6 kits 426/427 and pickup 430 (193105).
        if (std::abs(pickup.y-1008)<1 && std::abs(pickup.x-1811)<9 && std::abs(pickup.z-2020)<7 &&
            p.x>=1794 && p.x<1833 && p.y>=1007 && p.y<=1011 && p.z>=1983 && p.z<=2026) {
            // Keep the chosen exit stable as our own trail grows (195930).
            if (kitDecision!=exitUntil) {
                kitDecision=exitUntil;
                leaveSouth=overlap({1827,1009,2007})>overlap({1809,1008,1988}) || incoming.x>pickup.x+6;
            }
            if (leaveSouth)
                gate=p.z>2006 ? Location{1806,1008,2002} : Location{1809,1008,1979};
            else {
                if (p.z<1998) return false;
                gate=p.z>2016 ? Location{1813,1008,2013} : p.x<1820 ? Location{1824,1009,2012} : Location{1840,1010,2010};
            }
        } else if (std::abs(pickup.y-1012)<1 && std::abs(pickup.x-1901)<8 && std::abs(pickup.z-2067)<8 &&
                 p.x>=1892 && p.x<=1910 && p.y>=1009 && p.y<=1013 && p.z>2034 && p.z<=2075)
            gate=p.z>2056 ? Location{1898,1012,2052} : Location{1899,1010,2029};
        else return false;
        return clear(gate) && low(gate);
    }
    unsigned platformUntil{},armorUntil{},armorRetry{};
    // DM6 actors 1 and 4 both escaped west along Z 2068 in 211132.
    bool armorExit(unsigned now,Location p,bool recovering,const Passage& clear,const Passage& low,Location& gate) {
        if (p.y<1011 || p.y>1017 || p.z<2056 || p.z>2079 || p.x<1897 || p.x>1961) return false;
        if (now>=armorUntil && (!recovering || now<armorRetry || p.x<1918)) return false;
        if (p.x>1911 && std::abs(p.z-2068)>5) gate={p.x,1012,2068};
        else if (p.x>1911) gate={(std::max)(1907.f,p.x-17),1012,2068};
        else gate={1899,1012,2052};
        if (!clear(gate) || !low(gate)) return false;
        if (now>=armorUntil) {
            armorUntil=now+2900;
            armorRetry=now+6500;
        }
        return true;
    }
    unsigned basinSince{},basinRetry{},basinUntil{},jumpUntil{},roomUntil{},eastUntil{},northUntil{},lowerNorthUntil{},deckUntil{},deckRetry{};
    // DM2 cross-floor routes in 164612. Stay on the open side of each lip.
    unsigned stepUntil{},stepRetry{},stepCheck{};
    Location stepSample{};
    bool rising{};
    bool lowerStep(unsigned now,Location p,const Item& goal,const Passage& clear,const Passage& low,Location& gate) {
        if (!goal.id || now<stepRetry) return false;
        if (now>=stepUntil) {
            rising=p.y<940 && goal.p.y>=943 && p.x>=2047 && p.x<=2066 &&
                   p.z>=1416 && p.z<=1430 && alignment(p,{2047,938,1434})>0;
            bool descending=p.y>=943 && p.y<=945 && goal.p.y<=940 &&
                            p.x>=2040 && p.x<=2058 && p.z>=1469 && p.z<=1476 &&
                            alignment(p,{2035,944,1472})>.35f;
            if (!rising && !descending) return false;
            stepUntil=now+1950;
            stepCheck=0;
        }
        if (rising) {
            if (p.y>=944 || p.x<2036 || p.x>2068 || p.z<1412 || p.z>1436 || goal.p.y<943) return false;
            gate=p.x>2049 ? Location{2046,938,1425} : Location{2040,944,1436};
        } else {
            if (p.y<943 || p.x<2030 || p.x>2060 || p.z<1447 || p.z>1478 || goal.p.y>940) return false;
            gate=p.x>2037 ? Location{2034,944,1472} : Location{2035,944,1444};
        }
        if (now>=stepCheck) {
            if (stepCheck && p.range(stepSample)<3) {
                stepRetry=now+2500;
                stepUntil=0;
                return false;
            }
            stepSample=p;
            stepCheck=now+420;
        }
        return clear(gate) && low(gate);
    }
    unsigned bendUntil{},bendRetry{},bendCheck{};
    Location bendSample{};
    bool bend(unsigned now,Location p,bool dm2,const Passage& clear,const Passage& low,Location& gate) {
        // Southbound through the DM2 pinch, westbound around the DM6 walkway.
        if (dm2) {
            if (std::abs(p.y-944)>1 || p.x<2098 || p.x>2116 || p.z<1506 || p.z>1535) return false;
            if (now>=bendUntil && (now<bendRetry || p.x<2106 || p.z<1523 || p.z>1531)) return false;
            if (p.z>=1530 && p.x<2111) gate={2114,944,1533};
            else gate=p.z>1524 ? Location{2113,944,1522} : Location{2103,944,1504};
        } else {
            if (std::abs(p.y-1012)>1 || p.x<2114 || p.x>2146 || p.z<2066 || p.z>2090) return false;
            if (now>=bendUntil && (now<bendRetry || p.x<2137 || p.z>2076)) return false;
            // Slide past the edge at X 2128 before steering west (162429).
            if (p.x>2132) gate={2129,1012,2084};
            else if (p.x>=2127 && p.z<2086) gate={2126,1012.5f,2089};
            else gate={2111,1012.5f,2086};
        }
        if (now>=bendUntil && alignment(p,dm2 ? Location{2113,944,1522} : gate)<.2f) return false;
        if (now<bendUntil && now>=bendCheck && p.range(bendSample)<3) {
            bendUntil=0;
            return false;
        }
        if (!clear(gate) || !low(gate)) return false;
        if (now>=bendUntil) {
            bendUntil=now+1650;
            bendRetry=now+5000;
            bendCheck=0;
        }
        if (now>=bendCheck) {
            bendSample=p;
            bendCheck=now+420;
        }
        return true;
    }
    bool deckReturn(unsigned now,Location p,Location target) const {
        return now<deckRetry && p.z>=1607 && p.z<1636 && p.x>=1965 && p.x<1998 &&
               p.nearFloor({1974,1040,1614}) && target.z<1591 && p.range(target)>30;
    }
    bool basin(unsigned now,Location p,const Passage& clear,Location& gate,bool& jump) {
        jump=false;
        if (p.x<1910 || p.x>=1998 || p.z<1494 || p.z>1576 || p.y<935 || p.y>955) {
            basinSince=basinUntil=jumpUntil=0;
            return false;
        }
        if (!basinSince && p.x<1976) basinSince=now;
        if (now>=basinUntil) {
            if (!basinSince || now-basinSince<1900 || now<basinRetry || p.x>=1980) return false;
            basinUntil=now+3800;
            basinRetry=now+6200;
            jumpUntil=0;
        }
        gate={1999,944,1536};
        if (p.x<1960 || std::abs(p.z-1536)>4) gate={1968,939,1536};
        if (!clear(gate)) return false;
        if (!jumpUntil && p.x>=1971 && p.x<1980 && gate.x>1980) jumpUntil=now+260;
        jump=now<jumpUntil;
        return true;
    }
    // Follow the DM4 west ramp in reverse of the descent in 190933.
    unsigned westRampUntil{},westRampRetry{};
    bool westRamp(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) {
        if (p.x<1919 || p.x>1941 || p.z<1559 || p.z>1608 || p.y<1015 || p.y>1035) return false;
        if (now>=westRampUntil) {
            if (now<westRampRetry || p.z<1594 || p.y>1017 || alignment(p,{1910,1016,1598})<.45f) return false;
            westRampUntil=now+3500;
            westRampRetry=now+4500;
        }
        if (p.x>1930 && p.z>1594) gate={1926,1016,1598};
        else if (p.z>1594) gate={1927,1018,1591};
        else if (p.z>1585) gate={1926,1024,1581};
        else if (p.z>1576) gate={1927,1028,1573};
        else if (p.z>1566) gate={1927,1034,1562};
        else gate={1936,1034,1555};
        return clear(gate) && low(gate);
    }
    bool upperLane(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) {
        // DM6 southbound platform descent past pickup 431 (193105).
        if (p.x>=2001 && p.x<=2020 && p.y>=1015 && p.y<=1024) {
            if (p.z>=2061 && p.z<=2075 && p.y>=1019) platformUntil=now+2100;
            if (p.z<2023) platformUntil=0;
            if (now<platformUntil && p.z<2061) {
                gate=p.z>2049 ? Location{2011,1022,2046} :
                     p.z>2038 ? Location{2013,1020,2036} : Location{2014,1016,2020};
                return clear(gate) && low(gate);
            }
        }
        // DM6 lower north bend. Cross the lip before turning west (162044).
        if (std::abs(p.y-1012)<=1 && p.x>=2036 && p.x<=2045 && p.z>=2130 && p.z<2146)
            lowerNorthUntil=now+2400;
        if (now<lowerNorthUntil && std::abs(p.y-1012)<=1 && p.x>=2014 && p.x<=2046 &&
            p.z>=2146 && p.z<=2163) {
            // The far end rises to Y 1016. Aim at the foot before climbing (185741).
            if (p.x>2033 && p.z<2154) gate={2038,1012,2156};
            else gate=p.x>2030 ? Location{2028,1012,2155} : Location{2019,1016,2157};
            return clear(gate) && low(gate);
        }
        // DM6 eastbound crossing and westbound upper approach (185217).
        if (std::abs(p.y-1012)<=1 && p.x>=2115 && p.x<2125 && p.z>=2082 && p.z<=2090)
            eastUntil=now+1650;
        if (now<eastUntil && std::abs(p.y-1012)<=1 && p.x>=2125 && p.x<2146 &&
            p.z>=2071 && p.z<=2090) {
            gate=p.z<2081 ? Location{2139,1012,2085} : Location{2148,1012,2084};
            return clear(gate) && low(gate);
        }
        if (p.y>=1054 && p.y<=1059 &&
            ((p.x>=1974 && p.x<=1989 && p.z>=1948 && p.z<1960) ||
             (p.x>=1990 && p.x<=2003 && p.z>=1960 && p.z<=1969)))
            roomUntil=now+1750;
        if (p.y>=1061 && p.y<=1071 && p.x>=2093 && p.x<=2110 && p.z>=2146 && p.z<=2165)
            northUntil=now+2450;
        if (now<roomUntil && p.x>=1974 && p.x<=1989 && p.y>=1054 && p.y<=1059 &&
            p.z>=1960 && p.z<1987) {
            gate=p.x<1982 && p.z<1972 ? Location{1984,1056.5f,1967} : Location{1982,1056.5f,1990};
        } else if (now<northUntil && p.x>=2055 && p.x<2093 && p.y>=1049 && p.y<=1068 &&
                   p.z>=2138 && p.z<=2165) {
            // Clear X 2066 before descending the inside turn (204803).
            if (p.x>2084) gate={2081,1058,2157};
            else if (p.x>2068) gate={2065,1058,2155};
            else gate=p.x>2060 ? Location{2059,1054,2150} : Location{2058,1049,2133};
        } else return false;
        return clear(gate) && low(gate);
    }
    bool deck(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) {
        if (p.y<1039 || p.y>1043 || p.x<1965 || p.x>1985 || p.z<1567 || p.z>1624) return false;
        if (now>=deckUntil) {
            if (p.z>1579 || now<deckRetry) return false;
            deckUntil=now+3100;
            deckRetry=now+6000;
        }
        // Continue through the east opening before resuming the pickup route.
        if (p.z>=1607) {
            gate={1984,1040,1626};
            if (clear(gate) && low(gate)) return true;
            if (p.z>=1614) return false;
        }
        gate={1974,1040,1614};
        if (clear(gate) && low(gate)) return true;
        gate={1974,1040,1591};
        return p.z<1586 && clear(gate) && low(gate);
    }
    // Approach from the high side only. Turn across the flat before the inside rail.
    unsigned descentUntil{},westUntil{};
    bool walkway(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) {
        if (p.x<2054 || p.x>2076 || p.z<2076 || p.z>2116 || p.y<1037 || p.y>1049) {
            descentUntil=westUntil=0;
            return false;
        }
        if (p.y>=1042 && p.z>=2103) descentUntil=now+1800;
        if (now<descentUntil && p.x>=2065 && p.y<=1040 && p.z<=2095) {
            westUntil=now+920;
            descentUntil=0;
        }
        if (now>=westUntil) return false;
        gate=p.z<2085 ? Location{2069,1038,2088} : Location{2052,1038,2089};
        if (clear(gate) && low(gate)) return true;
        gate={2061,1038,2089};
        return p.x>2065 && clear(gate) && low(gate);
    }
    unsigned kitExitUntil{};
    bool kitExit(unsigned now,Location p,const Passage& clear,const Passage& low,Location& gate) const {
        if (now>=kitExitUntil || std::abs(p.y-944)>1 || p.x<2031 || p.x>2063 ||
            p.z<1464 || p.z>1477) return false;
        // Westbound arrivals continue north instead of retracing the entire east hall.
        if (now<exitUntil && incoming.x>pickup.x+7) {
            gate=p.x>2038 ? Location{2036,944,1471} : Location{2036,944,1454};
            return clear(gate) && low(gate);
        }
        gate=p.z<1470 && p.x<2040 ? Location{2037,944,1472} : p.x<2054 ? Location{2059,944,1473} : Location{2073,944,1478};
        return clear(gate) && low(gate);
    }
    // Clear the kit corner before taking the last leg east (184408).
    static bool kitTurn(Location p,const Item& goal,const Passage& clear,const Passage& low,Location& gate) {
        if (!goal.id || !supplies(Need::health,goal.type) || std::abs(p.y-944)>1 ||
            p.x<2031 || p.x>2039 || p.z<1464 || p.z>=1470 || goal.p.x<2043 ||
            goal.p.z<1467 || goal.p.z>1475 || p.range(goal.p)>18) return false;
        gate={2036,944,1472};
        return clear(gate) && low(gate);
    }
    unsigned laneUntil{},laneGoal{};
    static bool northTurn(Location p,float yaw,const Passage& clear,const Passage& low,Location& gate) {
        if (std::abs(p.y-944)>1 || p.x<2105 || p.x>2115 || p.z<1568 || p.z>1586 ||
            std::cos(yaw*.017453293f)>-.35f) return false;
        gate=p.x<2110 && p.z>=1579 ? Location{2113,944,1581} : Location{2111,944,1565};
        return clear(gate) && low(gate);
    }
    float laneYaw{};
    bool throughLane(unsigned now,Location p,float yaw,unsigned goal,const Passage& clear,const Passage& low,Location& gate) {
        if (goal && goal==laneGoal && now<laneUntil && lowerLane(p,laneYaw,clear,low,gate)) return true;
        if (!lowerLane(p,yaw,clear,low,gate)) return false;
        laneUntil=now+480;
        laneYaw=yaw;
        laneGoal=goal;
        return true;
    }
    // Keep through traffic centered between the DM2 lower corridor walls.
    static bool lowerLane(Location p,float yaw,const Passage& clear,const Passage& low,Location& gate) {
        if (std::abs(p.y-944)>1 || p.x<2062 || p.x>2108 || p.z<1530 || p.z>1542) return false;
        float east=std::sin(yaw*.017453293f);
        if (std::abs(east)<.55f) return false;
        gate={p.x+(east>0 ? 11.f : -11.f),944,1536};
        return clear(gate) && low(gate);
    }
    // DM6 actor 1 cleared this four-unit lip eastbound in 215404.
    unsigned ledgeUntil{},ledgeRetry{};
    bool eastLedge(unsigned now,Location p,bool recovering,const Passage& clear,const Passage& low,
                   Location& gate,bool& jump) {
        if (p.x<2124 || p.x>2142 || p.y<1011 || p.y>1018 || p.z<1899 || p.z>1911) return false;
        if (now>=ledgeUntil && (!recovering || p.x>2130 || now<ledgeRetry)) return false;
        gate=p.x<2133 ? Location{2137,1016,1905} : Location{2147,1012,1901};
        if (!clear(gate) || (p.y>=1015 && !low(gate))) return false;
        if (now>=ledgeUntil) {
            ledgeUntil=now+1200;
            ledgeRetry=now+2200;
        }
        jump=p.y<1015 && p.x<=2130 && now+950<ledgeUntil;
        return true;
    }
    // DM6 east passage. Keep the body off the inside wall until past the corner.
    static bool eastLane(Location p,float yaw,const Passage& clear,const Passage& low,Location& gate) {
        if (p.x<2152 || p.x>=2159 || std::abs(p.y-1012)>1 || p.z<2037 || p.z>2059) return false;
        float forward=std::cos(yaw*.017453293f);
        if (std::abs(forward)<.35f) return false;
        gate={2162,1012,p.z+(forward>0 ? 10.f : -10.f)};
        return clear(gate) && low(gate);
    }
    unsigned upperUntil{},upperProgress{},upperRetry{};
    Location upperSample{};
    bool upperExit(unsigned now,Location p,bool recovering,const Passage& clear,const Passage& low,Location& gate) {
        if (p.y<1054 || p.y>1063 || p.x<1936 || p.x>1988 || p.z<1955 || p.z>2006) {
            upperUntil=0;
            return false;
        }
        if (now<upperRetry) return false;
        if (recovering && (p.x<1954 || (p.x<1983 && p.z<1978)) && now>=upperUntil) {
            upperUntil=now+4400;
            upperProgress=now;
            upperSample=p;
        }
        if (now>=upperUntil) return false;
        if (p.range(upperSample)>2 || std::abs(p.y-upperSample.y)>1) {
            upperSample=p;
            upperProgress=now;
        } else if (now-upperProgress>450) {
            // A clear ray can still clip the body on the raised platform.
            upperUntil=0;
            upperRetry=now+2300;
            return false;
        }
        if (p.x<1947 && p.y<1060 && (p.z<1967 || p.z>1977)) {
            gate={1941,1060,1972};
            return clear(gate) && low(gate);
        }
        // Steer only to visible points ahead. Resume normal avoidance if blocked.
        for (auto q:{Location{1982,1056.5f,2007},Location{1982,1056.5f,1987},
                     Location{1985,1056.5f,1964.5f},Location{1963,1056.5f,1965},
                     Location{1952,1057,1967},Location{1943,1056.5f,1964}}) {
            // Stay inside the narrow east lane until the body clears the lip.
            if (p.x<1981 && q.z>1970) continue;
            if (q.x<p.x-3 || (p.x>=1981 && q.z<p.z) || p.range(q)<1.5f ||
                !clear(q) || !low(q)) continue;
            gate=q;
            return true;
        }
        return false;
    }
    Ladder ladder;
    unsigned next{},lootUntil{},exploreUntil{};
    unsigned rocketUntil{};
    unsigned pocketUntil{},pocketRetry{};
    bool ammoExit{};
    // Follow the lower health and ammo exits observed in 174551.
    bool lowerExit(unsigned now,Location p,bool recentAmmo,const Passage& clear,const Passage& low,Location& q) {
        const bool ammo=std::abs(p.y-1056)<1 && p.x>=2614 && p.x<2640 && p.z>=1345 && p.z<1381;
        const bool corner=std::abs(p.y-1057)<1 && p.x>=2502 && p.x<2518 && p.z>=1394 && p.z<1418;
        if (now>=pocketUntil) {
            if (now<pocketRetry || !((corner && p.z<1406) || (ammo && recentAmmo && p.z<1359)))
                return false;
            ammoExit=ammo;
            pocketUntil=now+1650;
            pocketRetry=now+3600;
        }
        if (ammoExit!=ammo || (!ammo && !corner)) { pocketUntil=0; return false; }
        if (ammo) q=p.z<1363 ? Location{2630,1056,1367} : Location{2631,1056,1385};
        else q=p.z<1406 ? Location{2506,1057,1408} : Location{2513,1057,1420};
        if (clear(q) && low(q)) return true;
        pocketUntil=0;
        return false;
    }
    // Follow the upper lane from 125818 past the gap above the inbound path.
    bool rocketExit(unsigned now,Location p,float yaw,const Passage& clear,Steering& cmd) {
        if (now>=rocketUntil || p.x<2518 || p.x>2592 || p.z<1434 || p.z>1447 ||
            std::abs(p.y-1064)>1) { rocketUntil=0; return false; }
        Location q{(std::max)(2512.f,p.x-16),1064,1441};
        if (!clear(q)) { rocketUntil=0; return false; }
        cmd={1,std::remainder(aimAt(p,q).yaw-yaw,360.f),"rocketExit"};
        return true;
    }
    // Finish the narrow south bend before accepting another optional destination.
    int rampStep{},rampDirection{};
    // Stay outside the inside lip at (2279,1671). See 140625 and 121637.
    bool southGate(Location p,const Passage& clear,const Passage& low,Location& gate) const {
        if (!rampDirection || p.y<995 || p.y>1002 || p.x<2260 || p.x>2293 ||
            p.z<1660 || p.z>1695) return false;
        if (rampDirection>0) {
            if (rampStep==17) gate={2276,998,1685};
            else if (rampStep==18) gate=p.z>1677 && p.x<2284 ?
                Location{2285,998,1675} : Location{2288,1000,1665};
            else return false;
        } else {
            if (rampStep==17) gate=p.z<1673 ? Location{2285,998,1676} : Location{2275,998,1684};
            else if (rampStep==16) gate={2266,996,1692};
            else return false;
        }
        return p.range(gate)>2 && clear(gate) && low(gate);
    }
    unsigned rampDeadline{},retryBend{};
    void failedRoute(unsigned now,Location p) {
        rememberCorner(now,p);
        if (rampDirection) retryBend=now+8000;
        rampDirection=0;
        climb.clear();
        explore(now);
        exploreUntil=now+2600;
    }
    bool crossing(unsigned now) const {
        return (rampDirection && now<rampDeadline) ||
               (!climb.empty() && now-progress<=1600);
    }
    bool onBend(unsigned now,Location p,float yaw,Steering& cmd) {
        const auto& lane=Waypoints::southRamp;
        if (rampDirection && (now>=rampDeadline || p.range(lane[rampStep])>30 ||
                             std::abs(p.y-lane[rampStep].y)>6)) {
            rampDirection=0;
            return false;
        }
        if (!rampDirection) {
            if (now<retryBend || avoidCorner(now,p)) return false;
            if (p.z<1628 || p.y<982 || p.y>1004) return false;
            float best=15;
            int nearIndex=0;
            for (int i=9;i<=19;++i) {
                float d=p.range(lane[i]);
                if (d<best && std::abs(p.y-lane[i].y)<4) { best=d; nearIndex=i; }
            }
            if (!nearIndex) return false;
            auto next=lane[nearIndex+1],prev=lane[nearIndex-1];
            float along=aimAt(prev,next).yaw;
            int direction=std::abs(std::remainder(yaw-along,360.f))<90 ? 1 : -1;
            if ((nearIndex==9 && direction<0) || (nearIndex==19 && direction>0)) return false;
            rampDirection=direction;
            rampStep=nearIndex;
            auto target=lane[nearIndex+rampDirection];
            if (avoidCorner(now,target)) {
                rampDirection=0;
                return false;
            }
            if (p.range(target)<lane[nearIndex].range(target) && best<10) rampStep+=rampDirection;
            rampDeadline=now+12000;
        }
        while (p.range(lane[rampStep])<5) {
            rampStep+=rampDirection;
            if (rampStep<8 || rampStep>20) {
                rampDirection=0;
                explore(now);
                exploreUntil=now+1500;
                return false;
            }
        }
        cmd={1,std::remainder(aimAt(p,lane[rampStep]).yaw-yaw,360.f),"bend"};
        return true;
    }
    Location prior{};
    float heading{};
    std::vector<Location> climb;
    unsigned step{},lastUpper{},lastWest{},progress{};
    float bestRange{};
    // Leave the lower maze periodically even if it still contains useful items.
    unsigned shaftSkip=0;
    bool toShaft(unsigned now,Location p,float yaw,const Waypoints& graph,Steering& cmd,const Passage& clear) {
        if (std::abs(p.y-976)>2 || now<ladder.retry) { climb.clear(); return false; }
        if (climb.empty()) {
            climb=graph.path(p,Ladder::entry,clear,this,now);
            if (climb.empty() || climb.back().range(Ladder::entry)>24) {
                climb.clear();
                ladder.retry=now+1200;
                return false;
            }
            step=0;
            progress=now;
            bestRange=1e9f;
        }
        while (step<climb.size() && p.range(climb[step])<5) {
            ++step;
            bestRange=1e9f;
        }
        if (step>=climb.size() || now-progress>1400) {
            climb.clear();
            ladder.retry=now+3000;
            return false;
        }
        if (now>=shaftSkip) {
            shaftSkip=now+150;
            auto next=graph.shortcut(now,p,climb,step,clear);
            if (next>step) { step=next; bestRange=1e9f; }
        }
        auto q=climb[step];
        if (p.range(q)<bestRange-1) { bestRange=p.range(q); progress=now; }
        cmd={1,std::remainder(aimAt(p,q).yaw-yaw,360.f),nullptr};
        return true;
    }
    bool ascend(unsigned now,Location p,float yaw,const Waypoints& graph,Steering& cmd,bool hunt=false,const Passage& clear={}) {
        if (p.y>=1003) lastUpper=now;
        if (p.y>=1022) lastWest=now;
        if (climb.empty() && now-lastUpper>=(hunt?20000u:45000u) && p.y<986 &&
            p.range({2216,980,1516})<48) {
            climb=graph.path(p,{2296,1004,1632},clear,this,now);
            step=0;
            bestRange=1e9f;
            progress=lastUpper=now;
        } else if (hunt && climb.empty() && now-lastWest>=35000 &&
                   std::abs(p.y-1004)<3 && p.range({2221,1004,1596})<65) {
            // Sweep the western upper hall even when ammo and health are full.
            climb=graph.path(p,{2048,1024,1536},clear,this,now);
            step=0;
            bestRange=1e9f;
            progress=lastWest=now;
        }
        while (step<climb.size() && p.range(climb[step])<4 && p.nearFloor(climb[step])) {
            ++step;
            bestRange=1e9f;
        }
        if (step>=climb.size() || now-progress>1600) {
            climb.clear();
            return false;
        }
        auto q=climb[step];
        float d=p.range(q);
        if (d<bestRange-1) { progress=now; bestRange=d; }
        cmd={1,std::remainder(std::atan2(q.x-p.x,q.z-p.z)*57.2957795f-yaw,360.f),nullptr};
        return true;
    }
    void explore(unsigned now) {
        lootUntil=0;
        exploreUntil=now+20000;
        next=0;
    }
    // Sample open corridors, penalizing recently visited stretches on this floor.
    template<class Clear>
    Steering walk(unsigned now,Location p,float yaw,Clear clear,const Waypoints* survey=nullptr) {
        if (now<next) return {1,std::remainder(heading-yaw,360.f),nullptr};
        const bool stuck=next && prior.range(p)<3;
        prior=p;
        remember(p);
        next=now+340;
        float best=-1e9f;
        heading=yaw+150;
        for (int i=0;i<16;++i) {
            float turn=22.5f*i;
            float rad=(yaw+turn)*0.017453293f;
            float dx=std::sin(rad),dz=std::cos(rad);
            float value=std::cos(turn*0.017453293f)*(stuck ? -12.f : 14.f);
            float cost=0;
            bool open=false;
            unsigned repeats=0;
            if (!stuck) value+=22*alignment(p,{p.x+16*dx,p.y,p.z+16*dz});
            for (float d:{9.f,18.f,30.f,44.f}) {
                Location q{p.x+d*dx,p.y,p.z+d*dz};
                if (!clear(q)) break;
                open=true;
                value+=12;
                if (survey && d<=18 && survey->risky(now,p,q)) cost=100;
                if (survey && d>=30 && !survey->explored(q)) value+=7;
                float visited=overlap(q);
                if (d>=18 && visited>.35f) ++repeats;
                cost=(std::max)(cost,visited*(d<10 ? 24.f : 46.f));
                if (d>=18 && avoidCorner(now,q) && !avoidCorner(now,p)) cost=125;
            }
            // A single intersection is fine. Following the old corridor is costly.
            if (!stuck && survey) cost+=110*backtrack(now,p,{p.x+18*dx,p.y,p.z+18*dz});
            if (repeats>=2) cost+=survey ? 32.f : 18.f;
            if (survey && closesArc(p,{p.x+18*dx,p.y,p.z+18*dz})) cost+=75;
            if (open && value-cost>best) { best=value-cost; heading=yaw+turn; }
        }
        return {1,std::remainder(heading-yaw,360.f),"patrol"};
    }
};
}
