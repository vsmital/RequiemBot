#pragma once
#include "pickups.h"
#include <queue>
#include <functional>

namespace requiem {
struct Inventory {
    unsigned hp{},armor{},weapons{};
    std::array<unsigned,5> ammo{},limit{};
    static int slot(unsigned t) {
        constexpr int slots[]={2,1,4,3};
        return t==7 ? 0 : t>=24 && t<=27 ? slots[t-24] : -1;
    }
    static unsigned bit(unsigned t) {
        return t>=12 && t<=19 ? 1u<<(std::min)(7u,t-11) : 0;
    }
    static const char* category(unsigned t) {
        if (bit(t)) return "weapon";
        if (slot(t)>=0) return "ammo";
        if (t==2 || t==6) return "armor";
        return t==4 || t==11 ? "health" : nullptr;
    }
    unsigned value(unsigned t) const {
        if (bit(t)) return weapons & bit(t);
        if (slot(t)>=0) return ammo[slot(t)];
        return t==2 || t==6 ? armor : hp;
    }
    float priority(unsigned t) const {
        if (t==4 || t==11) return hp<45 ? 170.f : 35.f;
        if (t==13 || t==16) return t==13 ? 105.f : 100.f;
        if (t==7) return ammo[0]<25 ? 125.f : 10.f;
        if (t==24) return (weapons&32) && ammo[2]<4 ? 115.f : 5.f;
        if (t==2 || t==6) return armor<40 ? 45.f : 15.f;
        return -1000.f;
    }
    bool wants(unsigned t) const {
        if (bit(t)) return !value(t);
        if (slot(t)>=0) return value(t)<limit[slot(t)];
        if (t==2 || t==6) return armor<(t==2 ? 100u : 200u);
        return (t==4 || t==11) && hp<100;
    }
};

enum class Need { none, health, bullets, rockets };
inline Need resupply(const Inventory& inv,bool contact) {
    if (!inv.hp) return Need::none;
    if (inv.hp<=(contact ? 55u : 75u)) return Need::health;
    if ((inv.weapons&6) && inv.ammo[0]<=35 && inv.wants(7)) return Need::bullets;
    if ((inv.weapons&32) && inv.ammo[2]<=3 && inv.wants(24)) return Need::rockets;
    if (!contact && (inv.weapons&6) && inv.ammo[0]<=90 && inv.wants(7)) return Need::bullets;
    return Need::none;
}
// Keep routine replenishment local. Allow longer approaches around the shaft.
inline float supplyLimit(Need need,const Inventory& inv,bool shaft=false) {
    if ((need==Need::health && inv.hp<=55) ||
        (need==Need::bullets && inv.ammo[0]<=35) ||
        (need==Need::rockets && !inv.ammo[2])) return 190.f;
    return shaft ? 150.f : 100.f;
}
inline bool supplies(Need need,unsigned type) {
    return need==Need::none || (need==Need::health && (type==4 || type==11)) ||
           (need==Need::bullets && type==7) || (need==Need::rockets && type==24);
}
inline unsigned routeMask(float delta) {
    constexpr unsigned keys[]={1,33,32,34,2,18,16,17};
    return keys[int(std::round(std::remainder(delta,360.f)/45.f)+8)&7];
}

using Passage=std::function<bool(Location)>;
// Distance-spaced samples keep short reversals distinct from a later visit.
struct RecentTrail {
    unsigned exitUntil{};
    Location pickup{},incoming{};
    void collected(unsigned now,Location p) {
        exitUntil=0;
        for (unsigned j=0;j<count && j<5;++j) {
            auto a=trail[(count-1-j)%trail.size()];
            if (!p.nearFloor(a) || a.range(p)>32) break;
            if (a.range(p)<10) continue;
            pickup=p;
            incoming=a;
            exitUntil=now+2100;
            break;
        }
    }
    float backtrack(unsigned now,Location p,Location q) const {
        if (now>=exitUntil || !p.nearFloor(pickup) || p.range(pickup)>38 ||
            !p.nearFloor(q) || p.range(q)<1) return 0;
        const float dot=(q.x-p.x)*(incoming.x-pickup.x)+(q.z-p.z)*(incoming.z-pickup.z);
        return (std::max)(0.f,dot/(p.range(q)*pickup.range(incoming)));
    }
    bool reversesExit(unsigned now,Location p,Location q) const {
        return p.range(q)>12 && backtrack(now,p,q)>.55f;
    }
    bool doublesBack(unsigned now,Location p,Location q) const {
        return p.range(q)>16 && p.nearFloor(q) && (reversesExit(now,p,q) ||
               (alignment(p,q)<-.55f && retrace(p,q)>.55f));
    }
    struct Corner { Location p; unsigned until{}; };
    std::array<Corner,8> corners{};
    bool avoidCorner(unsigned now,Location q) const {
        for (auto& c:corners)
            if (now<c.until && std::abs(c.p.y-q.y)<4 && c.p.range(q)<15) return true;
        return false;
    }
    void rememberCorner(unsigned now,Location p) {
        auto* oldest=&corners.front();
        for (auto& c:corners) {
            if (now<c.until && std::abs(c.p.y-p.y)<4 && c.p.range(p)<15) {
                c.until=now+45000;
                return;
            }
            if (c.until<oldest->until) oldest=&c;
        }
        *oldest={p,now+25000};
    }
    std::array<Location,32> trail{};
    unsigned count{};
    void remember(Location p) {
        if (count && trail[(count-1)%trail.size()].range(p)<6) return;
        trail[count++%trail.size()]=p;
    }
    // A single busy intersection should never accumulate unlimited cost.
    float overlap(Location q) const {
        float worst=0;
        for (unsigned j=2;j<count && j<trail.size();++j) {
            const Location a=trail[(count-1-j)%trail.size()];
            if (std::abs(a.y-q.y)>3) continue;
            const float dx=a.x-q.x,dz=a.z-q.z;
            float proximity=1-(dx*dx+dz*dz)/144.f;
            worst=(std::max)(worst,proximity*(j<16 ? 1.f : .4f));
        }
        return worst;
    }
    // Measure actual travel across several samples, independent of aim and strafe.
    float alignment(Location p,Location q) const {
        float distance=p.range(q);
        if (distance<1) return 0;
        for (unsigned j=0;j<count && j<4;++j) {
            auto a=trail[(count-1-j)%trail.size()];
            float span=a.range(p);
            if (span>28 || std::abs(a.y-p.y)>4) break;
            if (span>=10) return ((p.x-a.x)*(q.x-p.x)+(p.z-a.z)*(q.z-p.z))/(span*distance);
        }
        return 0;
    }
    // A broad bend can rejoin a previous corridor without reversing direction.
    bool closesArc(Location p,Location q) const {
        const float d=p.range(q);
        if (d<6 || !p.nearFloor(q)) return false;
        const float x=(q.x-p.x)/d,z=(q.z-p.z)/d;
        bool outside=false;
        for (unsigned j=0;j<count && j<16;++j) {
            auto a=trail[(count-1-j)%trail.size()];
            if (!p.nearFloor(a)) break;
            float dx=a.x-p.x,dz=a.z-p.z,forward=dx*x+dz*z;
            float side=std::abs(dx*z-dz*x);
            if (outside && forward>7 && forward<22 && side<7) return true;
            outside|=side>15;
        }
        return false;
    }
    float retrace(Location p,Location q) const {
        const float d=p.range(q);
        if (d<6 || !p.nearFloor(q)) return 0;
        auto at=[&](float distance) {
            const float t=(std::min)(1.f,distance/d);
            return overlap({p.x+t*(q.x-p.x),p.y+t*(q.y-p.y),p.z+t*(q.z-p.z)});
        };
        return .6f*at(15)+.4f*at(29);
    }
};

struct Waypoints {
    struct Node { Location p; std::vector<unsigned> links; };
    std::vector<Node> nodes;
    unsigned last=~0u;
    // Failures are directional and expire in match time. Never poison a saved map.
    struct Failure { Location from,to; unsigned until{}; };
    std::array<Failure,16> failures{};
    static bool matches(const Failure& f,Location a,Location b) {
        return std::abs(f.from.y-a.y)<3 && std::abs(f.to.y-b.y)<3 &&
            f.from.range(a)<10 && f.to.range(b)<10 &&
            (b.x-a.x)*(f.to.x-f.from.x)+(b.z-a.z)*(f.to.z-f.from.z)>0;
    }
    unsigned failCount=0,cornerCount=0;
    void cornerFailure(unsigned now,Location p,Location ahead) {
        ++cornerCount;
        failed(now,p,ahead);
    }
    mutable unsigned riskHits=0;
    void failed(unsigned now,Location a,Location b) {
        if (a.range(b)<2) return;
        ++failCount;
        auto slot=&failures.front();
        for (auto& f:failures) {
            if (f.until>now && matches(f,a,b)) { f.until=now+45000; return; }
            if (f.until<slot->until) slot=&f;
        }
        *slot={a,b,now+18000};
    }
    bool risky(unsigned now,Location a,Location b) const {
        for (auto& f:failures) if (f.until>now && matches(f,a,b)) { ++riskHits; return true; }
        return false;
    }
    unsigned shortcut(unsigned now,Location p,const std::vector<Location>& path,unsigned index,
                      const Passage& clear,const RecentTrail* trail=nullptr) const {
        if (!clear || index>=path.size()) return index;
        unsigned end=index;
        while (end<path.size() && end<index+7 && std::abs(path[end].y-p.y)<1 &&
               p.range(path[end])<34) ++end;
        while (end>index+1) {
            auto dest=path[--end];
            float d=p.range(dest);
            if (trail && trail->alignment(p,dest)<-.25f && trail->retrace(p,dest)>.5f) continue;
            if (d<6 || risky(now,p,dest) || !clear(dest)) continue;
            float x=2.6f*(dest.z-p.z)/d,z=2.6f*(p.x-dest.x)/d;
            if (!clear({dest.x+x,dest.y,dest.z+z}) || !clear({dest.x-x,dest.y,dest.z-z})) continue;
            return end;
        }
        return index;
    }
    bool explored(Location q) const {
        for (auto& n:nodes)
            if (std::abs(n.p.y-q.y)<3 && std::abs(n.p.x-q.x)<11 && n.p.range(q)<11) return true;
        return false;
    }
    void connect(unsigned a,unsigned b) {
        auto& edges=nodes[a].links;
        if (std::find(edges.begin(),edges.end(),b)==edges.end()) edges.push_back(b);
    }
    void visit(Location p) {
        if (last<nodes.size() && nodes[last].p.range(p)<6 &&
            std::abs(nodes[last].p.y-p.y)<3) return;
        unsigned i=0;
        while (i<nodes.size() && (nodes[i].p.range(p)>2 || std::abs(nodes[i].p.y-p.y)>1)) ++i;
        if (i==nodes.size()) {
            if (i>=512) { last=~0u; return; }
            nodes.push_back({p,{}});
        }
        if (last<nodes.size() && i!=last) {
            auto a=nodes[last].p;
            float dx=a.range(p),dy=std::abs(a.y-p.y);
            // Only infer reverse links for gentle slopes.
            if (dx<=18 && dy<=dx*.5f+1) {
                connect(last,i);
                connect(i,last);
            }
        }
        last=i;
    }
    // Sampled DM1 trail from 20261220-210227, including the western ramp.
    void seed() {
        constexpr Location trail[]={
            {2048,1024,1536},{2048,1024,1550},{2048,1024,1565},{2048,1024,1580},
            {2048,1024,1596},{2065,1024,1596},{2080,1024,1596},{2095,1024,1595},
            {2102,1024,1595},{2110,1022.62f,1594},{2118,1020.5f,1594},{2133,1016,1593},
            {2149,1012.25f,1592},{2163,1008.38f,1588},{2177,1004.38f,1588},
            {2190,1004,1596},{2202,1004,1588},{2215,1004,1592},{2221,1004,1596},
            {2229,1004,1583},{2234,1004,1568},{2240,1004,1553},{2245,1004,1537},
            {2253,1004,1526}
        };
        for (auto p:trail) visit(p);
        last=~0u;
        // The wall north of 450 opens near x=2230 (211554 return trip).
        for (auto p:{Location{2229,1004,1583},Location{2225,1004,1574},
                     Location{2224,1004,1566},Location{2228,1004,1557},
                     Location{2228,1004,1545},Location{2212,1004,1543},
                     Location{2205,1004,1541},Location{2203,1004,1525},Location{2200,1004,1512}})
            visit(p);
        last=~0u;
        // Separate lower corridor and health branch from 20261220-210926.
        constexpr Location lower[]={
            {2488,980,1380},{2476,980,1376},{2461,980,1373},{2449,980,1378},
            {2437,980,1381},{2428,980,1384},{2416,981,1391},{2415,982,1402},
            {2415,980,1413},{2416,980,1429},{2416,980,1443},{2424,980,1450},
            {2416,980,1463},{2405,980,1471},{2396,980,1476},{2387,984,1477},
            {2383,984,1475},{2371,984,1481},{2357,984,1485},{2350,984,1494},
            {2347,984,1507},{2344,984,1517},{2331,984,1518},{2321,984,1517},
            {2307,982,1517},{2294,980,1516},{2284,980,1515},{2271,980,1515},
            {2260,980,1515},{2249,980,1516}
        };
        for (auto p:lower) visit(p);
        // 211259 dropped from the armor platform to the lower corridor.
        // Only the descent is traversable on this evidence.
        last=~0u;
        visit({2375,1004,1431});
        visit({2375,1004,1443});
        visit({2375,1004,1454});
        visit({2376,1004,1467});
        visit({2389,1004,1474});
        visit({2399,1002,1474});
        unsigned lip=last;
        last=~0u;
        visit({2411,980,1474});
        connect(lip,last);
        visit({2405,980,1471});
        last=~0u;
        for (auto p:{Location{2350,984,1494},Location{2349,984,1477},
                     Location{2346,984,1466},Location{2344,984,1453},Location{2341,984,1438}})
            visit(p);
        last=~0u;
    }
    // Both directions observed in 213943. Split long sample intervals for visit().
    inline static constexpr Location southRamp[]={
            {2257,980,1512},{2253,980,1531},{2240,980,1540},{2224,980,1543},
            {2206,982,1546},{2201,982,1564},{2199,984,1582},{2202,984,1599},
            {2203,984,1618},{2195,984,1631},{2194,986,1647},{2198,988,1657},
            {2201,990,1672},{2213,990,1685},{2230,992,1696},{2245,994,1696},
            {2266,996,1692},{2275,998,1683},{2287,1000,1665},{2293,1002,1650},
            {2296,1004,1632},{2302,1004,1615},{2296,1004,1602},{2283,1004,1599},
            {2263,1004,1595},{2247,1004,1593},{2221,1004,1596}
    };
    void seedSouthRamp() {
        last=~0u;
        Location a=southRamp[0];
        for (auto b:southRamp) {
            if (a.range(b)>16) visit({(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2});
            visit(b);
            a=b;
        }
        last=~0u;
    }
    // Attach endpoints on the same elevation only. No links across unobserved floors.
    struct Routes {
        std::vector<float> cost;
        std::vector<unsigned> prev;
    };
    // Penalize hairpins in the actual path, including the final unlinked leg.
    static float reversalCost(Location start,const std::vector<Location>& path,Location goal) {
        float cost=0;
        Location a=start,b=start;
        auto leg=[&](Location c) {
            float u=a.range(b),v=b.range(c);
            if (v<2) return;
            if (u>=2 && a.nearFloor(b) && b.nearFloor(c)) {
                float dot=(b.x-a.x)*(c.x-b.x)+(b.z-a.z)*(c.z-b.z);
                cost+=36.f*(std::max)(0.f,-.25f-dot/(u*v));
            }
            a=b;
            b=c;
        };
        for (auto node:path) leg(node);
        leg(goal);
        return (std::min)(60.f,cost);
    }
    static float dropPenalty(Location from,Location lip,Location landing) {
        if (lip.y-landing.y<32) return 0;
        // A landing behind the lip may be reachable only after falling and turning.
        float dot=(lip.x-from.x)*(landing.x-lip.x)+(lip.z-from.z)*(landing.z-lip.z);
        return (lip.range(landing)<5 || dot<0) ? 75.f : 0.f;
    }
    Routes routes(Location p,const Passage& clear,const RecentTrail* recent,unsigned now,
                  bool deepDrops=false) const {
        const auto n=unsigned(nodes.size());
        Routes tree{std::vector<float>(n,1e9f),std::vector<unsigned>(n,n)};
        auto& cost=tree.cost;
        auto& prev=tree.prev;
        std::vector<float> penalty(n);
        using Pair=std::pair<float,unsigned>;
        std::priority_queue<Pair,std::vector<Pair>,std::greater<Pair>> open;
        for (unsigned i=0;i<n;++i) {
            auto a=nodes[i].p;
            float distance=a.range(p);
            if (recent && distance>7) {
                penalty[i]=recent->avoidCorner(now,a) ? 32.f : 0.f;
                if (distance<55) penalty[i]+=12*recent->overlap(a);
            }
            if (std::abs(a.y-p.y)>=3 || distance>=64) continue;
            if (clear && distance>=3 && !clear(a)) continue;
            float entry=1.5f*distance+penalty[i];
            if (risky(now,p,a)) entry+=90;
            if (recent && distance>14) entry+=23*recent->retrace(p,a);
            open.emplace(cost[i]=entry,i);
        }
        while (!open.empty()) {
            auto [d,i]=open.top();
            open.pop();
            if (cost[i]<d) continue;
            auto a=nodes[i].p;
            for (auto j:nodes[i].links) {
                float alt=d+a.range(nodes[j].p)+penalty[j];
                if (deepDrops) alt+=dropPenalty(prev[i]<n ? nodes[prev[i]].p : p,a,nodes[j].p);
                if (alt<cost[j] && risky(now,a,nodes[j].p)) alt+=90;
                if (alt<cost[j]) {
                    prev[j]=i;
                    open.emplace(cost[j]=alt,j);
                }
            }
        }
        return tree;
    }
    std::vector<Location> pathFrom(const Routes& tree,Location q) const {
        const auto n=unsigned(nodes.size());
        unsigned end=n;
        float best=1e9f;
        for (unsigned i=0;i<n;++i) {
            auto a=nodes[i].p;
            if (tree.cost[i]>=best || std::abs(a.y-q.y)>=3) continue;
            float gap=a.range(q);
            if (gap<72 && tree.cost[i]+3*gap<best) {
                best=tree.cost[i]+3*gap;
                end=i;
            }
        }
        std::vector<Location> result;
        for (;end!=n;end=tree.prev[end]) result.push_back(nodes[end].p);
        std::reverse(result.begin(),result.end());
        return result;
    }
    std::vector<Location> path(Location p,Location q,const Passage& clear={},
                               const RecentTrail* recent=nullptr,unsigned now=0) const {
        return pathFrom(routes(p,clear,recent,now),q);
    }
};

struct GearRoute {
    Waypoints graph;
    Waypoints* shared{};
    bool deepDrops{},dm1{},dm5{},scout{},dm2{},dm6{};
    unsigned contactAt{},rallyCheck{},rallyUntil{};
    Location rallyPoint{};
    // The lower central lane connects the rifle and rocket supplies on DM6.
    static constexpr Location hub{2040,1012,1958};
    bool quiet(unsigned now) const { return dm6 && now-contactAt>=4000; }
    bool rally(unsigned now,Location p,const Passage& clear,const Passage& low,const RecentTrail& recent) {
        if (!shared || !quiet(now) || p.range(hub)<20 || goal.id) return false;
        // Keep the same connector while it is ahead and clear. Refresh
        // before reaching it so patrol does not take a turn between legs.
        if (now<rallyUntil) {
            if (p.range(rallyPoint)>7 && std::abs(rallyPoint.y-p.y)<6 &&
                !recent.doublesBack(now,p,rallyPoint) && clear(rallyPoint) && low(rallyPoint)) return true;
            rallyCheck=rallyUntil=0;
        }
        if (now>=rallyCheck) {
            rallyCheck=now+450;
            rallyUntil=0;
            auto tree=shared->routes(p,clear,&recent,now);
            auto route=shared->pathFrom(tree,hub);
            if (route.empty() || route.back().range(hub)+10>p.range(hub)) return false;
            for (auto q:route) {
                if (p.range(q)>40 || std::abs(q.y-p.y)>6) break;
                // A short connector can point back down a corridor we just left.
                if (q.range(hub)>p.range(hub)+4 || recent.closesArc(p,q) ||
                    (recent.overlap(q)>.45f && recent.alignment(p,q)<0)) continue;
                if (p.range(q)<=7 || shared->risky(now,p,q) || recent.doublesBack(now,p,q) ||
                    recent.avoidCorner(now,q) || !clear(q) || !low(q)) continue;
                rallyPoint=q;
                rallyUntil=now+720;
            }
        }
        return now<rallyUntil;
    }
    // Nearby kits can raise HP above 100. Only build a reserve at close range.
    bool wantedHere(const Inventory& inv,const Item& i,Location p) const {
        return inv.wants(i.type) || ((dm1 || dm5 || scout) && inv.hp<(scout && p.range(i.p)<=(dm6 ? 26 : 18) ? 180u : 140u) && supplies(Need::health,i.type) &&
            std::abs(p.y-i.p.y)<2 && p.range(i.p)<=(dm6 ? 46 : scout ? 26 : 18));
    }
    // Keep optional ammo trips local when the graph winds through other rooms.
    bool longTopUp(Need need,unsigned type,float distance,size_t hops) const {
        return dm6 && need==Need::none && (type==7 || type==24) && hops>=15 && distance>110;
    }
    // DM6 rifle 508 sits above the room. Rifle 497 is behind the east wall
    // from the south, but reachable along the cross corridor (205243).
    bool blockedRifle(Location p,const Item& i) const {
        return dm6 && i.type==13 && ((i.id==508 && p.y<1059) ||
               (i.id==497 && p.z<1975 && p.x>2120 && p.y<1020));
    }
    // DM1 west lip. Once below the shelf the short uphill leg is unreachable.
    bool belowShelf(Location p,Location target) const {
        return dm1 && p.x>=2058 && p.x<=2069 && p.z>=1427 && p.z<=1442 &&
               std::abs(p.y-1004)<2 && target.y>=1023 && target.x>p.x && p.range(target)<60;
    }
    const Waypoints& network() const { return shared ? *shared : graph; }
    void visit(Location p) { if (!shared) graph.visit(p); }
    std::vector<Location> path;
    unsigned skipAt{};
    void failed(unsigned now,Location p) {
        if (shared && goal.id) shared->failed(now,p,index<path.size()?path[index]:goal.p);
    }
    struct Delay { Location p; unsigned until; };
    std::vector<Delay> delays;
    Item goal{};
    Inventory prior{};
    unsigned index{},gain{},fails{},until{},hits{},before{},after{},started{};
    float best{};
    Location bypass{};
    Roam roam;
    bool crossed{};
    GearRoute() { graph.seed(); }
    // A combat interruption clears the goal but should not restart a long trip
    // from the same corridor. Allow another approach after meaningful progress.
    struct Attempt { unsigned id,at; float distance; };
    std::array<Attempt,12> attempts{};
    unsigned cursor{};
    bool retrying(unsigned now,Location p,const Item& item) const {
        float d=p.range(item.p);
        if (d<=32 && p.nearFloor(item.p)) return false;
        for (unsigned j=0;j<attempts.size();++j) {
            const auto& a=attempts[(cursor+attempts.size()-1-j)%attempts.size()];
            if (a.id==item.id) return now-a.at<22000 && d+25>a.distance;
        }
        return false;
    }
    bool claims(unsigned now,unsigned id) const {
        return id && goal.id==id && now-gain<900;
    }
    bool committedTo(unsigned now,Location p) const {
        return goal.id && now-started<1250 && now-gain<400 && p.range(goal.p)>16;
    }
    bool finishing(unsigned now,Location p) const {
        return goal.id && (dm6 ? std::abs(p.y-goal.p.y)<=2 : p.nearFloor(goal.p)) && p.range(goal.p)<32 &&
               now-gain<450 && now-started<8500;
    }
    // A missed item should not blacklist a different pack in the same row.
    bool delayed(unsigned now,Location p,const Item& i) const {
        for (auto& d:delays) {
            if (now>=d.until || !d.p.nearFloor(i.p) || d.p.range(i.p)>=20) continue;
            if (scout && d.p.range(i.p)>=3 && p.range(i.p)<=16 && std::abs(p.y-i.p.y)<=2) continue;
            return true;
        }
        return false;
    }
    // Rank the next leg too. Recheck availability, inventory and both probes at arrival.
    unsigned pairRetry{},secondId{},originId{};
    float continuation(unsigned now,Location from,const Item& first,const Item& next,
                       const Inventory& inv,const RecentTrail& recent) const {
        if (first.id==next.id || !next.available || next.contested ||
            std::abs(first.p.y-next.p.y)>2 || !wantedHere(inv,next,first.p) || inv.priority(next.type)<0 ||
            (next.id==lastStop && now<stopUntil) || (first.type==next.type && Inventory::bit(first.type)))
            return 0;
        const float span=first.p.range(next.p);
        if (span>36 || recent.avoidCorner(now,next.p) ||
            (span>(deepDrops ? 18 : 12) && (recent.overlap(next.p)>.65f || from.range(next.p)+5<from.range(first.p))))
            return 0;
        return 24.f-.5f*span+.08f*inv.priority(next.type);
    }
    float thirdBonus(unsigned now,const Item& first,const Item& second,const Inventory& inv,
                     const std::vector<Item>& items,const RecentTrail& recent) const {
        float bonus=0;
        for (const auto& last:items) {
            if (last.id==first.id || (Inventory::bit(first.type) && first.type==last.type) ||
                second.p.range(last.p)>(dm6 ? 30 : 24) || first.p.range(last.p)<first.p.range(second.p)+2) continue;
            bonus=(std::max)(bonus,.45f*continuation(now,first.p,second,last,inv,recent));
        }
        return bonus;
    }
    bool followUp(unsigned now,Location p,const Item& first,const Inventory& inv,
                  const std::vector<Item>& items,const RecentTrail& recent,
                  const Passage& clear,const Passage& low) {
        const bool third=now<pairRetry && first.id==secondId;
        if ((now<pairRetry && !third) || goal.id) return false;
        Item stop{};
        float bestScore=0;
        auto wanted=resupply(inv,false);
        for (const auto& i:items) {
            float d=p.range(i.p);
            if (third && (i.id==originId || d>(dm6 ? 30 : 24) || recent.reversesExit(now,p,i.p))) continue;
            if (d>((deepDrops || dm6) ? 30.f : (dm5 || scout) ? 29.f : 22.f) || std::abs(i.p.y-p.y)>2 ||
                (wanted!=Need::none && supplyLimit(wanted,inv)>=190 && !supplies(wanted,i.type)) ||
                (d>12 && recent.reversesExit(now,p,i.p)) || network().risky(now,p,i.p)) continue;
            float score=continuation(now,p,first,i,inv,recent);
            if (score<=0 || delayed(now,p,i)) continue;
            if (wanted!=Need::none && supplies(wanted,i.type)) score+=25;
            if (dm1 && supplies(Need::health,i.type)) score+=18;
            if (!dm1 && recent.doublesBack(now,p,i.p)) continue;
            if (!third) score+=thirdBonus(now,first,i,inv,items,recent);
            if (score>bestScore && clear(i.p) && low(i.p)) { stop=i; bestScore=score; }
        }
        if (!stop.id) return false;
        goal=stop;
        prior=inv;
        path.clear();
        started=gain=now;
        index=fails=until=0;
        best=1e9f;
        originId=third ? 0 : first.id;
        secondId=third ? 0 : stop.id;
        pairRetry=now+2600;
        lastStop=first.id;
        stopUntil=now+6000;
        return true;
    }
    // A short, direct pickup during a fight must not restart a long route.
    unsigned fightCheck{},fightUntil{};
    bool fightPickup(unsigned now,Location p,const Inventory& inv,const std::vector<Item>& items,
                     const Passage& clear,const Passage& low) {
        if (now<fightCheck) return false;
        fightCheck=now+(scout ? 120 : deepDrops ? 275 : dm1 ? 200 : 550);
        float bestCost=1e9f;
        Item stop{};
        for (auto& i:items) {
            float d=p.range(i.p);
            if (!i.available || d>(deepDrops ? 26 : scout ? 23 : dm1 ? 21 : 18) || std::abs(p.y-i.p.y)>(dm2 ? 3 : 2) || !wantedHere(inv,i,p) ||
                inv.priority(i.type)<0 || (i.id==lastStop && now<stopUntil) ||
                !clear(i.p) || !low(i.p)) continue;
            if (i.contested && d>12) continue;
            float cost=d-.08f*inv.priority(i.type)-(i.id==goal.id ? 8.f : 0.f);
            if (scout && d<=13) cost-=16;
            if (cost<bestCost) { stop=i; bestCost=cost; }
        }
        if (!stop.id) return false;
        goal=stop;
        prior=inv;
        lastStop=stop.id;
        stopUntil=now+6000;
        fightUntil=now+(scout ? 1350 : 950);
        started=gain=now;
        index=fails=until=0;
        best=1e9f;
        path.clear();
        return true;
    }
    // A short stop on the way to a ladder. Never chain stops indefinitely.
    unsigned nextStop{},lastStop{},stopUntil{};
    bool onWay(unsigned now,Location p,Location dest,const Inventory& inv,
               const std::vector<Item>& items,const Passage& clear) {
        nextStop=now+300;
        float bestCost=1e9f;
        Item stop{};
        for (auto& i:items) {
            float d=p.range(i.p);
            if (i.id==lastStop && now<stopUntil && d>10) continue;
            if (!i.available || d>42 || std::abs(p.y-i.p.y)>2 || !inv.wants(i.type) ||
                inv.priority(i.type)<0 || i.p.range(dest)>p.range(dest)+(d<22 ? (deepDrops ? 10 : 5) : 0) ||
                d+i.p.range(dest)>p.range(dest)+(deepDrops ? 30 : 23) ||
                network().risky(now,p,i.p) || !clear(i.p)) continue;
            if (std::any_of(delays.begin(),delays.end(),[&](auto& delay) {
                return delay.until>now && i.p.nearFloor(delay.p) && i.p.range(delay.p)<20;
            })) continue;
            float cost=d-.15f*inv.priority(i.type);
            if (cost<bestCost) { stop=i; bestCost=cost; }
        }
        if (!stop.id) return false;
        goal=stop;
        prior=inv;
        path.clear();
        started=gain=now;
        lastStop=stop.id;
        stopUntil=now+9000;
        nextStop=now+3000;
        index=fails=until=0;
        best=1e9f;
        return true;
    }
    // A failed resupply search must leave the current leg and progress timer intact.
    bool startSupply(unsigned now,Location p,float yaw,const Inventory& inv,const std::vector<Item>& items,
                     Need need,const Location* threat,const Passage& clear,const RecentTrail* recent,
                     Steering& cmd,float maxTrip=0) {
        auto candidate=*this;
        candidate.goal={};
        auto plan=candidate.step(now,p,yaw,inv,items,true,need,threat,clear,recent,maxTrip);
        if (!candidate.goal.id) return false;
        *this=std::move(candidate);
        cmd=plan;
        return true;
    }
    Steering step(unsigned now,Location p,float yaw,const Inventory& inv,const std::vector<Item>& items,
                  bool combat=false,Need need=Need::none,const Location* threat=nullptr,const Passage& clear={},
                  const RecentTrail* recent=nullptr,float maxTrip=0) {
        visit(p);
        const char* event=nullptr;
        const auto old=prior;
        prior=inv;
        if (goal.id) {
            auto it=std::find_if(items.begin(),items.end(),[&](auto& i){return i.id==goal.id;});
            before=old.value(goal.type);
            after=inv.value(goal.type);
            if (it!=items.end() && p.nearFloor(goal.p) && p.range(goal.p)<8 && after>before &&
                (!it->available || Inventory::bit(goal.type))) {
                ++hits;
                goal={};
                return {0,0,"collected"};
            }
            if (it==items.end() || !it->available || !wantedHere(inv,goal,p)) {
                goal={};
                return {0,0,"lost"};
            }
        }
        // Take a nearby item on the current leg without turning back for it.
        if (goal.id && combat && recent && clear && (need==Need::none || (shared && !threat)) &&
            (!shared || scout || need!=Need::none || !committedTo(now,p)) &&
            now-started>=(shared ? 220u : 350u) && p.range(goal.p)>(scout ? 24 : shared ? 32 : 38)) {
            Location leg=index<path.size() ? path[index] : goal.p;
            float bestRange=shared && need==Need::none ? ((dm5 || scout) ? 41.f : 33.f) : shared ? 25.f : 19.f;
            Item nearby{};
            for (auto& i:items) {
                float d=p.range(i.p);
                if (scout && need==Need::none && committedTo(now,p) && d>14) continue;
                if (!i.available || !supplies(need,i.type) || (i.contested && d>12) || d>=bestRange || std::abs(i.p.y-p.y)>2 ||
                    !((dm5 || scout) ? wantedHere(inv,i,p) : inv.wants(i.type)) || inv.priority(i.type)<0 ||
                    recent->avoidCorner(now,i.p) || recent->retrace(p,i.p)>.55f ||
                    delayed(now,p,i)) continue;
                float dot=(i.p.x-p.x)*(leg.x-p.x)+(i.p.z-p.z)*(leg.z-p.z);
                bool close=shared && need==Need::none && d<16 && recent->backtrack(now,p,i.p)<.25f;
                if (dot<=(close ? .12f : shared ? .48f : .72f)*d*p.range(leg) ||
                    (d>=25 && (dot<.8f*d*p.range(leg) || retrying(now,p,i))) ||
                    (shared && shared->risky(now,p,i.p)) || !clear(i.p)) continue;
                nearby=i;
                bestRange=d;
            }
            if (nearby.id) {
                goal=nearby;
                path.clear();
                started=gain=now;
                index=fails=until=0;
                best=1e9f;
                event="goal";
            }
        }
        if (!goal.id) {
            delays.erase(std::remove_if(delays.begin(),delays.end(),[&](auto d){return d.until<=now;}),delays.end());
            // All candidate pickups share the same starting position this tick.
            auto tree=network().routes(p,clear,recent,now,deepDrops);
            float score=1e9f;
            for (auto& i:items) {
                if (!i.available || !supplies(need,i.type) || !wantedHere(inv,i,p) ||
                    delayed(now,p,i)) continue;
                if (shared && combat && need==Need::none && retrying(now,p,i)) continue;
                bool multi=!p.nearFloor(i.p);
                if (multi && std::abs(i.p.y-p.y)<12) continue;
                const bool direct=!multi && (!clear || clear(i.p));
                if (need==Need::none && blockedRifle(p,i) && (!direct || p.y+2<i.p.y)) continue;
                auto route=network().pathFrom(tree,i.p);
                if (!direct && longTopUp(need,i.type,p.range(i.p),route.size())) continue;
                if (clear && !direct && !multi && (route.empty() || route.back().range(i.p)>p.range(i.p)-4))
                    continue;
                if ((dm1 || dm5 || scout) && !direct && inv.hp>=100 && supplies(Need::health,i.type)) continue;
                if (multi && (route.empty() || belowShelf(p,i.p))) continue;
                if (direct && clear && std::abs(i.p.y-p.y)<3 && p.range(i.p)<38) route.clear();
                float overlap=0;
                // Treat a high-reserve top-up on the longer shaft routes as optional.
                const bool topUp=(deepDrops || scout) && need==Need::bullets && inv.ammo[0]>=70;
                if (recent && (need==Need::none || topUp)) {
                    Location approach=i.p;
                    for (auto node:route) {
                        if (p.range(node)>=14) { approach=node; break; }
                    }
                    // A forward goal can start with a U-turn via a graph connector.
                    if (!dm1 && (need==Need::none || (scout && topUp)) && p.range(i.p)>(dm2 ? 22 : 28) &&
                        recent->doublesBack(now,p,approach)) continue;
                    if (shared && need==Need::none && p.range(i.p)>16 &&
                        recent->reversesExit(now,p,approach)) continue;
                    overlap=recent->retrace(p,approach);
                    if (need==Need::none && p.range(i.p)>16)
                        overlap+=recent->backtrack(now,p,approach);
                    if (shared && p.range(i.p)>24 && recent->closesArc(p,approach)) {
                        if (need==Need::none && recent->overlap(approach)>.6f) continue;
                        overlap+=.65f;
                    }
                    // A long weapon run can close a loop even with a high inventory bonus.
                    if (shared && !deepDrops && need==Need::none && Inventory::bit(i.type) &&
                        p.range(i.p)>110 && (overlap>.6f || recent->alignment(p,approach)<-.5f))
                        continue;
                    if (topUp && p.range(i.p)>24 && overlap>.55f) continue;
                    // A forward first step can still curl back into the previous hall.
                    if (shared && !direct && route.size()>2) {
                        float length=0,repeat=0;
                        auto last=p;
                        for (auto node:route) {
                            float leg=last.range(node);
                            length+=leg;
                            if (length>55) break;
                            if (length>14) repeat+=leg*recent->overlap(node);
                            last=node;
                        }
                        if (scout && repeat>18 && length>30) continue;
                        overlap+=(std::min)(.65f,repeat/35.f);
                    }
                    // Avoid doubling back immediately after a fight or collection.
                    if (shared && p.range(i.p)>13 && overlap>.55f &&
                        recent->alignment(p,approach)<-.55f && inv.priority(i.type)<100) continue;
                    if (p.range(i.p)>20 && inv.priority(i.type)<100)
                        overlap+=.35f*(std::max)(0.f,-recent->alignment(p,approach));
                    // A long U-turn for optional loot can wait for the next sweep.
                    if (overlap>.72f && p.range(i.p)>24 && inv.priority(i.type)<90) continue;
                }
                float s=p.range(i.p)+85*overlap;
                if (scout && recent && need==Need::none && p.range(i.p)>20) {
                    // A route may bend back into the previous hall after its first connector.
                    const Location dest=direct || route.empty() ? i.p : route.back();
                    s+=70*recent->overlap(dest)+55*recent->backtrack(now,p,dest);
                }
                if (scout && need==Need::none) {
                    if (direct && p.range(i.p)<26 && overlap<.45f) s-=40;
                    if (direct && p.range(i.p)<19 && std::abs(p.y-i.p.y)<2 && overlap<.35f) s-=45;
                    if (quiet(now) && p.range(i.p)>38) {
                        float progress=p.range(hub)-i.p.range(hub);
                        if (p.range(hub)>65 && progress<-25 && !direct) continue;
                        s-=2.f*std::clamp(progress,-90.f,90.f);
                    }
                }
                // Avoid crossing the whole map for optional loot two floors away.
                if (dm6 && need==Need::none && !direct && p.range(i.p)>80 && std::abs(p.y-i.p.y)>36) continue;
                if (dm6 && need==Need::none && !direct && i.id==508 && p.range(i.p)>55) continue;
                if (dm6 && need==Need::none && p.range(i.p)<115 && overlap<.4f &&
                    (i.type==24 || i.type==16) && std::abs(p.y-i.p.y)<3) s-=45;
                if (dm6 && need==Need::none && !direct && p.range(i.p)>65) s+=.85f*(p.range(i.p)-65);
                // Keep contested supplies as a fallback, especially at arm's reach.
                if (i.contested && need==Need::none && p.range(i.p)>18) continue;
                if (i.contested && p.range(i.p)>24) s+=65;
                // DM5 health and rockets share a single-exit alcove (222241).
                if (dm5 && need==Need::none && i.p.x>=2614 && i.p.x<2640 &&
                    std::abs(i.p.y-1056)<1 && i.p.z>=1345 && i.p.z<1359 && p.range(i.p)>34)
                    s+=125;
                if (dm5 && need==Need::none && p.range(i.p)>145)
                    s+=p.range(i.p)-145;
                if ((dm5 || scout) && direct && recent && need==Need::none && p.range(i.p)<42 &&
                    recent->alignment(p,i.p)>.35f && !recent->avoidCorner(now,i.p)) s-=55;
                if (shared && need==Need::none) {
                    auto first=direct || route.empty() ? i.p : route.front();
                    // A long pickup run is unlikely to finish before the next fight.
                    if (p.range(i.p)>90) s+=.55f*(p.range(i.p)-90);
                    if (shared->risky(now,p,first)) continue;
                    if (recent && p.range(i.p)>20)
                        s+=38*(std::max)(0.f,-recent->alignment(p,first));
                }
                if (clear && direct && p.range(i.p)<(shared ? 32 : 24) && (!recent || !recent->avoidCorner(now,i.p)))
                    s+=shared && need==Need::none && std::abs(i.p.y-p.y)<3 ? -95.f : -32.f;
                else if (recent && (recent->avoidCorner(now,i.p) ||
                    (!route.empty() && p.range(route.front())>8 &&
                     recent->avoidCorner(now,route.front())))) s+=90;
                if (combat) {
                    float bonus=inv.priority(i.type);
                    if (bonus<0) continue;
                    s-=bonus;
                    if ((dm1 || dm6) && direct && p.range(i.p)<42 && supplies(Need::health,i.type))
                        s-=65;
                } else if (Inventory::bit(i.type)) s-=20;
                else if (i.type==2 || i.type==6) s-=25;
                // Prefer a known approach over a short route ending far from the item.
                if (need!=Need::none) {
                    if (direct && p.range(i.p)<38) route.clear();
                    if (need==Need::health && i.type==11) s-=25;
                    if (threat) {
                        auto first=route.empty() ? i.p : route.front();
                        if (first.range(*threat)<p.range(*threat)) s+=60;
                        if (i.p.range(*threat)<25) s+=80;
                    }
                }
                // Filter each trip before ranking so a shorter alternative survives.
                if (maxTrip>0) {
                    float distance=0;
                    auto last=p;
                    for (auto node:route) {
                        distance+=last.range(node);
                        last=node;
                    }
                    if (distance+last.range(i.p)>maxTrip) continue;
                }
                if (!route.empty()) {
                    if (shared && !direct && (need==Need::none || topUp))
                        s+=Waypoints::reversalCost(p,route,i.p);
                    s+=2*route.back().range(i.p);
                    // Do not repeatedly approach a wall from an unverified final leg.
                    if ((dm2 || dm6) && !direct && need==Need::none && route.back().range(i.p)>18)
                        s+=3*(route.back().range(i.p)-18);
                    if (clear && !direct) {
                        float length=p.range(route.front())+route.back().range(i.p);
                        for (unsigned j=1;j<route.size();++j) length+=route[j-1].range(route[j]);
                        if (shared && need==Need::none && (length>285 ||
                            length>2.2f*p.range(i.p)+65)) continue;
                        s+=(shared ? 1.f : .65f)*(length-p.range(i.p));
                    }
                }
                if (multi) s+=!combat && !crossed && hits ? -270.f : 90.f;
                if (shared && combat && recent && need==Need::none && now>=pairRetry && s<score+55) {
                    float bonus=0;
                    const Location approach=route.size()>1 ? route[route.size()-2] : p;
                    for (const auto& next:items) {
                        float leg=continuation(now,approach,i,next,inv,*recent);
                        if (leg>0 && leg+17>bonus)
                            bonus=(std::max)(bonus,leg+thirdBonus(now,i,next,inv,items,*recent));
                    }
                    s-=(dm5 || scout) ? 1.6f*bonus : bonus;
                }
                if (s>=score) continue;
                score=s;
                goal=i;
                path=std::move(route);
                if (direct && (path.size()<2 || p.range(i.p)<38)) path.clear();
            }
            if (!goal.id) return roam.step(now,{p.x,p.z});
            if (shared && combat && need==Need::none)
                attempts[cursor++%attempts.size()]={goal.id,now,p.range(goal.p)};
            started=gain=now;
            index=fails=until=0;
            best=1e9f;
            roam={};
            event="goal";
        }
        // Only cut a flat section when the center and both shoulders fit.
        if (shared && clear && now>=skipAt && index+1<path.size()) {
            skipAt=now+150;
            unsigned next=shared->shortcut(now,p,path,index,clear,need==Need::none ? recent : nullptr);
            if (next>index) {
                index=next;
                gain=now;
                best=1e9f;
                until=0;
                if (!event) event="cut";
            }
        }
        // A newly visible final leg supersedes old waypoints around the corner.
        if (clear && index<path.size() && p.range(goal.p)<32 &&
            std::abs(p.y-goal.p.y)<2 && clear(goal.p)) {
            index=unsigned(path.size());
            gain=now;
            until=0;
            best=1e9f;
            if (!event) event="shortcut";
        }
        // Advance past an overshot node when both sides of the next leg fit.
        if (clear && recent && index+1<path.size() && p.range(path[index])<16 &&
            recent->alignment(p,path[index])<-.25f && std::abs(path[index].y-p.y)<1) {
            auto q=path[index+1];
            float d=p.range(q);
            if (d>=4 && d<24 && std::abs(q.y-p.y)<1 && recent->alignment(p,q)>.25f && clear(q)) {
                float x=2.5f*(q.z-p.z)/d,z=2.5f*(p.x-q.x)/d;
                if (clear({q.x+x,q.y,q.z+z}) && clear({q.x-x,q.y,q.z-z})) {
                    ++index;
                    gain=now;
                    until=0;
                    best=1e9f;
                    if (!event) event="shortcut";
                }
            }
        }
        // Skip a missed corner only if the next leg is reachable on this floor.
        while (clear && index+1<path.size() && p.range(path[index])<8 && p.range(path[index])>=4 &&
               p.range(path[index+1])<path[index].range(path[index+1]) &&
               std::abs(path[index].y-p.y)<1 && std::abs(path[index+1].y-p.y)<1 &&
               p.range(path[index+1])<20 && clear(path[index+1])) {
            ++index;
            gain=now;
            best=1e9f;
            if (!event) event="shortcut";
        }
        while (index<path.size() && p.range(path[index])<4 && std::abs(p.y-path[index].y)<4) {
            if (deepDrops && index+1<path.size() && path[index].y-path[index+1].y>=32 &&
                p.range(path[index])>1.5f) break;
            ++index;
            gain=now;
            best=1e9f;
            until=0;
            if (!event) event="waypoint";
        }
        if (!path.empty() && std::abs(path.front().y-p.y)>12 && p.nearFloor(goal.p)) crossed=true;
        Location q=index<path.size() ? path[index] : goal.p;
        float d=p.range(q);
        if (d<best-1) { best=d; gain=now; }
        if (until && now>=until) { until=0; gain=now; best=d; }
        const bool descending=deepDrops && index && index<path.size() && path[index-1].y-q.y>=32 &&
            p.y<path[index-1].y && p.y>q.y && now-gain<850;
        bool offRoute=belowShelf(p,goal.p) || (!descending && std::abs(p.y-q.y)>10 && (index==0 ||
            std::abs(p.y-path[index-1].y)>10 || index==path.size()));
        // Drop a stalled descent before it oscillates across the DM1 middle landing.
        const unsigned patience=dm1 && std::abs(p.y-1004)<2 && goal.p.y<990 &&
            p.x>2178 && p.x<2210 && p.z>1502 && p.z<1546 ? 390 : 850;
        if ((clear && !until && now-gain>patience) || offRoute || now-started>23000 || (!until && now-gain>900 && ++fails>4)) {
            if (clear && !offRoute && now-gain>patience) failed(now,p);
            delays.push_back({goal.p,now+18000});
            goal={};
            return {0,0,"defer"};
        }
        if (!until && now-gain>900) {
            float k=(fails%2 ? 16.f : -16.f)/(std::max)(d,1.f);
            bypass={p.x+(q.z-p.z)*k,p.y,p.z-(q.x-p.x)*k};
            until=now+800;
            event="detour";
        }
        if (until) q=bypass;
        float turn=std::remainder(std::atan2(q.x-p.x,q.z-p.z)*57.2957795f-yaw,360.f);
        return {1,std::abs(turn)>1 ? turn : 0.f,event};
    }
};
}
