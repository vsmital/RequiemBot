#include "bot/gait.h"
#include "bot/held_gun.h"
#include <initializer_list>
#include "bot/stationary.h"
#include <cstdlib>
using namespace requiem;

static void expect(Decision d, Request request, Token target = 0) {
    if (d.request != request || d.target != target) std::abort();
}
#include "bot/stationary_host.h"
struct LocalRoster {
    Member bot{};
    int admits{}, removals{}, rollbacks{}, frames{};
    bool reject{};
    Token admit() {
        ++admits;
        bot = {4,true};
        return bot.token;
    }
    bool play(Token t) {
        if (reject || t != bot.token) return false;
        bot.active = bot.placed = true;
        return true;
    }
    bool neutral(Token t) {
        ++frames;
        return t == bot.token && bot.active && !bot.dead;
    }
    bool respawn(Token t) {
        if (t != bot.token || !bot.dead) return false;
        bot.dead = false;
        return true;
    }
    bool remove(Token t) {
        if (t != 4 || !bot.owned) std::abort();
        ++removals;
        bot = {};
        return true;
    }
    bool rollback(Token t) {
        if (t != 4 || bot.placed) std::abort();
        ++rollbacks;
        bot = {};
        return true;
    }
};

static void exerciseHost(Host h) {
    for (int scenario = 0; scenario < 8; ++scenario) {
        StationaryHost adapter;
        LocalRoster roster;
        Host current = h;
        Admission admission{};
        auto tick = [&](Outcome expected, bool stop = false) {
            if (adapter.tick(roster, current, roster.bot, admission, stop) != expected) std::abort();
        };
        current.hostedDeathmatch = false;
        tick(Outcome::waiting);
        current = h;
        tick(Outcome::admitted);
        admission.binding = Binding::allocated;
        current.freeSlot = false;
        tick(Outcome::waiting);
        roster.bot.synchronized = true;
        tick(Outcome::waiting);
        if (scenario == 0 || scenario == 2 || scenario == 7) {
            admission.binding = Binding::attached;
            tick(Outcome::waiting);
            admission.currentMapAck = true;
            tick(Outcome::waiting);
            admission.activityCurrent = true;
        }
        if (scenario == 0) {
            tick(Outcome::playing);
            for (int i = 0; i < 1500; ++i) tick(Outcome::idle);
            admission.activityCurrent = false;
            tick(Outcome::waiting);
            admission.activityCurrent = true;
            admission.currentMapAck = false;
            tick(Outcome::waiting);
            admission.currentMapAck = true;
            roster.bot.dead = true;
            tick(Outcome::respawning);
            tick(Outcome::idle);
            tick(Outcome::released, true);
            tick(Outcome::released);
            if (roster.frames != 1501) std::abort();
        } else if (scenario == 1) {
            tick(Outcome::released, true);
        } else if (scenario == 2) {
            roster.reject = true;
            tick(Outcome::failed);
            tick(Outcome::failed);
        } else if (scenario == 5) {
            admission.binding = Binding::linked;
            tick(Outcome::cleanupRequired, true);
            tick(Outcome::cleanupRequired);
        } else if (scenario == 6) {
            admission.binding = Binding::retained;
            tick(Outcome::ownershipLost, true);
        } else if (scenario == 7) {
            tick(Outcome::released, true);
        } else {
            if (scenario == 3) ++current.map;
            else roster.bot.token = 5;
            tick(Outcome::ownershipLost);
            tick(Outcome::ownershipLost);
        }
        if (roster.admits != 1 || roster.removals != (scenario == 0 || scenario == 2 || scenario == 7) ||
            roster.rollbacks != (scenario == 1)) std::abort();
    }
}

#include "bot/life_input.h"
#include "bot/navigation.h"
#include "bot/combat.h"
#include "bot/powers.h"
static void checkHeldGun() {
    const GunPoint end{.15f,-1.78f,.29f};
    auto pistol=gunPoint(end,28,1), rifle=gunPoint(end,28,2), launcher=gunPoint(end,28,5);
    if (!(rifle.y<launcher.y && launcher.y<pistol.y && launcher.x>pistol.x &&
          launcher.x>rifle.x && gunPoint(end,28,0).y==end.y)) std::abort();
    for (unsigned w:{1u,2u,5u}) {
        auto grip=gunPoint(end,5,w);
        if (grip.x!=end.x || grip.y!=end.y || grip.z!=end.z) std::abort();
    }
}
#include "bot/exploration.h"
#include <sstream>
#include <fstream>
#include <iostream>
static void explorationTest() {
    Waypoints fork;
    fork.nodes={{{0,0,0},{1,2}},{{0,0,10},{3}},{{10,0,10},{3}},{{0,0,20},{}}};
    auto onlyOrigin=[](Location){return false;};
    fork.failed(100,{0,0,0},{0,0,10});
    auto reroute=fork.path({0,0,0},{0,0,20},onlyOrigin,nullptr,200);
    if (fork.risky(200,{0,0,10},{0,0,0}) || fork.risky(20000,{0,0,0},{0,0,10}) ||
        reroute.size()<2 || reroute[1].x!=10) std::abort();
    fork.failed(500,{0,0,0},{0,0,10});
    if (!fork.risky(22000,{0,0,0},{0,0,10}) || fork.risky(46000,{0,0,0},{0,0,10})) std::abort();
    std::vector<Location> flat={{0,0,5},{0,0,15},{0,4,20},{0,0,25}};
    if (fork.shortcut(46000,{},flat,0,[](Location){return true;})!=1 ||
        fork.shortcut(46000,{},flat,0,[](Location p){return p.x<=1;})) std::abort();
    Exploration corridor;
    Exploration::Track walker{};
    corridor.map.nodes={{{0,944,0},{}},{{40,999,8},{}},{{20,944,0},{}},{{6,944,2},{}},{{25,938,0},{}}};
    corridor.map.connect(2,4);
    corridor.sample(walker,0,{0,944,0},true);
    corridor.sample(walker,100,{6,944,0},true);
    corridor.compact();
    if (corridor.map.nodes.size()!=4 || corridor.map.nodes[0].links.size()!=1 ||
        corridor.map.nodes[0].links[0]!=2 || corridor.map.nodes[1].links.size()!=1 ||
        corridor.map.nodes[1].links[0]!=3) std::abort();
    Exploration e;
    Exploration::Track a,b;
    Exploration junction;
    Exploration::Track across{},along{};
    junction.sample(across,0,{6,0,0});
    junction.sample(along,0,{0,0,0});
    junction.sample(along,100,{4,0,0});
    if (!junction.map.nodes[0].links.empty()) std::abort();
    junction.sample(along,200,{6,0,0});
    if (junction.map.nodes.size()!=2 || junction.map.nodes[0].links.size()!=1 ||
        junction.map.nodes[1].links.size()!=1) std::abort();
    e.sample(a,0,{0,0,0});
    e.sample(b,0,{0,20,0});
    if (!e.map.nodes[0].links.empty()) std::abort();
    for (unsigned i=1;i<=5;++i) e.sample(a,100*i,{8.f*i,4.f*i,0});
    if (e.map.path({0,0,0},{40,20,0}).empty() ||
        e.map.path({40,20,0},{0,0,0}).empty()) std::abort();
    e.sample(b,100,{0,10,0});
    e.sample(b,200,{0,0,0});
    e.sample(b,300,{0,0,0});
    if (e.map.nodes[1].links.size()!=1 || e.map.nodes[0].links.size()!=1) std::abort();
    e.sample(a,1000,{48,20,0});
    if (!e.map.nodes.back().links.empty()) std::abort();
    std::stringstream file;
    for (auto key:{"DM2","DM4","DM6","DM7"}) {
        std::stringstream stream;
        e.save(stream,key);
        Exploration loaded;
        if (!loaded.load(stream,key) || loaded.map.nodes.size()!=e.map.nodes.size()) std::abort();
    }
    e.save(file,"DM3");
    Exploration copy;
    if (!copy.load(file,"DM3") || !copy.map.explored({40,20,0}) ||
        copy.map.path({0,0,0},{40,20,0}).empty()) std::abort();
    file.clear();
    file.seekg(0);
    std::istringstream bad("RQB2 DM3 1 0 0 0 1 1");
    if (copy.load(file,"DM5") || copy.load(bad,"DM3") || copy.map.nodes.size()!=e.map.nodes.size()) std::abort();
}
int main(int argc,char** argv) {
    explorationTest();
    if (argc==3) {
        Exploration cache;
        std::ifstream in(argv[2]);
        if (!cache.load(in,argv[1])) return 1;
        unsigned up=0,down=0;
        for (auto& start:cache.map.nodes) {
            auto tree=cache.map.routes(start.p,[](Location){return false;},nullptr,0);
            bool higher=false,lower=false;
            for (unsigned j=0;j<tree.cost.size();++j) if (tree.cost[j]<1e9f) {
                float dy=cache.map.nodes[j].p.y-start.p.y;
                higher|=dy>=12;
                lower|=dy<=-12;
            }
            up+=higher;
            down+=lower;
        }
        std::cout<<argv[1]<<" nodes="<<cache.map.nodes.size()<<" up="<<up<<" down="<<down<<"\n";
        return 0;
    }
    checkHeldGun();
    {
        Inventory v{100,0,7,{0},{200,0,60}};
        if (resupply(v,true)!=Need::bullets || chooseWeapon(v)) std::abort();
        v.weapons|=32;
        v.ammo[2]=2;
        if (chooseWeapon(v,80,true)!=5 || chooseWeapon(v,10,true)) std::abort();
        v.ammo[0]=36;
        if (resupply(v,true)!=Need::rockets) std::abort();
        v.ammo[2]=4;
        if (resupply(v,true)!=Need::none || resupply(v,false)!=Need::bullets) std::abort();
        v.hp=40;
        if (resupply(v,true)!=Need::health || routeMask(-90)!=16 || routeMask(180)!=2 ||
            routeMask(45)!=33 || routeMask(360)!=1) std::abort();
        GearRoute g;
        std::vector<Item> items{{1,7,{1,0,0},true},{2,4,{8,0,0},true},{3,11,{0,0,-12},true}};
        Location enemy{10,0,0};
        g.step(10,{},0,v,items,true,Need::health,&enemy);
        if (g.goal.id!=3) std::abort();
        items[2].available=false;
        g.step(50,{},0,v,items,true,Need::health);
        if (g.goal.id || g.hits) std::abort();
        g.step(70,{},0,v,items,true,Need::health);
        if (g.goal.id!=2) std::abort();
        items[1].available=false;
        v.hp+=10;
        g.step(90,{6,0,0},0,v,items,true,Need::health);
        if (g.hits!=1) std::abort();
        v.ammo[0]=0;
        g.step(120,{},0,v,items,true,Need::bullets);
        items[0].available=false;
        v.ammo[0]=50;
        g.step(150,{},0,v,items,true,Need::bullets);
        if (g.hits!=2 || chooseWeapon(v)!=2) std::abort();
    }
    Powers powers;
    if (powers.choose(100,100,100,150,0,0,4,true,20)!=Power::none ||
        powers.choose(100,100,100,150,5,1,4,false,65)!=Power::none ||
        powers.choose(100,100,100,59,5,1,4,true,65)!=Power::none ||
        powers.choose(100,100,100,60,5,1,4,true,65)!=Power::brimstone ||
        powers.choose(100,100,100,24,5,1,4,true,10)!=Power::exorcist ||
        powers.choose(100,50,100,60,5,1,4,false,65)!=Power::healing) std::abort();
    powers.spent(100,Power::brimstone);
    if (powers.choose(5599,100,100,150,5,1,4,true,60)!=Power::none ||
        powers.choose(5600,100,100,150,5,1,4,true,60)!=Power::brimstone) std::abort();
    powers.spent(5600,Power::healing);
    if (powers.choose(17599,40,100,150,5,1,4,false,60)!=Power::none ||
        powers.choose(17600,40,100,150,5,1,4,false,60)!=Power::healing) std::abort();
    {
        Location p{2451.8f,1010,1476.03f};
        const auto start=p;
        unsigned n=0;
        auto blocked=[&]{return spawnConflict(p,start);};
        auto draw=[&]{if (++n==2) p.x+=20;};
        if (separateSpawn(blocked,draw)!=2 || blocked() || separateSpawn(blocked,draw)!=0 ||
            separateSpawn([]{return true;},[]{})!=16 || spawnConflict(start,{2452,990,1476}) ||
            !spawnConflict(start,{2453,1008,1478})) std::abort();
    }
    if (targetRank(10,true)<=targetRank(9,false) || targetRank(10,true)>=targetRank(7,false) ||
        targetRank(0,true)!=0 || targetRank(-1,false)!=0) std::abort();
    const auto pistol=muzzlePoint({10,5.5f,20},90,0,1);
    const auto rifle=muzzlePoint({10,5.5f,20},0,30,2);
    if (pistol.range({12.5f,5,20})>.001f || pistol.y!=5 ||
        rifle.range({10,0,23.03109f})>.001f || std::abs(rifle.y-3.25f)>.001f) std::abort();
    if (aimAt({},{}).valid || aimAt({},{1,2,0}).yaw!=90 ||
        aimAt({},{-1,2,0}).yaw!=270 || aimAt({},{0,10,10}).pitch>=0 ||
        aimAt({},{0,0,10}).pitch<=0) std::abort();
    Inventory loadout{100,0,3};
    if (chooseWeapon(loadout)) std::abort();
    loadout.ammo[0]=100;
    if (chooseWeapon(loadout)!=1) std::abort();
    loadout.weapons|=4;
    if (chooseWeapon(loadout)!=2) std::abort();
    loadout.weapons|=32;
    loadout.ammo[2]=3;
    if (chooseWeapon(loadout,47,true)!=2 || chooseWeapon(loadout,60,false)!=2 ||
        chooseWeapon(loadout,60,true)!=5 || chooseWeapon(loadout,201,true)!=2 ||
        ammoSlot(5)!=2 || ammoSlot(2)!=0 || loadout.priority(24)<=loadout.priority(7)) std::abort();
    loadout.ammo[2]=0;
    if (chooseWeapon(loadout,90,true)!=2) std::abort();
    RifleBurst automatic;
    if (automatic.fired(200) || automatic.fired(270) || automatic.fired(340)!=500 ||
        automatic.fired(900) || automatic.continuing(1200) || automatic.fired(1200)) std::abort();
    StuckRecovery escape;
    for (unsigned t=100;t<900;t+=200)
        if (escape.observe(t,{})) std::abort();
    if (!escape.observe(900,{}) || escape.observe(1100,{})) std::abort();
    escape={};
    for (int i=0;i<10;++i) {
        float a=i*.62831853f;
        if (escape.observe(100+i*200,{12*std::sin(a),0,12*std::cos(a)})) std::abort();
    }
    if (!escape.observe(2100,{0,0,12})) std::abort();
    StuckRecovery curve;
    for (int i=0;i<9;++i) {
        float a=i*.62831853f;
        curve.observe(100+i*200,{12*std::sin(a),0,12*std::cos(a)});
    }
    if (!curve.closingLoop(1900,{-7,0,9.7f}) || curve.closingLoop(1900,{-7,6,9.7f}))
        std::abort();
    StuckRecovery straight;
    for (int i=0;i<9;++i) straight.observe(100+i*200,{0,0,float(i*5)});
    if (straight.closingLoop(1900,{0,0,45},true)) std::abort();
    StuckRecovery reversal;
    unsigned stamp=100;
    for (float z:{0.f,5.f,10.f,15.f,20.f,25.f,30.f,35.f,30.f,25.f,20.f,15.f}) {
        reversal.observe(stamp,{0,0,z});
        stamp+=200;
    }
    if (!reversal.closingLoop(stamp,{0,0,10},true) ||
        reversal.closingLoop(stamp,{0,0,10}) ||
        reversal.closingLoop(stamp,{0,7,10},true)) std::abort();
    escape={};
    // A clear eye-level ray must not send a trapped bot back into a low step.
    escape.observe(100,{0,0,-10});
    for (unsigned t=300;t<=1100;t+=200) escape.observe(t,{});
    auto unobstructed=[](Location){return true;};
    if (escape.steer(1200,{},0,unobstructed)!=180 ||
        escape.steer(1700,{0,0,-9},0,unobstructed)==0) std::abort();
    escape={};
    auto wall=[](Location p){return p.z<5;};
    float around=escape.steer(100,{},0,wall);
    if (std::abs(around)<60 || escape.steer(220,{},0,wall)!=around) std::abort();
    Waypoints junction;
    junction.visit({0,0,10});
    junction.visit({0,0,20});
    if (!junction.path({},{0,0,20},wall).empty()) std::abort();
    junction.last=~0u;
    junction.visit({10,0,0});
    junction.connect(2,0);
    auto via=junction.path({},{0,0,20},wall);
    if (via.empty() || via.front().x!=10) std::abort();
    Patrol scout;
    Skirmish duel;
    auto open=[](Location){return true;};
    {
        CombatDrive drive;
        auto move=[&](unsigned t,float yaw,Passage low) {
            return drive.steer(t,{},yaw,{1,0,"close"},open,low).mask;
        };
        if (move(100,0,open)!=1 || move(200,0,open)!=1 ||
            move(340,0,open)!=16 || move(390,90,open)!=2 ||
            move(800,0,open)!=1) std::abort();
        if (move(900,0,[](Location p){return p.z<5;})==1) std::abort();
        CombatDrive corner;
        auto narrow=[](Location p){return std::abs(p.x)<1 && p.z<0;};
        corner.steer(100,{},0,{1,0,"close"},open,open);
        corner.steer(200,{},0,{1,0,"close"},open,open);
        if (corner.steer(280,{},0,{1,0,"close"},narrow,narrow).mask!=2) std::abort();
        if (corner.steer(380,{},0,{32,0,"strafe"},open,[](Location p){
            return p.x>0 || (std::abs(p.x)<1 && p.z<0);
        }).mask!=2) std::abort();
        CombatDrive tight;
        for (auto t:{100u,240u,380u})
            tight.steer(t,{},0,{1,0,"close"},open,open,140,true);
        if (tight.previousUntil!=890 || std::abs(tight.previousFailed)>1 ||
            std::abs(tight.driven)<60 || std::abs(tight.failed)<120) std::abort();
        StuckRecovery exiting;
        for (unsigned i=1;i<=4;++i)
            if (exiting.observe(200*i,{},0,true)) std::abort();
        if (!exiting.observe(1000,{},0,true)) std::abort();
        Patrol pocket;
        Location gate{};
        if (!pocket.lowerExit(100,{2509,1057,1397},false,open,open,gate) || gate.z!=1408 ||
            !pocket.lowerExit(500,{2506,1057,1407},false,open,open,gate) || gate.z!=1420 ||
            pocket.lowerExit(1800,{2506,1057,1398},false,open,open,gate) ||
            pocket.lowerExit(4000,{2627,1056,1352},false,open,open,gate) ||
            !pocket.lowerExit(4100,{2627,1056,1352},true,open,open,gate) || gate.z!=1367 ||
            pocket.lowerExit(4200,{2627,1056,1352},true,open,[](Location){return false;},gate))
            std::abort();
        CombatDrive retreat;
        retreat.steer(100,{},0,{1,0,"close"},open,open,140,true);
        retreat.steer(200,{0,0,3},0,{1,0,"close"},open,open,140,true);
        if (retreat.steer(345,{0,0,3},0,{1,0,"close"},open,open,140,true).mask!=2) std::abort();
        Skirmish dodge;
        dodge.stride=32;
        dodge.right=true;
        dodge.seenAt=490;
        dodge.hp=100;
        dodge.observe(500,Inventory{80,0,2},true);
        if (!dodge.right || dodge.dodgeUntil!=1150) std::abort();
        CombatDrive pinned;
        RecentTrail trail;
        trail.remember({-8,0,0});
        trail.remember({});
        pinned.steer(100,{},0,{1,0,"close"},open,open,140,true,&trail);
        if (pinned.steer(250,{},0,{1,0,"close"},open,open,140,true,&trail).mask!=16)
            std::abort();
        CombatDrive shoulder;
        if (shoulder.steer(100,{},0,{1,0,"close"},open,[](Location p){
            return p.x<3 || p.z<5;
        },110,true).mask==1) std::abort();
        GearRoute pair;
        RecentTrail incoming;
        Inventory lowHealth{73,0,2};
        Item first{462,11,{0,0,2},false};
        std::vector<Item> next{{432,11,{5,0,2},true},{433,11,{1,8,2},true}};
        if (pair.followUp(100,{},first,lowHealth,next,incoming,open,[](Location){return false;}) ||
            !pair.followUp(200,{},first,lowHealth,next,incoming,open,open) || pair.goal.id!=432)
            std::abort();
        pair.goal={};
        if (pair.followUp(300,{},first,lowHealth,next,incoming,open,open)) std::abort();
        lowHealth.hp=113;
        if (pair.followUp(3000,{},first,lowHealth,next,incoming,open,open)) std::abort();
        GearRoute chain;
        Inventory stock{60,0,2};
        std::vector<Item> line{{1,11,{0,0,0},false},{2,11,{6,0,0},true},
                               {3,2,{14,0,0},true},{4,13,{31,0,0},true}};
        if (chain.thirdBonus(100,line[0],line[1],stock,line,incoming)<=0 ||
            !chain.followUp(100,{},line[0],stock,line,incoming,open,open) || chain.goal.id!=2) std::abort();
        chain.goal={};
        stock.hp=100;
        if (!chain.followUp(300,line[1].p,line[1],stock,line,incoming,open,open) ||
            chain.goal.id!=3 || chain.secondId) std::abort();
        chain.goal={};
        if (chain.followUp(500,line[2].p,line[2],stock,line,incoming,open,open)) std::abort();
        GearRoute combatLoot;
        Inventory hurt{75,0,2};
        std::vector<Item> loot{{1,11,{0,4,0},true},{2,11,{0,0,12},true},{3,11,{0,0,22},true}};
        if (combatLoot.fightPickup(100,{},hurt,loot,open,[](Location){return false;}) ||
            !combatLoot.fightPickup(700,{},hurt,loot,open,open) || combatLoot.goal.id!=2 ||
            combatLoot.fightPickup(1800,{},hurt,loot,open,open)) std::abort();
        GearRoute shelf;
        shelf.dm1=true;
        Location rocket{2100,1024,1436};
        if (!shelf.belowShelf({2062,1004,1433},rocket) ||
            shelf.belowShelf({2059,1008,1437},rocket) ||
            shelf.belowShelf({2062,1004,1433},{2067,1004,1435})) std::abort();
        if (!shelf.wantedHere(Inventory{100},loot[1],{}) ||
            shelf.wantedHere(Inventory{140},loot[1],{}) ||
            shelf.wantedHere(Inventory{100},loot.back(),{}) ||
            combatLoot.wantedHere(Inventory{100},loot[1],{})) std::abort();
        GearRoute alley;
        alley.dm5=true;
        Inventory reserve{100};
        Item kit{9,4,{0,0,4},true};
        if (!alley.followUp(100,{},kit,reserve,{{10,4,{0,0,8},true}},incoming,open,open) ||
            alley.goal.id!=10 || alley.wantedHere(reserve,loot.back(),{})) std::abort();
        GearRoute roamingLoot;
        roamingLoot.scout=true;
        if (roamingLoot.fightPickup(100,{},hurt,{loot.back()},open,[](Location){return false;}) ||
            roamingLoot.fightPickup(219,{},hurt,{loot.back()},open,open) ||
            !roamingLoot.fightPickup(220,{},hurt,{loot.back()},open,open)) std::abort();
        roamingLoot.delays.push_back({{0,0,8},1500});
        if (!roamingLoot.delayed(300,{},Item{1,24,{0,0,8},true}) ||
            roamingLoot.delayed(300,{},Item{2,24,{0,0,12},true}) ||
            !roamingLoot.delayed(300,{},Item{2,24,{0,0,18},true}) ||
            roamingLoot.delayed(1500,{},Item{1,24,{0,0,8},true})) std::abort();
        GearRoute laneRoute;
        laneRoute.scout=laneRoute.dm2=true;
        if (!laneRoute.fightPickup(100,{},reserve,{loot.back()},open,open) ||
            laneRoute.fightUntil!=1450) std::abort();
        Inventory topped{150};
        if (!laneRoute.wantedHere(topped,kit,{}) ||
            laneRoute.wantedHere(topped,kit,{0,0,24}) ||
            !laneRoute.fightPickup(400,{},topped,{kit},open,open)) std::abort();
        laneRoute.goal={};
        Waypoints laneMap;
        laneMap.nodes={{{1980,1012,1958},{1}},{{2010,1012,1958},{2}},{GearRoute::hub,{}}};
        laneRoute.shared=&laneMap;
        Location startLane{1960,1012,1958};
        RecentTrail blank;
        if (laneRoute.rally(7000,startLane,open,open,blank)) std::abort();
        laneRoute.dm2=false;
        laneRoute.dm6=true;
        laneRoute.contactAt=1000;
        if (laneRoute.rally(4999,startLane,open,open,blank) ||
            laneRoute.rally(5000,startLane,open,[](Location){return false;},blank) ||
            !laneRoute.rally(8000,startLane,open,open,blank) || laneRoute.rallyPoint.x!=1980 ||
            laneRoute.rally(8100,GearRoute::hub,open,open,blank)) std::abort();
        if (!laneRoute.rally(8200,{1975,1012,1958},open,open,blank) ||
            laneRoute.rallyPoint.x!=2010 ||
            laneRoute.rally(8250,{1976,1012,1958},open,[](Location){return false;},blank)) std::abort();
        RecentTrail reverseLane;
        for (float x:{1980.f,1973.f,1966.f,1960.f}) reverseLane.remember({x,1012,1958});
        if (laneRoute.rally(8600,startLane,open,open,reverseLane)) std::abort();
        GearRoute shaftLoot;
        shaftLoot.deepDrops=true;
        if (!shaftLoot.fightPickup(100,{},hurt,{loot.back()},open,open) ||
            shaftLoot.goal.id!=3) std::abort();
        Patrol escapeTrail;
        escapeTrail.remember({0,0,-10});
        for (bool narrow:{true,false}) {
            CombatDrive retreat;
            retreat.last=retreat.since=100;
            auto cmd=retreat.steer(220,{},0,{1,0,"close"},open,[&](Location q){
                return !narrow || q.z>=0 || std::abs(q.x)<3;
            },115,true,&escapeTrail);
            if ((std::string_view(cmd.event)=="retrace")==narrow) std::abort();
        }
        CombatDrive lane;
        if (lane.steer(100,{},0,{1,0,"close"},open,[](Location p){
            return p.z<5 || (p.x<0 && p.z<10);
        }).mask!=17) std::abort();
        Patrol exit;
        Steering west{};
        exit.rocketUntil=2000;
        if (!exit.rocketExit(100,{2550,1064,1441},270,open,west) || std::abs(west.turn)>1 ||
            exit.rocketExit(300,{2517,1064,1441},270,open,west) || exit.rocketUntil) std::abort();
        exit.remember({0,0,-12});
        exit.remember({});
        exit.collected(100,{});
        if (!exit.reversesExit(200,{},{0,0,-18}) || exit.reversesExit(200,{},{0,0,-10}) ||
            exit.reversesExit(200,{},{0,0,18})) std::abort();
        if (exit.backtrack(200,{},{0,0,-15})<.99f ||
            exit.backtrack(200,{},{0,0,15}) || exit.backtrack(2200,{},{0,0,-15}) ||
            exit.backtrack(200,{},{0,10,-15})) std::abort();
        if (!exit.doublesBack(200,{},{0,0,-22}) || exit.doublesBack(200,{},{0,0,22}) ||
            exit.doublesBack(200,{},{0,20,-22})) std::abort();
        CombatDrive cornerDrive;
        cornerDrive.last=cornerDrive.since=100;
        auto diagonal=[](Location q) { return q.x>0 && q.z<0 && std::abs(q.x+q.z)<1; };
        if (cornerDrive.steer(250,{},0,{1,0,"close"},open,diagonal,115,true).mask!=34)
            std::abort();
        StuckRecovery slope,drop,bend;
        Waypoints roads;
        if (std::abs(drop.steer(100,{2102,1024,1585},90,open,&exit,open,false,&roads,false,true))>1 ||
            bend.steer(100,{2378,1025,1476},130,open,&exit,open,false,&roads,false,true)>50) std::abort();
        if (std::abs(slope.steer(100,{2403,1027,1570},-60,open,&exit,open,false,&roads,false,true))>1)
            std::abort();
    }
    {
        StuckRecovery edge;
        auto barrier=[](Location p){return p.z<4;};
        if (std::abs(edge.steer(100,{},0,open,&scout,barrier))<60) std::abort();
        StuckRecovery shoulder;
        auto clip=[](Location p){return p.z<10 || p.x<2;};
        if (shoulder.steer(100,{},0,clip,&scout,open)!=-18) std::abort();
        StuckRecovery pin;
        for (unsigned t:{100u,200u,300u})
            if (pin.steer(t,{},0,open,&scout,open)!=0) std::abort();
        if (std::abs(pin.steer(350,{},0,open,&scout,open))<90 || pin.slideUntil<=350)
            std::abort();
        Waypoints shared;
        StuckRecovery driven,following;
        for (unsigned t:{100u,200u,300u})
            driven.steer(t,{},0,open,&scout,open,false,&shared);
        if (shared.cornerCount!=1 || !shared.risky(310,{},{0,0,12}) ||
            shared.risky(310,{},{0,0,-12}) ||
            std::abs(following.steer(320,{},0,open,&scout,open,false,&shared))<35) std::abort();
        StuckRecovery slope,drop,bend;
        for (unsigned t:{100u,200u,300u,400u})
            if (slope.steer(t,{0,float(t)/50,0},0,open,&scout,open)!=0) std::abort();
    }
    {
        StuckRecovery lowCorner;
        auto ledge=[](Location p){return p.z<8 || p.x<2;};
        if (lowCorner.steer(100,{},0,open,&scout,ledge,false)!=-18) std::abort();
    }
    {
        Ladder east;
        unsigned keys=0;
        float heading=0;
        auto run=[&](unsigned t,Location p,bool free) {
            return east.step(t,p,free,open,heading,keys);
        };
        if (!run(100,{2480.25f,980,1417.12f},true) || !east.staging ||
            east.approach.x<2485 || heading<=0 || heading>=90 ||
            !run(650,{2487,980,1430},true) || east.staging ||
            !run(1000,{2471,980,1432},true) || keys!=0x401) std::abort();
        Ladder west;
        west.step(100,{2206,980,1531},true,open,heading,keys);
        if (!west.staging || !west.step(200,{2206,980,1529},false,open,heading,keys) ||
            west.active || west.step(300,{2206,980,1529},true,open,heading,keys)) std::abort();
        Waypoints fork;
        fork.nodes={{{0,0,0},{1,2}},{{0,0,16},{3}},{{16,0,16},{3}},{{0,0,32},{}}};
        auto entry=[](Location p){return p.z==0;};
        RecentTrail memory;
        memory.rememberCorner(10,{0,0,16});
        auto detour=fork.path({},{0,0,32},entry,&memory,100);
        if (detour.size()!=3 || detour[1].x!=16) std::abort();
        fork.nodes[0].links={1};
        auto only=fork.path({},{0,0,32},entry,&memory,100);
        if (only.size()!=3 || only[1].x!=0) std::abort();
    }
    duel.observe(100,{100,20});
    if (duel.track(100,{},{0,0,60},open).mask!=1 ||
        duel.track(150,{},{0,0,8},open).mask!=2) std::abort();
    auto side=duel.track(200,{},{0,0,25},open);
    if (side.mask!=32 || duel.track(210,{},{0,0,25},[](Location p){return p.x<0;}).mask!=16)
        std::abort();
    duel.observe(600,{100,15});
    if (!duel.hurt || duel.track(600,{},{60,0,0},open).mask!=33) std::abort();
    if (duel.pursue(650,{},0,open).mask!=33 || duel.pursue(800,{},0,open).turn!=90 ||
        duel.pursue(1350,{},0,open).mask) std::abort();
    duel.track(1400,{},{-30,0,0},open);
    if (duel.pursue(1600,{},0,open).turn!=-90 || duel.pursue(4600,{},0,open).mask) std::abort();
    Skirmish orbit;
    orbit.track(1000,{},{0,0,40},open);
    if (!orbit.pursue(1300,{},0,open,true).mask ||
        orbit.pursue(1550,{0,0,6},0,open,true).mask || orbit.expires) std::abort();
    orbit.track(1750,{},{0,0,40},open);
    if (orbit.pursue(1900,{},0,open).mask) std::abort();
    orbit={};
    orbit.track(2000,{},{0,0,40},open);
    if (!orbit.pursue(2200,{},0,open).mask || !orbit.pursue(2700,{12,0,0},0,open).mask ||
        orbit.pursue(3150,{22,0,0},0,open).mask || orbit.expires) std::abort();
    orbit.track(4500,{},{0,0,40},open);
    for (unsigned i=1;i<=5;++i)
        if (!orbit.pursue(4500+i*400,{0,0,5.f*i},0,open).mask) std::abort();
    // 082423 had brief strafes on acquisition at 209 and 158 units.
    Skirmish turning;
    if (turning.track(55272,{},{0,0,209},open,85).mask!=1 ||
        turning.track(55391,{},{0,0,205},open,39).mask!=1 ||
        turning.track(66183,{},{0,0,48},[](Location p){return p.z<1;}).mask==1)
        std::abort();
    Skirmish crossing;
    if (crossing.track(27089,{},{0,0,32},open,45).mask!=32 ||
        crossing.track(27236,{},{0,0,33},open).mask!=32 ||
        crossing.track(27293,{},{0,0,36},open).mask!=32 ||
        crossing.track(27355,{},{0,0,36},open).mask!=1) std::abort();
    Skirmish coast;
    if (coast.track(500,{},{0,0,32},open).mask!=33 ||
        coast.pursue(565,{},0,[](Location p){return p.x==0 || p.z==0;}).mask!=1)
        std::abort();
    Skirmish steady;
    // Visible samples from DM1 221444. The old controller chose close, close, strafe.
    Skirmish boundary;
    for (auto [ms,range] : {std::pair<unsigned,float>{19965,42.4227f},{20100,42.0768f},{20168,39.827f}})
        if (boundary.track(ms,{},{0,0,range},open).mask!=1) std::abort();
    for (unsigned i=0;i<20;++i)
        if (steady.track(100+i*25,{},{0,0,i%2 ? 41.f : 43.f},open).mask!=1) std::abort();
    if (steady.track(600,{},{0,0,50},open).mask!=1 ||
        steady.track(625,{},{0,0,39},open).mask!=1 ||
        steady.track(650,{},{0,0,30},open).mask!=1) std::abort();
    steady.observe(660,{100,0});
    steady.observe(680,{90,0});
    if (steady.track(680,{},{0,0,30},open).mask!=17) std::abort();
    auto corner=[](Location p) { return p.x==0 || p.z==0; };
    if (steady.track(710,{},{0,0,30},corner).mask!=16 ||
        steady.track(740,{},{0,0,18},open).mask!=16) std::abort();
    if (!closeEffect(1,282,listenerRange({10,10,10},{10,10,77})) ||
        closeEffect(1,282,listenerRange({10,10,10},{10,25,77})) ||
        closeEffect(1,282,listenerRange({10,10,10},{110,10,10}))) std::abort();
    if (!closeEffect(1,282,67) || !closeEffect(2,112,5) ||
        closeEffect(1,112,5) || closeEffect(2,112,68) ||
        closeEffect(1,-1,5) || closeEffect(0,282,5)) std::abort();
    Burst burst;
    if (burst.delay(100)!=350 || burst.delay(450)!=350 || burst.delay(800)!=950 ||
        burst.delay(1750)!=350 || burst.delay(3000)!=350 || burst.delay(3350)!=350 ||
        burst.delay(3700)!=950) std::abort();
    FirePose fire;
    if (fire.step(20,true,.02f,20)) std::abort();
    fire.shot();
    if (!fire.step(100,true,.02f,20) || fire.phase!=2) std::abort();
    fire.shot();
    if (!fire.step(100,true,.02f,20) || fire.phase!=4 ||
        !fire.step(100,false,.02f,50) || fire.phase!=12 ||
        !fire.step(100,true,.02f,20) || fire.phase!=2 ||
        fire.step(140,true,.02f,20)) std::abort();
    fire.shot();
    if (fire.step(20,true,0,20)) std::abort();
    fire.shot();
    if (fire.step(250,true,.02f,20)) std::abort();
    Gait gait;
    if (gait.update(0,0,16) || gait.update(0,0,50) || !gait.update(2,0,50) ||
        !gait.update(2,0,100) || gait.update(2,0,90) || !gait.update(2,2,100) ||
        gait.update(120,2,50) || gait.update(130,2,250)) std::abort();
    Facing view;
    if (!view.steer(100,359,0,2,1,true) || view.yaw!=2 ||
        view.steer(120,2,1,270,30,true) || view.yaw<354 || view.yaw>355 || view.pitch!=5 ||
        view.steer(400,0,0,150,0,false) || std::abs(view.yaw-13)>.01f) std::abort();
    for (unsigned t=420;t<=1000;t+=20) view.steer(t,view.yaw,view.pitch,150,0,false);
    if (view.yaw!=150) std::abort();
    scout.explore(100);
    auto east=scout.walk(100,{},0,[](Location p){return p.x>0 && std::abs(p.z)<1;});
    if (east.turn!=90 || east.mask!=1 || scout.exploreUntil!=20100) std::abort();
    if (scout.walk(125,{},6,open).turn!=84) std::abort();
    auto wallTurn=scout.walk(600,{},90,[](Location){return false;});
    if (wallTurn.turn!=150 || wallTurn.mask!=1) std::abort();
    GearRoute gear;
    Location high{2048,1024,1536},low{2256,1004,1516};
    Location ledge{2375,1004,1431},bottom{2411,980,1474};
    if (gear.graph.path(ledge,bottom).empty() || !gear.graph.path(bottom,ledge).empty()) std::abort();
    if (gear.graph.path(high,low).size()<10 || gear.graph.path(low,high).empty() ||
        !gear.graph.path(high,{2216,980,1516}).empty()) std::abort();
    Inventory inv{100,0,2};
    inv.limit.fill(50);
    if (inv.wants(12) || !inv.wants(13) || !inv.wants(7) || !inv.wants(6)) std::abort();
    inv.ammo[2]=50;
    if (inv.wants(24) || !inv.wants(25)) std::abort();
    for (int sign:{-1,1}) {
        Patrol bend;
        Steering step{};
        int start=sign>0 ? 9 : 19;
        const auto& lane=Waypoints::southRamp;
        float direction=aimAt(lane[start],lane[start+sign]).yaw;
        for (int i=start;i>=9 && i<=19;i+=sign) {
            if (!bend.onBend(100+i*sign+20,lane[i],direction,step) ||
                bend.rampStep!=i+sign || bend.rampDirection!=sign) std::abort();
            if (!bend.crossing(200) || bend.crossing(13000)) std::abort();
            direction+=180;
        }
        if (bend.onBend(500,lane[sign>0 ? 20 : 8],direction,step) || bend.crossing(501)) std::abort();
    }
    {
        Patrol ramp;
        Location gate{};
        ramp.rampDirection=1;
        ramp.rampStep=18;
        if (!ramp.southGate({2276,998,1683},open,open,gate) || gate.x!=2285 ||
            !ramp.southGate({2284,998,1675},open,open,gate) || gate.z!=1665 ||
            ramp.southGate({2276,998,1683},open,[](Location){return false;},gate) ||
            ramp.southGate({2276,980,1683},open,open,gate)) std::abort();
        ramp.rampDirection=-1;
        ramp.rampStep=17;
        if (!ramp.southGate({2287,1000,1665},open,open,gate) || gate.z!=1676) std::abort();
        Patrol route;
        route.remember({0,0,-18});
        route.remember({});
        route.collected(100,{});
        if (!route.reversesExit(500,{},{0,0,-15}) ||
            route.reversesExit(500,{},{0,10,-15}) ||
            route.reversesExit(2200,{},{0,0,-15})) std::abort();
    }
    Patrol fresh;
    {
        Ladder l;
        unsigned keys=0;
        float heading=0;
        auto climb=[&](unsigned t,Location p) {
            return l.shaftStep(t,p,t==100,open,heading,keys);
        };
        if (climb(100,{2055,976,1730}) || l.active) std::abort();
        if (!climb(100,{2014,976,1729}) || keys!=0x401 ||
            !climb(1200,{2014,1001,1729}) || heading!=90 ||
            !climb(2000,{2017,1026,1729}) || keys!=0x400 ||
            !climb(2500,{2017,1040,1729}) || !l.active || keys!=1 ||
            !climb(3200,{2018,1040,1718}) || l.active) std::abort();
    }
    {
        Ladder l;
        float heading=0;
        unsigned keys=0;
        Location p{2022,976,1702};
        if (!l.shaftStep(100,p,true,open,heading,keys) || !l.finishEntry(200,p,142) ||
            l.finishEntry(200,p,38) || l.finishEntry(500,p,142)) std::abort();
        l.shaftStep(210,p,false,open,heading,keys);
        if (l.active || l.retry!=3010 || l.shaftStep(2000,p,true,open,heading,keys) ||
            !l.shaftStep(3100,p,true,open,heading,keys)) std::abort();
        l.shaftStep(3200,p,false,open,heading,keys);
        if (l.active || l.retry!=9700) std::abort();
        RecentTrail arc;
        arc.remember({0,0,15});
        arc.remember({17,0,15});
        arc.remember({17,0,0});
        arc.remember({});
        if (!arc.closesArc({},{0,0,18}) || arc.closesArc({},{0,0,-18}) ||
            arc.closesArc({},{0,10,18})) std::abort();
    }
    for (auto f:{Ladder::Flight{{2039.5f,944,1632},1,0,988},
                 Ladder::Flight{{2078,988,1470.5f},0,-1,1024},
                 Ladder::Flight{{1960,1024,1471.5f},0,1,1040},
                 Ladder::Flight{{2072,1024,1520.5f},0,-1,1040},
                 Ladder::Flight{{1982,1034,1559},0,1,1054}}) {
        Ladder l;
        unsigned keys=0;
        float yaw=0;
        auto move=[&](unsigned t,float d,float height,bool free=true){
            auto p=f.point(d);
            p.y=height;
            return l.cross(t,p,free,f.foot.y<1000,open,yaw,keys,f.foot.y==1024);
        };
        if (move(100,-12,f.top) || move(200,-12,f.foot.y,false) ||
            !move(300,-12,f.foot.y) || keys!=1 || !move(600,-5,f.foot.y) || keys!=0x401 ||
            !move(900,-4,f.foot.y+8,false) || !move(1500,2,f.top) || keys!=1 ||
            (f.foot.y<1000 && !move(1600,6,f.top)) ||
            std::strcmp(move(1700,f.foot.y<1000 ? 16.f : 6.f,f.top),"landed") || l.active || move(7000,-8,f.foot.y)) std::abort();
    }
    for (auto foot:Ladder::feet) {
        Ladder l;
        unsigned keys=0;
        float heading=0;
        auto run=[&](unsigned t,float dx,float y,bool free=true) {
            return l.step(t,{foot.x+dx,y,foot.z},free,open,heading,keys);
        };
        if (run(20,8,1004) || run(100,30,980,false) || !run(200,30,980) ||
            keys!=1 || !run(1200,5,980) || keys!=0x401 ||
            !run(1600,4,992,false) || !run(2000,1,1005) || keys!=1 ||
            !run(2300,-6,1004) || l.active || run(2400,4,980)) std::abort();
        if (!run(40000,4,980) || !run(41500,4,980) || l.active) std::abort();
    }
    {
        // Replay the east corner stall in DM6 run 153114.
        Patrol guide;
        Location via{};
        bool jump=false;
        auto closed=[](Location){return false;};
        if (guide.basin(100,{1940,938,1533},open,via,jump) ||
            !guide.basin(4000,{1950,938,1530},open,via,jump) || jump ||
            !guide.basin(4900,{1973,941,1536},open,via,jump) || !jump ||
            guide.basin(5500,{2000,944,1536},open,via,jump) ||
            guide.upperLane(200,{1981,1056,1955},open,open,via) ||
            !guide.upperLane(600,{1979,1056,1964},open,open,via) || via.x<1982 ||
            guide.upperLane(800,{2102,1067,2154},open,open,via) ||
            !guide.upperLane(1100,{2088,1060,2152},open,open,via) || via.z<2155 ||
            !guide.upperLane(1150,{2067,1058,2155},open,open,via) || via.x!=2059 ||
            !guide.upperLane(1175,{2058,1052,2144},open,open,via) || via.z!=2133 ||
            guide.upperLane(1200,{2040,1012,2141},open,open,via) ||
            !guide.upperLane(1500,{2040,1012,2148},open,open,via) || via.z!=2156 ||
            !guide.upperLane(1900,{2039,1012,2157},open,open,via) || via.x!=2028 ||
            !guide.upperLane(2000,{2029,1012,2155},open,open,via) || via.y!=1016 ||
            guide.upperLane(2596,{2002,1056.5f,1964},open,open,via) ||
            guide.upperLane(3170,{1986,1056.5f,1964},open,closed,via) ||
            !guide.upperLane(3220,{1984,1056.5f,1964},open,open,via) || via.z!=1990 ||
            guide.upperLane(4500,{1984,1056.5f,1964},open,open,via) ||
            guide.upperLane(8685,{2123,1012.5f,2085},open,open,via) ||
            !guide.upperLane(8900,{2127,1012,2085},open,open,via) || via.x!=2148 ||
            !guide.upperLane(9436,{2139,1012,2071},open,open,via) || via.z!=2085 ||
            guide.upperLane(10500,{2139,1012,2071},open,open,via) ||
            guide.deck(2000,{1978,1040,1572},open,closed,via) ||
            !guide.deck(2100,{1978,1040,1572},open,open,via) || via.z<1610 ||
            !guide.deck(4200,{1975,1040,1610},open,open,via) || via.x<1982 || via.z<1624 ||
            guide.deck(4350,{1984,1040,1625},open,open,via) ||
            guide.deck(5200,{1978,1040,1572},open,open,via)) std::abort();
        if (!guide.deckReturn(5300,{1983,1040,1623},{1975,1040,1540}) ||
            guide.deckReturn(5300,{1983,1040,1623},{1987,1040,1638}) ||
            guide.deckReturn(8200,{1983,1040,1623},{1975,1040,1540})) std::abort();
        guide.remember({2111,944,1544});
        if (!guide.bend(1000,{2111,944,1530},true,open,open,via) || via.z!=1522 ||
            !guide.bend(1500,{2108,944,1521},true,open,open,via) || via.z!=1504 ||
            guide.bend(2800,{2112,944,1524},true,open,open,via)) std::abort();
        Patrol steps;
        steps.remember({2081,944,1478});
        steps.remember({2068,944,1474});
        Item below{417,13,{2010,938,1420},true};
        Item above{406,24,{2040,944,1520},true};
        if (steps.lowerStep(100,{2054,944,1470},above,open,open,via) ||
            !steps.lowerStep(200,{2054,944,1470},below,open,open,via) || via.z!=1472 ||
            !steps.lowerStep(950,{2036,944,1472},below,open,open,via) || via.z!=1444 ||
            steps.lowerStep(1250,{2035,944,1445},below,open,open,via)) std::abort();
        steps.remember({2045,938,1410});
        if (!steps.lowerStep(3500,{2050,938,1425},above,open,open,via) || via.x!=2046 ||
            !steps.lowerStep(3800,{2046,939,1426},above,open,open,via) || via.z!=1436 ||
            steps.lowerStep(4150,{2041,944,1434},above,open,open,via)) std::abort();
        Patrol exits;
        exits.ladder.upperReady=30000;
        if (!exits.ladderExit(100,{2075,988,1495},open,open,via) || via.z!=1515 ||
            exits.ladderExit(30000,{2075,988,1495},open,open,via) ||
            !exits.gallery(200,{1929,1064,1568},open,open,via) || via.z!=1557 ||
            exits.gallery(400,{1935,1064,1557},open,closed,via) ||
            !exits.gallery(900,{1944,1064,1555},open,open,via) || via.z!=1543 ||
            exits.gallery(3000,{1929,1064,1568},open,open,via)) std::abort();
        exits.exitUntil=2100;
        exits.pickup={1811,1008,2020};
        if (!exits.supplyExit(250,exits.pickup,open,open,via) || via.z!=2013 ||
            exits.supplyExit(400,exits.pickup,closed,open,via)) std::abort();
        exits.remember({1827,1009,2007});
        exits.remember({1818,1008,2006});
        exits.remember({1813,1008,2013});
        exits.exitUntil=2600;
        if (!exits.supplyExit(500,exits.pickup,open,open,via) || via.z!=2002 ||
            !exits.supplyExit(1100,{1806,1008,2001},open,open,via) || via.z!=1979) std::abort();
        exits.exitUntil=2100;
        exits.pickup={1902,1012,2068};
        if (!exits.supplyExit(700,{1899,1012,2052},open,open,via) || via.z!=2029 ||
            exits.supplyExit(2100,exits.pickup,open,open,via)) std::abort();
        Patrol platform;
        if (platform.upperLane(50,{2012,1020,2040},open,open,via) ||
            platform.upperLane(100,{2003,1022,2067},open,open,via) ||
            platform.upperLane(200,{2008,1022,2054},open,closed,via) ||
            !platform.upperLane(400,{2008,1022,2054},open,open,via) || via.z!=2046 ||
            !platform.upperLane(800,{2012,1022,2046},open,open,via) || via.z!=2036 ||
            !platform.upperLane(1400,{2013,1020,2037},open,open,via) || via.z!=2020 ||
            platform.upperLane(2200,{2013,1020,2037},open,open,via)) std::abort();
        Patrol west;
        west.remember({1952,1016,1598});
        if (!west.westRamp(100,{1936,1016,1598},open,open,via) || via.x!=1926 ||
            west.westRamp(200,{1927,1016,1598},open,closed,via) ||
            !west.westRamp(500,{1927,1016,1598},open,open,via) || via.z!=1591 ||
            !west.westRamp(900,{1927,1018,1592},open,open,via) || via.y!=1024 ||
            !west.westRamp(1800,{1925,1024,1580},open,open,via) || via.z!=1573 ||
            !west.westRamp(2350,{1927,1028,1573},open,open,via) || via.z!=1562 ||
            !west.westRamp(2900,{1927,1034,1562},open,open,via) || via.x!=1936 ||
            west.westRamp(3800,{1936,1016,1598},open,open,via) ||
            Waypoints::reversalCost({},{{10,0,0},{20,0,0}},{12,0,0})<25 ||
            Waypoints::reversalCost({},{{10,0,0},{20,0,0}},{20,0,10})!=0) std::abort();
        GearRoute high;
        high.dm6=high.scout=true;
        high.goal={508,13,{1981,1060,1986},true};
        high.started=high.gain=100;
        if (high.finishing(200,{1981,1056.5f,1966}) || !high.finishing(200,{1981,1058,1980}) ||
            !high.wantedHere(Inventory{150},Item{1,4,{0,0,14},true},{})) std::abort();
        if (!high.wantedHere(Inventory{100},Item{2,11,{40,0,0},true},{}) ||
            high.wantedHere(Inventory{150},Item{2,11,{40,0,0},true},{}) ||
            high.wantedHere(Inventory{100},Item{2,11,{40,3,0},true},{})) std::abort();
        if (!high.longTopUp(Need::none,7,122,16) || !high.longTopUp(Need::none,24,213,28) ||
            high.longTopUp(Need::rockets,24,213,28) || high.longTopUp(Need::bullets,7,122,16) ||
            high.longTopUp(Need::none,24,130,12) || high.longTopUp(Need::none,7,80,17)) std::abort();
        Patrol southRoom;
        if (southRoom.southDoor(100,{2034,938,1419},open,open,via) ||
            southRoom.southDoor(3450,{2034,938,1419},open,closed,via) ||
            !southRoom.southDoor(3500,{2048,938,1426},open,open,via) || via.z!=1423 ||
            !southRoom.southDoor(4100,{2038,938,1426},open,open,via) || via.z!=1437 ||
            !southRoom.southDoor(4700,{2037,944,1438},open,open,via) || via.z!=1466 ||
            southRoom.southDoor(5100,{2036,944,1464},open,open,via)) std::abort();
        // DM4 gallery samples from actor 2 in 210425.
        Patrol fork;
        Patrol slope;
        if (slope.lowerBend(100,{2002,1020,1513},false,open,open,via) ||
            slope.lowerBend(700,{2005,1018,1511},false,open,closed,via) ||
            !slope.lowerBend(750,{2005,1018,1511},false,open,open,via) || via.x!=2010 ||
            !slope.lowerBend(1100,{2010,1016,1512},false,open,open,via) || via.z!=1519 ||
            !slope.lowerBend(1400,{2015,1016,1519},false,open,open,via) || via.z!=1525 ||
            slope.lowerBend(2300,{2005,1018,1511},true,open,open,via) ||
            slope.approachGallery(119999,{1900,1064,1495},open,open,via) ||
            !slope.approachGallery(120001,{1900,1064,1495},open,open,via) ||
            slope.approachGallery(127000,{1900,1064,1495},open,open,via)) std::abort();
        if (fork.gallery(100,{1953,1064,1540},open,open,via) ||
            !fork.gallery(63682,{1934.88f,1064,1559.38f},open,open,via) ||
            !fork.gallery(65038,{1946.12f,1064,1548.62f},open,open,via) ||
            !fork.gallery(65289,{1946.12f,1064,1543.25f},open,open,via) ||
            !fork.gallery(65509,{1950.62f,1064,1539.88f},open,open,via) || via.x!=1945 ||
            !fork.gallery(66009,{1944,1064,1527},open,open,via) || via.z!=1508 ||
            fork.gallery(67009,{1944,1064,1527},open,open,via)) std::abort();
        Patrol ledge;
        if (ledge.eastLedge(100,{2127,1012,1905},false,open,open,via,jump) ||
            ledge.eastLedge(110,{2127,1012,1905},true,closed,open,via,jump) ||
            !ledge.eastLedge(200,{2127,1012,1905},true,open,closed,via,jump) || !jump ||
            !ledge.eastLedge(650,{2137,1016,1905},false,open,open,via,jump) || jump || via.x!=2147 ||
            ledge.eastLedge(1500,{2127,1012,1905},true,open,open,via,jump)) std::abort();
        Patrol armorLane;
        if (armorLane.armorExit(200,{1923,1014,2066},false,open,open,via)) std::abort();
        if (!armorLane.armorExit(300,{1939,1015,2059},true,open,open,via) || via.z!=2068 ||
            !armorLane.armorExit(1800,{1923,1012,2067},false,open,open,via) || via.x>=1923 ||
            !armorLane.armorExit(2400,{1909,1012,2067},false,open,open,via) || via.z>=2056 ||
            armorLane.armorExit(3500,{1923,1012,2067},true,open,open,via)) std::abort();
        Item rifleEast{497,13,{2170,1013,2010},true};
        if (!high.blockedRifle({1984,1056.5f,1976},high.goal) ||
            high.blockedRifle({1972,1060,1976},high.goal) ||
            !high.blockedRifle({2180,1012,1940},rifleEast) ||
            high.blockedRifle({2141,1012,2000},rifleEast)) std::abort();
        Item eastKit{424,4,{2048,944,1470},true};
        if (!Patrol::kitTurn({2037,944,1468},eastKit,open,open,via) || via.z<1470 ||
            Patrol::kitTurn({2037,944,1471},eastKit,open,open,via) ||
            !steps.throughLane(100,{2069,944,1533},90,420,open,open,via) ||
            !steps.throughLane(350,{2072,944,1533},270,420,open,open,via) || via.x<2072 ||
            !steps.throughLane(600,{2076,944,1534},270,420,open,open,via) || via.x>2076) std::abort();
        Patrol pinch;
        pinch.remember({2092,944,1536});
        if (!pinch.bend(1000,{2108,944,1531},true,open,open,via) || via.x<2113 ||
            pinch.bend(1450,{2108,944,1531},true,open,open,via)) std::abort();
        guide.remember({2154,1012,2063});
        if (guide.bend(6200,{2140,1012,2071},false,open,closed,via) ||
            !guide.bend(6300,{2140,1012,2071},false,open,open,via) || via.x!=2129 ||
            !guide.bend(6850,{2128,1012,2084.625f},false,open,open,via) || via.z<2088 ||
            !guide.bend(7100,{2125,1012.5f,2087},false,open,open,via) || via.x!=2111) std::abort();
        GearRoute owner;
        owner.goal={468,16,{1975,1040,1540},true};
        owner.gain=owner.started=200;
        if (!owner.claims(500,468) || owner.claims(500,467) || owner.claims(1100,468) ||
            !owner.committedTo(500,{1983,1040,1623}) || owner.committedTo(700,{1983,1040,1623}))
            std::abort();
        Patrol corner;
        Location exitGate{};
        if (!corner.upperExit(104413,{1980.75f,1056.5f,1970.88f},true,open,open,exitGate) ||
            exitGate.x!=1985 || exitGate.z>=1970 ||
            !corner.upperExit(104730,{1985,1056.5f,1965},false,open,open,exitGate) ||
            exitGate.z!=2007) std::abort();
        Patrol room;
        Location center{};
        if (!Patrol::lowerLane({2070,944,1532},90,open,open,center) || center.x<=2070 || center.z!=1536 ||
            !Patrol::lowerLane({2103,944,1532},270,open,open,center) || center.x>=2103 ||
            Patrol::lowerLane({2103,944,1532},0,open,open,center)) std::abort();
        Location gate{};
        auto lane=[](Location q){return q.z<1970;};
        if (room.upperExit(100,{1941,1056,1964},false,open,lane,gate) ||
            !room.upperExit(200,{1941,1056,1964},true,open,open,gate) || gate.z!=1972 ||
            !room.upperExit(300,{1944,1061,1970},true,open,lane,gate) || gate.x!=1985 ||
            !room.upperExit(400,{1977.75f,1056,1965.88f},false,open,open,gate) || gate.z!=1964.5f ||
            !room.upperExit(800,{1982,1056,1987},false,open,open,gate) || gate.z!=2007 ||
            room.upperExit(900,{1982,1040,1987},false,open,open,gate)) std::abort();
        room.kitExitUntil=1050;
        if (!room.kitExit(100,{2038,944,1468},open,open,gate) || gate.z!=1472 ||
            !room.kitExit(400,{2038,944,1471},open,open,gate) || gate.x!=2059 ||
            !room.kitExit(950,{2056,944,1473},open,open,gate) || gate.x!=2073 ||
            !Patrol::northTurn({2108,944,1579},180,open,open,gate) || gate.x<2111 ||
            Patrol::northTurn({2108,944,1579},0,open,open,gate) ||
            room.kitExit(1050,{2038,944,1471},open,open,gate) ||
            room.kitExit(100,{2038,988,1471},open,open,gate)) std::abort();
        room.pickup={2036,944,1471};
        room.incoming={2050,944,1472};
        room.exitUntil=1500;
        if (!room.kitExit(200,room.pickup,open,open,gate) || gate.z>=1464) std::abort();
        Location rail{2070,1038,2090};
        if (room.walkway(100,rail,open,open,gate) ||
            room.walkway(200,{2061,1045,2107},open,open,gate) ||
            !room.walkway(800,rail,open,open,gate) || gate.x>=2065 ||
            room.walkway(900,rail,open,[](Location){return false;},gate) ||
            room.walkway(1800,rail,open,open,gate)) std::abort();
        Location edgePos{2155,1012,2041};
        if (!Patrol::eastLane(edgePos,180,open,open,gate) || gate.z>=edgePos.z ||
            !Patrol::eastLane(edgePos,0,open,open,gate) || gate.z<=edgePos.z ||
            Patrol::eastLane(edgePos,90,open,open,gate) ||
            Patrol::eastLane(edgePos,0,open,[](Location){return false;},gate) ||
            Patrol::eastLane({2155,1038,2041},0,open,open,gate)) std::abort();
        Patrol pinned;
        if (!pinned.upperExit(100,{1944,1056,1981},true,open,open,gate) ||
            pinned.upperExit(600,{1944,1056,1981},true,open,open,gate) ||
            pinned.upperExit(800,{1944,1056,1981},true,open,open,gate)) std::abort();
        Patrol jam;
        Steering step{};
        auto p=Waypoints::southRamp[19];
        auto yaw=aimAt(p,Waypoints::southRamp[18]).yaw;
        if (!jam.onBend(100,p,yaw,step)) std::abort();
        jam.failedRoute(1000,p);
        if (jam.crossing(1001) || jam.onBend(2601,Waypoints::southRamp[17],yaw,step) ||
            jam.onBend(10000,p,yaw,step) || !jam.onBend(26001,p,yaw,step)) std::abort();
    }
    for (int z=-42;z<=0;z+=6) fresh.remember({0,0,float(z)});
    if (fresh.retrace({},{0,0,-36})<.9f || fresh.retrace({},{0,0,36}) ||
        fresh.overlap({0,10,-18})) std::abort();
    if (std::abs(fresh.walk(100,{},180,open).turn)<45) std::abort();
    {
        Waypoints graph;
        std::vector<Location> bend{{8,0,0},{0,0,-18}};
        if (graph.shortcut(100,{},bend,0,open,&fresh)!=0 ||
            graph.shortcut(100,{},bend,0,open)!=1) std::abort();
    }
    {
        GearRoute weapon;
        Waypoints roads;
        weapon.shared=&roads;
        StuckRecovery ramp;
        auto heading=ramp.steer(100,{2580,1064,1442},-120,open,&fresh,open,false,&roads,false,true);
        if (std::abs(heading-270)>1) std::abort();
        Inventory unarmed{100};
        weapon.step(100,{},0,unarmed,{{1,16,{0,0,-140},true}},true,Need::none,nullptr,open,&fresh);
        if (weapon.goal.id) std::abort();
        weapon.step(200,{},0,unarmed,{{1,16,{0,0,140},true}},true,Need::none,nullptr,open,&fresh);
        if (weapon.goal.id!=1) std::abort();
    }
    GearRoute optional;
    std::vector<Item> loot{{1,2,{0,0,-36},true},{2,2,{0,0,49},true}};
    optional.step(100,{},180,inv,loot,true,Need::none,nullptr,open,&fresh);
    if (optional.goal.id!=2) std::abort();
    {
        Patrol trail;
        StuckRecovery edge;
        auto turn=edge.steer(500,{2395,980,1485},-90,open,&trail,open);
        if (std::cos(turn*.017453293f)>-.5f) std::abort();
        GearRoute along;
        std::vector<Item> items{{1,13,{0,0,80},true},{2,2,{0,0,-6},true},{3,6,{1,0,14},true}};
        GearRoute passing;
        Waypoints map;
        GearRoute stop;
        if (!stop.onWay(100,{}, {0,0,90},inv,items,open) || stop.goal.id!=3 ||
            stop.onWay(3200,{}, {0,0,90},inv,items,open) ||
            stop.onWay(4000,{}, {0,0,90},inv,items,[](Location){return false;})) std::abort();
        if (!stop.onWay(5000,{}, {0,0,90},inv,{{5,6,{5,0,38},true}},open) ||
            stop.onWay(9000,{}, {0,0,90},inv,{{6,6,{38,0,5},true}},open)) std::abort();
        Location from{2149,1028,1476},lip{2149,1028,1488};
        if (!Waypoints::dropPenalty(from,lip,{2154,976,1477}) ||
            Waypoints::dropPenalty(from,lip,{2155,985,1504}) ||
            Waypoints::dropPenalty(from,lip,{2154,1024,1477})) std::abort();
        GearRoute retry;
        retry.shared=&map;
        retry.step(100,{},0,inv,{items[0]},true,Need::none,nullptr,open,&trail);
        if (!retry.goal.id || retry.finishing(120,{})) std::abort();
        retry.goal={};
        retry.step(400,{},0,inv,{items[0]},true,Need::none,nullptr,open,&trail);
        if (retry.goal.id || retry.retrying(500,{0,0,30},items[0]) ||
            retry.retrying(22100,{},items[0])) std::abort();
        retry.step(600,{0,0,55},0,inv,{items[0]},true,Need::none,nullptr,open,&trail);
        if (!retry.finishing(800,{0,0,60}) || retry.finishing(1200,{0,0,60})) std::abort();
        GearRoute reverse;
        reverse.shared=&map;
        reverse.step(100,{},0,inv,{{7,2,{0,0,-18},true}},true,Need::none,nullptr,open,&fresh);
        if (reverse.goal.id) std::abort();
        passing.shared=&map;
        passing.goal=items[0];
        passing.step(500,{},0,inv,{items[0],{4,6,{12,0,18},true}},true,Need::none,nullptr,open,&trail);
        if (passing.goal.id!=4) std::abort();
        along.goal=items[0];
        along.step(500,{},0,inv,items,true,Need::none,nullptr,open,&trail);
        if (along.goal.id!=3) std::abort();
        along.path={{0,0,-12},{0,0,10}};
        along.step(600,{},0,inv,items,true,Need::none,nullptr,open,&trail);
        if (along.index!=along.path.size()) std::abort();
    }
    GearRoute urgent;
    auto wounded=inv;
    wounded.hp=20;
    urgent.step(100,{},0,wounded,{{3,11,{0,0,-36},true}},true,Need::health,nullptr,open,&fresh);
    if (urgent.goal.id!=3) std::abort();
    {
        Steering cmd{};
        GearRoute fallback;
        // The large health pack gets a scoring bonus but exceeds the budget.
        if (!fallback.startSupply(100,{},0,wounded,{{3,11,{0,0,31},true},{4,4,{0,0,26},true}},
                                  Need::health,nullptr,open,nullptr,cmd,30) || fallback.goal.id!=4) std::abort();
        Inventory reserve{75};
        reserve.ammo[0]=90;
        if (supplyLimit(Need::health,reserve,true)!=150 || supplyLimit(Need::health,wounded,true)!=190 ||
            supplyLimit(Need::health,reserve)!=100 || supplyLimit(Need::bullets,reserve)!=100 ||
            supplyLimit(Need::health,wounded)!=190 || supplyLimit(Need::rockets,reserve)!=190)
            std::abort();
        GearRoute shaftAmmo;
        shaftAmmo.deepDrops=true;
        reserve.limit[0]=100;
        std::vector<Item> behind={{8,7,{0,0,-36},true}};
        if (shaftAmmo.startSupply(100,{},0,reserve,behind,Need::bullets,nullptr,open,&fresh,cmd,150))
            std::abort();
        reserve.ammo[0]=30;
        if (!shaftAmmo.startSupply(200,{},0,reserve,behind,Need::bullets,nullptr,open,&fresh,cmd,190))
            std::abort();
        GearRoute race;
        Waypoints roads;
        race.shared=&roads;
        std::vector<Item> packs={{1,11,{0,0,45},true,true},{2,11,{0,0,60},true}};
        if (!race.startSupply(100,{},0,wounded,packs,Need::health,nullptr,open,&fresh,cmd,190) ||
            race.goal.id!=2) std::abort();
        packs.push_back({3,6,{0,0,9},true});
        packs.push_back({4,4,{0,0,15},true});
        race.step(600,{},0,wounded,packs,true,Need::health,nullptr,open,&fresh);
        if (race.goal.id!=4) std::abort();
        GearRoute limited;
        if (limited.startSupply(100,{},0,wounded,{{3,11,{0,0,240},true}},Need::health,
                                nullptr,open,&fresh,cmd,190) || limited.goal.id ||
            !limited.startSupply(200,{},0,wounded,{{3,11,{0,0,40},true}},Need::health,
                                 nullptr,open,&fresh,cmd,190)) std::abort();
    }
    {
        Steering cmd{};
        GearRoute trip;
        trip.goal=loot[1];
        trip.path={{0,0,10},{0,0,30}};
        trip.gain=400;
        trip.index=1;
        if (trip.startSupply(1600,{},0,wounded,loot,Need::health,nullptr,open,&fresh,cmd) ||
            trip.goal.id!=2 || trip.index!=1 || trip.gain!=400 || trip.path.size()!=2) std::abort();
        if (!trip.startSupply(2800,{},0,wounded,{{3,11,{0,0,13},true}},Need::health,
                              nullptr,open,&fresh,cmd) || trip.goal.id!=3 || !cmd.mask) std::abort();
        for (int sign:{-1,1}) {
            StuckRecovery lip,otherMap,lower,east;
            auto approach=east.steer(100,{2389.5f,1004,1651},120,open,&fresh,open);
            if (std::abs(std::abs(approach)-180)>1) std::abort();
            const auto turn=lower.steer(100,{2191,976,1485},-110,open,&fresh,open,false,nullptr,true);
            if (std::abs(std::abs(turn)-180)>1) std::abort();
            if (otherMap.steer(100,{2223,1004,1545},0,open,&fresh,open,false)!=0) std::abort();
            auto a=lip.steer(100,{2223,1004,1549.f-sign*4},sign>0 ? 0.f : 180.f,open,&fresh,open);
            if (std::sin(a*.017453293f)<.4f) std::abort();
        }
    }
    Patrol corners;
    corners.rememberCorner(100,{0,0,22});
    if (!corners.avoidCorner(25000,{0,0,24}) || corners.avoidCorner(25100,{0,0,22}) ||
        corners.avoidCorner(200,{0,10,22}) || std::abs(corners.walk(200,{},0,open).turn)<45)
        std::abort();
    corners.rememberCorner(1000,{0,0,24});
    if (!corners.avoidCorner(45000,{0,0,22}) || corners.avoidCorner(46000,{0,0,22})) std::abort();
    GearRoute safer;
    safer.step(1500,{},0,wounded,{{3,11,{0,0,22},true},{4,11,{35,0,0},true}},
               true,Need::health,nullptr,open,&corners);
    if (safer.goal.id!=4) std::abort();
    GearRoute cornerCut;
    cornerCut.goal=loot[1];
    cornerCut.path={{0,0,-7},{0,0,12},{0,0,30}};
    auto forward=cornerCut.step(100,{},0,inv,loot,true,Need::none,nullptr,open,&fresh);
    if (cornerCut.index!=1 || forward.turn!=0) std::abort();
    if (fresh.alignment({},{0,0,20})<.99f || fresh.alignment({},{0,0,-20})>-.99f) std::abort();
    for (bool narrow:{true,false}) {
        GearRoute missed;
        missed.goal=loot[1];
        missed.path={{0,0,-11},{0,0,15}};
        missed.step(100,{},0,inv,loot,true,Need::none,nullptr,
                    [=](Location q){return !narrow || q.x<2;},&fresh);
        if (missed.index!=(narrow ? 0u : 1u)) std::abort();
    }
    GearRoute blocked;
    std::vector<Item> cluster{{4,2,{20,0,0},true},{5,2,{25,0,0},true},{6,2,{50,0,0},true}};
    blocked.step(0,{},0,inv,cluster);
    blocked.step(24000,{},0,inv,cluster);
    blocked.step(24100,{},0,inv,cluster);
    if (blocked.goal.id!=6) std::abort();
    GearRoute supply;
    std::vector<Item> choices{{1,25,{2,0,0},true},{2,13,{30,0,0},true},{3,6,{15,0,0},true}};
    Inventory armed{100,0,3};
    armed.limit.fill(100);
    armed.ammo[0]=50;
    supply.step(1,{},0,armed,choices,true,Need::none,nullptr,open);
    if (supply.goal.type!=13) std::abort();
    armed.hp=20;
    choices.push_back({4,4,{20,0,0},true});
    GearRoute emergency;
    emergency.step(1,{},0,armed,choices,true);
    if (emergency.goal.type!=4) std::abort();
    GearRoute downhill;
    downhill.hits=1;
    Inventory healthy{125,0,3};
    healthy.limit.fill(100);
    downhill.step(0,{2048,1024,1596},0,healthy,
                  {{450,24,{2200,1004,1540},true},{442,6,low,true}});
    if (downhill.goal.id!=450 || downhill.path.size()<15 ||
        downhill.path.back().range({2200,1004,1540})>8) std::abort();
    Waypoints learned;
    Waypoints ramp;
    ramp.seed();
    ramp.seedSouthRamp();
    Location lowerHall{2216,980,1516};
    if (ramp.path(lowerHall,high).empty() || ramp.path(high,lowerHall).empty()) std::abort();
    Patrol floors;
    Steering climbCmd{};
    Patrol sweep;
    if (!sweep.ascend(36000,{2221,1004,1596},0,ramp,climbCmd,true) ||
        sweep.climb.back().y<1022) std::abort();
    if (floors.ascend(44000,lowerHall,0,ramp,climbCmd) ||
        !floors.ascend(45000,lowerHall,0,ramp,climbCmd) || climbCmd.mask!=1 ||
        floors.ascend(47000,lowerHall,0,ramp,climbCmd)) std::abort();
    // Follow every requested target using a copy of the lower-hall position.
    Location here=lowerHall;
    for (unsigned tick=90000;tick<130000;tick+=600) {
        if (!floors.ascend(tick,here,0,ramp,climbCmd)) break;
        auto point=floors.climb.at(floors.step);
        if (!std::isfinite(climbCmd.turn) || point.range(here)>32 ||
            std::abs(point.y-here.y)>4) std::abort();
        here=point;
    }
    if (here.y<1003 || here.range({2296,1004,1632})>5 || !floors.climb.empty()) std::abort();
    for (int i=0;i<=12;++i) learned.visit({float(10*i),float(i*3),0});
    learned.visit({110,33,0});
    if (learned.nodes.size()!=13 || learned.path({0,0,0},{120,36,0}).empty())
        std::abort();
    learned.visit({120,0,0});
    if (!learned.path({120,0,0},{120,36,0}).empty()) std::abort();
    GearRoute fallen;
    fallen.step(0,ledge,0,inv,{{1,2,{2400,1004,1450},true}});
    if (!fallen.goal.id) std::abort();
    fallen.step(50,bottom,0,inv,{{1,2,{2400,1004,1450},true}});
    if (fallen.goal.id) std::abort();
    for (unsigned t:{2u,13u,25u}) {
        GearRoute test;
        std::vector<Item> targets{{10,t,low,true}};
        test.step(1,high,0,inv,targets);
        if (!test.goal.id || test.path.empty()) std::abort();
        targets.front().available=false;
        test.step(2,low,0,inv,targets);
        if (test.hits) std::abort();
        targets.front().available=true;
        test.step(3,high,0,inv,targets);
        auto gained=inv;
        gained.weapons|=4;
        gained.armor=100;
        gained.ammo[1]=20;
        targets.front().available=t==13;
        test.step(4,low,0,gained,targets);
        if (test.hits!=1) std::abort();
    }
    PickupRoute route;
    std::vector<Item> items{{1,4,{0,20,2},true},{2,11,{20,0,0},true}};
    if (route.step(0,{},0,45,1,items).turn!=90 || route.goal!=2) std::abort();
    route.step(900,{},0,45,1,items);
    if (!route.detour) std::abort();
    route.step(2000,{15,0,0},0,45,1,items);
    items[1].available=false;
    route.step(2100,{17,0,0},0,85,1,items);
    if (route.collected!=1 || route.count!=2 || route.goal) std::abort();
    for (unsigned hp : {45u,55u}) {
        PickupRoute lost;
        items[1].available=true;
        lost.step(0,{},0,45,1,items);
        items[1].available=false;
        lost.step(100,{18,0,0},0,hp,1,items);
        if (lost.collected || lost.goal) std::abort();
    }
    for (int i=0;i<300;++i) route.observe({float(i*10),0,0},2);
    if (route.count!=256 || route.nodes.front().p.x!=440) std::abort();
    NavigationTest nav;
    if (nav.step(0,{}).mask || nav.step(1500,{}).mask!=1 || nav.step(2500,{}).mask ||
        nav.step(3200,{}).mask!=2 || nav.step(4900,{}).mask!=16 ||
        nav.step(6600,{}).mask!=32 || nav.step(8300,{}).turn!=90 ||
        nav.step(8400,{}).turn || nav.step(10000,{}).mask!=1 ||
        nav.step(10800,{0,10}).mask!=1 || nav.step(11600,{0,10}).mask!=2 ||
        nav.step(12000,{0,10}).mask!=16 || nav.step(12450,{0,10}).turn!=90 ||
        nav.step(13250,{0,10}).mask!=2 || nav.step(13650,{0,10}).mask!=32) std::abort();
    LifeInput input;
    if (input.step(0,true,true,true) || input.step(1999,true,true,false) ||
        input.step(2000,true,false,false) || input.step(2100,true,true,false)!=0x400 ||
        input.step(2200,true,true,true)!=0x400 || input.step(2600,true,true,false) || input.step(2700,false,true,true)!=1 ||
        input.step(2400,false,false,true) || input.step(0xffffff00,true,true,false) ||
        input.step(1800,true,true,false)!=0x400) std::abort();
    Host h{1,2,3,true,true,true,true};
    exerciseHost(h);
    Member m{4,true};
    Stationary b;
    expect(b.step({}), Request::none);
    for (auto flag : {&Host::hostedDeathmatch, &Host::playing, &Host::rosterValid, &Host::freeSlot}) {
        Host blocked = h;
        blocked.*flag = false;
        expect(b.step(blocked), Request::none);
    }
    expect(b.step(h), Request::admit);
    expect(b.step(h), Request::wait);
    expect(b.step(h, m), Request::wait);
    m.synchronized = true;
    expect(b.step(h, m), Request::play, 4);
    expect(b.step(h, m), Request::wait);
    m.active = true;
    expect(b.step(h, m), Request::wait);
    m.placed = true;
    for (int i = 0; i < 1500; ++i) expect(b.step(h, m), Request::idle, 4);
    m.dead = true;
    expect(b.step(h, m), Request::respawn, 4);
    expect(b.step(h, m), Request::wait);
    m.dead = false;
    expect(b.step(h, m), Request::idle, 4);
    expect(b.step(h, m, true), Request::release, 4);
    expect(b.step(h, m, true), Request::none);
    for (auto field : {&Host::map, &Host::session, &Host::human}) {
        Host changed = h;
        changed.*field = 9;
        expect(b.step(h), Request::admit);
        expect(b.step(h, m), Request::idle, 4);
        expect(b.step(changed, m), Request::abandon);
    }
    for (Member bad : {Member{3,true}, Member{4,false}, Member{5,true}, Member{}}) {
        expect(b.step(h), Request::admit);
        expect(b.step(h, m), Request::idle, 4);
        expect(b.step(h, bad), Request::abandon);
    }
    expect(b.step(h), Request::admit);
    expect(b.step({}, m), Request::abandon);
}
