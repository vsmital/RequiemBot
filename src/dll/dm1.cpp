#include "bot/gait.h"
#include "bot/held_gun.h"
#include "launcher/build_id.h"
#include <ole2.h>
using WINBOOL = BOOL;
#define DUMMYUNIONNAME1
#include DPLAY_HEADER
#include "bot/receive.h"
#include <optional>
#include "bot/life_input.h"
#include "bot/combat.h"
#include "bot/powers.h"
#include "bot/exploration.h"

#pragma comment(linker, "/EXPORT:Dm1Message=_Dm1Message@12")
namespace {
using namespace requiem;
constexpr DWORD game=0x5df9b0;
using Original=void (__thiscall *)(void*,Id,Id,const unsigned char*,DWORD);
const auto original=reinterpret_cast<Original>(0x492fc0);
static_assert(sizeof(void*)==4 && sizeof(DPNAME)==16);
std::ofstream trace;
unsigned equippedGun(DWORD obj);
struct HeldGun {
    DWORD header[11]{}, parts[18][14]{};
    GunPoint points[30]{};
    unsigned shape{};
    void bind(DWORD obj,unsigned weapon);
    bool bound(DWORD obj) const;
};
struct Bot {
    HeldGun gun;
    DPID id{};
    std::optional<Receive> router;
    DWORD member{}, watched{}, last{}, target{};
    bool needsSpawnCheck=true;
    bool played{},walking{},engaging{},seenDead{},stopped{},held{};
    DWORD previous{},initial{},stage{},stopAt{},sampleAt{},poseAt{},chaseAt{},motionAt{};
    DWORD next{},report{},retryAt=4500,shots{},attempts{},lastHp=~0u;
    LifeInput input;
    GearRoute gear;
    Exploration::Track track;
    unsigned sampleMapAt=700;
    Need need{};
    DWORD supplyUntil{},supplyRetry{};
    bool testedReserve{};
    Skirmish tactics;
    RifleBurst rifle;
    Powers powers;
    bool cast(DWORD obj,DWORD now,bool aimed,float range,unsigned enemyIndex);
    Gait gait;
    FirePose firePose;
    DWORD nativeClip{},shownClip{};
    float nativePhase{};
    Patrol patrol;
    StuckRecovery recovery;
    Roam roam;
    void control(DWORD member,DWORD elapsed,bool trial);
    DWORD fight(DWORD member,DWORD obj,DWORD now,GearRoute& gear);
    void attachPose(DWORD obj);
    void pose(DWORD obj,DWORD now,bool local);
};
constexpr unsigned maxBots=4;
Bot bots[maxBots];
unsigned population=1;
unsigned number(const Bot* b) { return unsigned(b-bots)+1; }
Bot* owned(Id id) {
    for (auto& b:bots) if (id && b.id==id) return &b;
    return nullptr;
}
Bot* watching(DWORD player) {
    for (auto& b:bots) if (player && b.watched==player) return &b;
    return nullptr;
}
DWORD session{}, human{}, token{}, ownerThread{};

UINT_PTR timer{};
bool finished{}, busy{};
DWORD word(DWORD address) { return *reinterpret_cast<const DWORD*>(address); }

unsigned equippedGun(DWORD obj) {
    const DWORD base=obj+0x4cc, current=word(base+0x47c);
    for (unsigned i:{1u,2u,5u})
        if (current==base+0x1c+i*0x8c) return i;
    return 0;
}
bool HeldGun::bound(DWORD obj) const {
    const DWORD instance=obj ? word(obj+0xdc) : 0;
    return instance && word(instance+4)==reinterpret_cast<DWORD>(header);
}
void HeldGun::bind(DWORD obj,unsigned weapon) {
    if (!obj || word(obj+0x29c)!=10) return;
    const DWORD instance=word(obj+0xdc), model=word(0x5db088+4*10);
    if (!instance || !model) return;
    auto& active=*reinterpret_cast<DWORD*>(instance+4);
    if (bound(obj)) {
        if (weapon && shape==weapon) return;
        active=model;
    }
    if (!weapon || active!=model || word(model)!=18 || word(model+8)!=571 ||
        (word(model+0x14)&0xffff)!=447) return;
    const DWORD table=word(model+4);
    if (!table || word(table+13*56+32)!=30) return;
    const DWORD source=word(table+13*56+36);
    if (!source || word(source+4)!=0xbf4a5158 || word(source+27*12+4)!=0xbfe49995) return;
    static_assert(sizeof(GunPoint)==12);
    std::memcpy(header,reinterpret_cast<const void*>(model),sizeof header);
    std::memcpy(parts,reinterpret_cast<const void*>(table),sizeof parts);
    std::memcpy(points,reinterpret_cast<const void*>(source),sizeof points);
    for (unsigned i=0;i<30;++i) points[i]=gunPoint(points[i],i,weapon);
    header[1]=reinterpret_cast<DWORD>(parts);
    parts[13][9]=reinterpret_cast<DWORD>(points);
    shape=weapon;
    active=reinterpret_cast<DWORD>(header);
}

// Select the local-only DirectPlay topology before the first match, while in the menu.
// Both constants belong to the stock host creation branch, never the join branch.
bool localSession() {
    auto flags=reinterpret_cast<unsigned char*>(0x48ff46);
    auto kind=reinterpret_cast<unsigned char*>(0x49450e);
    const unsigned char expected[]={0xc7,0x44,0x24,0x14,0,0x10,0,0};
    if (word(game+0x108) || word(game+0x28) || std::memcmp(flags,expected,sizeof expected) ||
        kind[0]!=0x6a || kind[1]!=2) return false;
    DWORD a{},b{},unused{};
    if (!VirtualProtect(flags,8,PAGE_READWRITE,&a)) return false;
    if (!VirtualProtect(kind,2,PAGE_READWRITE,&b)) {
        VirtualProtect(flags,8,a,&unused);
        return false;
    }
    const DWORD local=DPSESSION_PRIVATE|DPSESSION_JOINDISABLED;
    std::memcpy(flags+4,&local,4);
    kind[1]=1;
    const BOOL restoredKind=VirtualProtect(kind,2,b,&unused);
    const BOOL restoredFlags=VirtualProtect(flags,8,a,&unused);
    FlushInstructionCache(GetCurrentProcess(),kind,2);
    FlushInstructionCache(GetCurrentProcess(),flags,8);
    return restoredKind && restoredFlags;
}

bool spectatorTest();
Tick0::Map testMap() {
    static const auto map=spectatorTest() ? Tick0::configured() : Tick0::Map::dm1;
    return map;
}
bool dm1Routes() { return testMap()==Tick0::Map::dm1; }

bool verify() {
    wchar_t image[MAX_PATH]{};
    if (GetModuleHandleW(nullptr)!=reinterpret_cast<HMODULE>(0x400000) ||
        !GetModuleFileNameW(nullptr,image,MAX_PATH)) return false;
    fs::path file(image);
    if (file.filename()!=L"D3D.exe" || file.parent_path().filename()!=L"dm-test" ||
        !supported(file) || word(0x527ef0)!=0x492fc0) return false;
    auto base=_wgetenv(L"LOCALAPPDATA");
    if (!base) return false;
    trace.open(fs::path(base)/L"requiembot/dm1-bot.log",std::ios::trunc);
    trace << Tick0::key(testMap()) << " build verified" << std::endl;
    ownerThread=GetCurrentThreadId();
    if (!trace.good() || !localSession()) return false;
    trace << "local-only session selected" << std::endl;
    return true;
}

bool sameHost() {
    return word(game)==0x527ec0 && word(game+0x28)==1 && word(game+0x2c)==1 &&
        word(game+0x1f4)==1 && word(game+0xd4c)==0 && word(game+0x108)==session &&
        session && word(session+0x1f0)==human && human && word(0x5cc214)==token &&
        word(game+0xc24)==token && !_strnicmp(reinterpret_cast<const char*>(0x5e0b68),
                                              Tick0::selected(testMap()),sizeof Tick0::path);
}
IDirectPlay4A* transport() { return reinterpret_cast<IDirectPlay4A*>(word(game+0x14)); }

// Allow only the host and successfully registered IDs, even during staggered joins.
bool roster() {
    const DWORD n=word(session+0x134);
    if (!n || n>population+1 || word(session+0x138)!=human || owned(word(human+8))) return false;
    DWORD found[maxBots]{};
    for (DWORD i=1;i<n;++i) {
        DWORD member=word(session+0x138+i*4);
        Bot* b=member ? owned(word(member+8)) : nullptr;
        if (!b || found[b-bots] || (b->member && b->member!=member)) return false;
        found[b-bots]=member;
    }
    for (unsigned i=0;i<population;++i) {
        if (bots[i].member && !found[i]) return false;
        bots[i].member=found[i];
    }
    return true;
}

bool sendLocal(Id from,Id to,unsigned char* data,size_t n) {
    auto b=owned(from);
    if (!sameHost() || !roster() || !b || !b->member || !transport() || to!=word(human+8)) return false;
    auto hr=transport()->Send(from,to,0,data,DWORD(n));
    trace << "send bytes=" << n << " result=" << hr << std::endl;
    return SUCCEEDED(hr);
}

void __fastcall receive(void* self,void*,Id from,Id to,const unsigned char* data,DWORD size) {
    auto b=owned(to);
    if (!b) b=owned(from);
    if (self!=reinterpret_cast<void*>(game) || !b) {
        original(self,from,to,data,size);
        return;
    }
    if (finished || GetCurrentThreadId()!=ownerThread || !sameHost() || !roster() ||
        !b->member || !b->router || (owned(from) && owned(to))) return;
    const auto bot=b->id;
    static unsigned seen{};
    if (seen++<6)
        trace << "receive self=1 main=1 fromBot=" << (from==bot)
              << " toBot=" << (to==bot) << " size=" << size
              << " zero=" << (data && size>=4 && !Tick0::get(data)) << std::endl;
    auto forward=[self](Id a, Id b,const unsigned char* p,size_t n) {
        original(self,a,b,p,DWORD(n));
        trace << "host received bytes=" << n << std::endl;
        return true;
    };
    if (to==bot && data && size>=4 && !Tick0::get(data)) {
        auto layout=Tick0::inspect(data,size,false,testMap());
        trace << "Tick0 size=" << size << " parsed=" << layout.bytes
              << " objects=" << layout.objects << " ids=" << layout.ids << std::endl;
    }
    b->router->dispatch(from,to,data,size,forward,sendLocal);
}

// Only the verified game's single receive slot. Keep this callback alive until game exit.
bool install() {
    HMODULE pin{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&receive),&pin)) return false;
    auto slot=reinterpret_cast<void**>(0x527ef0);
    DWORD previous{}, unused{};
    if (!VirtualProtect(slot,sizeof(void*),PAGE_READWRITE,&previous)) return false;
    auto before=InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(&receive),
                                                  reinterpret_cast<void*>(original));
    const auto restored=VirtualProtect(slot,sizeof(void*),previous,&unused);
    return restored && before==reinterpret_cast<void*>(original);
}

// Use the menu's own setter only for this private pair.
bool firefight();
bool spectatorTest() {
    static const bool enabled=[] {
        const auto count=_wgetenv(L"REQUIEMBOT_COUNT");
        return _wgetenv(L"REQUIEMBOT_SPECTATE") && count && count[0]==L'4' && !count[1];
    }();
    return enabled && firefight();
}
bool lowAmmoTest() {
    static const bool enabled=_wgetenv(L"REQUIEMBOT_TEST_LOW_AMMO")!=nullptr;
    return enabled && firefight() && population==4;
}
DWORD priorRate{};
constexpr DWORD privatePeriod=10; // Stock deadline is strict, so allow a 16 ms frame to tick.
void setHostRate(DWORD rate) {
    using SetRate=void (__thiscall*)(void*,int);
    reinterpret_cast<SetRate>(0x496880)(reinterpret_cast<void*>(game),int(rate));
    trace << "hostRate=" << word(game+0xc28) << " period=" << word(game+0xc2c) << std::endl;
}
// Cue 1 alone can return through the stock epilogue before selecting a sample.
bool muted{};
bool exchangeHurtCue(bool mute) {
    auto entry=reinterpret_cast<LONG*>(0x4a993c);
    constexpr LONG hurt=0x4a9829, done=0x4a9931;
    const LONG expected=mute ? hurt : done;
    DWORD previous{},unused{};
    if (!VirtualProtect(entry,4,PAGE_READWRITE,&previous)) return false;
    const bool changed=InterlockedCompareExchange(entry,mute ? done : hurt,expected)==expected;
    if (!VirtualProtect(entry,4,previous,&unused)) trace << "cue protection restore failed" << std::endl;
    return changed;
}

// Only claim the default coefficients. Recheck live objects after every respawn.
struct RollSetting {
    DWORD offset,table,owner{};
    static constexpr DWORD stock=0x3e000000; // 0.125f
    void disable(DWORD obj) {
        if (!obj || word(obj)!=table || word(obj+offset)!=stock) return;
        owner=obj;
        *reinterpret_cast<DWORD*>(obj+offset)=0;
        trace << "strafe tilt off offset=" << offset << std::endl;
    }
    void restore(DWORD live) {
        if (owner && owner==live && word(live)==table && !word(live+offset)) {
            *reinterpret_cast<DWORD*>(live+offset)=stock;
            trace << "strafe tilt restored offset=" << offset << std::endl;
        }
        owner=0;
    }
};
RollSetting viewRoll{0x27c,0x52a2c4},hostRoll{0x9ac,0x5280e0};

void restoreFirefight() {
    if (muted) {
        muted=!exchangeHurtCue(false);
        trace << "hurt restored=" << !muted << std::endl;
    }
    if (viewRoll.owner) viewRoll.restore(word(0x6ac5e0));
    if (hostRoll.owner) hostRoll.restore(sameHost() ? word(human+0xb0) : 0);
    if (priorRate && word(game+0xc28)==30 && word(game+0xc2c)==privatePeriod)
        setHostRate(priorRate);
    priorRate=0;
}

// Observe stock cleanup without initiating a second deletion.

void __fastcall onDestroy(DWORD player,void*,DWORD remove) {
    auto b=watching(player);
    if (b) {
        b->gun.bind(word(player+0xb0),0);
        restoreFirefight();
    }
    using Destroy=void (__thiscall*)(void*,DWORD);
    reinterpret_cast<Destroy>(0x493ee0)(reinterpret_cast<void*>(player),remove);
    if (b)
        trace << "bot destroy remove=" << remove << " attached=" << !!word(player+0xb0) << std::endl;
}
void* __fastcall onDelete(DWORD player,void*,DWORD flags) {
    using Delete=void* (__thiscall*)(void*,DWORD);
    auto match=watching(player);
    if (match) match->gun.bind(word(player+0xb0),0);
    auto result=reinterpret_cast<Delete>(0x493d00)(reinterpret_cast<void*>(player),flags);
    if (match) {
        match->watched=0;
        if (population>1) trace << "disposed bot=" << number(match) << std::endl;
        trace << "bot destructor returned flags=" << flags << std::endl;
    }
    return result;
}
void inspectPair(DWORD member) {
    constexpr DWORD scores=0x57b298;
    const auto count=*reinterpret_cast<const unsigned char*>(scores+0x5e);
    bool listed=count==population+1;
    for (unsigned i=0;i<=population && listed;++i) {
        DWORD player=i ? bots[i-1].member : human;
        unsigned matches=0;
        for (unsigned j=0;j<count;++j) matches+=word(scores+4*j)==player;
        listed=matches==1;
    }
    trace << "scoreboard pair=" << listed << std::endl;
    trace << "scoreboard members=" << unsigned(count) << " unique=" << listed << std::endl;
    if (population==2) trace << "scoreboard triple=" << listed << std::endl;
    if (listed && !spectatorTest()) *reinterpret_cast<unsigned char*>(scores+0x60)=1;
    for (unsigned i=0;i<=population;++i) {
        DWORD player=i ? bots[i-1].member : human;
        DWORD obj=word(player+0xb0);
        if (!obj || word(obj)!=0x5280e0) continue;
        float pos[3]{};
        std::memcpy(pos,reinterpret_cast<void*>(obj+0x5c),sizeof pos);
        trace << "spawn bot=" << i << " vector=" << pos[0] << ',' << pos[1] << ',' << pos[2] << std::endl;
    }
    constexpr DWORD table=0x527fb0;
    if (word(member)!=table || word(table)!=0x493d00 || word(table+8)!=0x493ee0) return;
    auto slots=reinterpret_cast<void**>(table);
    DWORD previous{},unused{};
    if (!VirtualProtect(slots,12,PAGE_READWRITE,&previous)) return;
    for (unsigned i=0;i<population;++i) bots[i].watched=bots[i].member;
    InterlockedExchangePointer(slots+2,reinterpret_cast<void*>(&onDestroy));
    InterlockedExchangePointer(slots,reinterpret_cast<void*>(&onDelete));
    VirtualProtect(slots,12,previous,&unused);
    trace << "observing close" << std::endl;
    if (firefight() && listed) {
        muted=exchangeHurtCue(true);
        trace << "hurt muted=" << muted << std::endl;
    }
    if (firefight() && word(game+0xc28)==10 && word(game+0xc2c)==100) {
        priorRate=10;
        setHostRate(30);
        if (word(game+0xc28)==30 && word(game+0xc2c)==33) {
            *reinterpret_cast<DWORD*>(game+0xc2c)=privatePeriod;
            trace << "privatePeriod=" << word(game+0xc2c) << std::endl;
        }
    }
}

// Test damage uses the stock host routine. Only the engine changes health and placement.
// Snapshot simulation entries on the host thread. Only copy values into the planner.
std::vector<Item> pickups(bool gear) {
    static bool first=true;
    std::vector<Item> result;
    DWORD node=word(0x6afe38);
    for (unsigned i=0; node>=0x70 && i<4096; ++i,node=word(node+0x20)) {
        if (word(node)!=0x51f77c) continue;
        DWORD item=node-0x70;
        if (word(item)!=0x520958 || word(item+0x20)!=0x54 || !word(item+4)) continue;
        unsigned type=word(item+0x9c)&255;
        float v[3]{};
        std::memcpy(v,reinterpret_cast<void*>(item+0x5c),sizeof v);
        unsigned id=word(item+0x24);
        bool active=!(word(item+0x14)&0x10);
        if (first) trace << "item=" << id << " type=" << type << " active=" << active
                         << " pos=" << v[0] << ',' << v[1] << ',' << v[2] << '\n';
        if (gear ? !Inventory::category(type) : type!=4 && type!=11) continue;
        if (id && std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]))
            result.push_back({id,type,{v[0],v[1],v[2]},active});
    }
    first=false;
    return result;
}

bool equipmentTest() {
    static const bool enabled=_wgetenv(L"REQUIEMBOT_TEST_GEAR")!=nullptr;
    return enabled;
}

Inventory inventory(DWORD obj) {
    auto read16=[](DWORD address){ return *reinterpret_cast<const WORD*>(address); };
    DWORD base=obj+0x4cc;
    Inventory inv{word(obj+0x18),word(obj+0x4b4),read16(base+4)};
    for (unsigned i=0;i<5;++i) {
        inv.ammo[i]=read16(base+0x494+2*i);
        inv.limit[i]=read16(base+0x4a8+2*i);
    }
    return inv;
}

bool combatTest() {
    static const bool enabled=_wgetenv(L"REQUIEMBOT_TEST_COMBAT")!=nullptr;
    return enabled;
}

bool loopTest() {
    static const bool enabled=_wgetenv(L"REQUIEMBOT_TEST_LOOP")!=nullptr;
    return enabled;
}

bool firefight() {
    static const bool enabled=_wgetenv(L"REQUIEMBOT_TEST_FIGHT")!=nullptr && loopTest();
    return enabled;
}
// Only the bot's simulation interface uses this copy. Slot +40 consumes
// velocity for position interpolation, so restore it before +44 returns.
DWORD poseSlots[0x60/4]{};

void __fastcall updatePose(DWORD self,void*,DWORD dt,float scale) {
    using Update=void (__thiscall*)(void*,DWORD,float);
    auto originalPose=reinterpret_cast<Update>(0x4a8fd0);
    auto object=self-0x68;
    auto run=[&]{originalPose(reinterpret_cast<void*>(self),dt,scale);};
    auto b=watching(word(object+0x2b8));
    if (!b) { run(); return; }
    auto& gait=b->gait;
    auto& walking=b->walking;
    auto& pose=b->firePose;
    auto& clip=*reinterpret_cast<DWORD*>(object+0xe4);
    auto& phase=*reinterpret_cast<float*>(object+0x214);
    // Let native damage and cooldown timers progress behind the displayed pose.
    if (b->shownClip && clip==b->shownClip && phase==pose.phase &&
        word(object+0x29c)==10 && !(word(object+0x14)&0x40) && word(object+0x18)) {
        clip=b->nativeClip;
        phase=b->nativePhase;
    }
    b->shownClip=0;
    if (finished ||
        word(object+0x14)&0x40 || !word(object+0x18)) {
        gait={};
        b->gun.bind(object,0);
        pose={};
        walking=false;
        run();
        return;
    }
    Location p{};
    std::memcpy(&p,reinterpret_cast<void*>(object+0x5c),sizeof p);
    walking=gait.update(p.x,p.z,dt);
    double vx{},vz{};
    auto field=reinterpret_cast<void*>(object+0x488);
    std::memcpy(&vx,field,sizeof vx);
    std::memcpy(&vz,reinterpret_cast<void*>(object+0x498),sizeof vz);
    const bool nativeMoving=std::abs(vx)>.01 || std::abs(vz)>.01;
    // The animation selector tests only the absolute value against 0.01.
    constexpr double moving=.02;
    if (walking && !nativeMoving) std::memcpy(field,&moving,sizeof moving);
    run();
    if (walking && !nativeMoving) std::memcpy(field,&vx,sizeof vx);
    b->gun.bind(object,word(object+0x18) && !(word(object+0x14)&0x40) ? equippedGun(object) : 0);
    if (!pose.remaining) return;
    if (word(object+0x29c)!=10 || !clip || !word(object+0x18) ||
        (word(object+0x14)&0x02000040) || word(object+0x1e8)==14 ||
        (word(object+0x4cc+0xc)&8)) {
        pose={};
        return;
    }
    const bool stride=walking || nativeMoving;
    const DWORD model=word(0x5db088+4*10);
    const DWORD clips=model ? word(model+0x18) : 0;
    const DWORD attack=clips ? word(clips+(stride ? 0x44 : 0xc)) : 0;
    if (!attack) { pose={}; return; }
    if (!pose.step(dt,stride,*reinterpret_cast<const float*>(attack+4),
                   *reinterpret_cast<const float*>(attack+0x14))) return;
    b->nativeClip=clip;
    b->nativePhase=phase;
    b->shownClip=attack;
    clip=attack;
    phase=pose.phase;
}

void Bot::attachPose(DWORD obj) {
    if (!watched || word(obj+0x2b8)!=watched || word(obj+0x68)!=0x528080 ||
        word(0x5280c4)!=0x4a8fd0 || word(0x5280c0)!=0x4a9370) return;
    std::memcpy(poseSlots,reinterpret_cast<void*>(0x528080),sizeof poseSlots);
    poseSlots[0x44/4]=reinterpret_cast<DWORD>(&updatePose);
    *reinterpret_cast<DWORD*>(obj+0x68)=reinterpret_cast<DWORD>(poseSlots);
    trace << "bot pose attached" << std::endl;
}
int clipSlot(DWORD obj) {
    auto index=word(obj+0x29c);
    auto model=word(0x5db088+4*index);
    if (!model) return -1;
    auto clips=word(model+0x18);
    if (!clips) return -1;
    for (int offset : {0,4,0x10,0x44,0x48,0xc,0x14,0x18,0x1c,0x28,8}) {
        if (word(clips+offset)==word(obj+0xe4)) return offset;
    }
    return -1;
}
// Observe the native presentation state without changing the simulation.
void Bot::pose(DWORD obj,DWORD now,bool local) {
    double dx{},dz{};
    float phase{};
    Location p{};
    std::memcpy(&dx,reinterpret_cast<void*>(obj+0x488),sizeof dx);
    std::memcpy(&dz,reinterpret_cast<void*>(obj+0x498),sizeof dz);
    std::memcpy(&phase,reinterpret_cast<void*>(obj+0x214),sizeof phase);
    std::memcpy(&p,reinterpret_cast<void*>(obj+0x5c),sizeof p);
    trace << "pose=" << (local ? "host" : "bot") << " ms=" << now
          << " pos=" << p.x << ',' << p.y << ',' << p.z
          << " velocity=" << dx << ',' << dz << " duration=" << word(obj+0x4a8)
          << " walk=" << (!local && walking) << " slot=" << clipSlot(obj)
          << " clip=" << word(obj+0xe4) << " phase=" << phase
          << " state=" << word(obj+0x1e8) << " mask=" << word(obj+0x2ac)
          << " cue=" << unsigned(*reinterpret_cast<const BYTE*>(obj+0x294)) << " hp=" << word(obj+0x18);
    if (!local && spectatorTest()) {
        const DWORD base=obj+0x4cc;
        const unsigned weapon=equippedGun(obj);
        trace << " actor=" << number(this) << " model=" << word(obj+0x29c) << " equipped=" << weapon
              << " reaction=" << int(word(obj+0x298)) << " weaponFlags=" << word(base+0xc)
              << " raised=" << (shownClip && shownClip==word(obj+0xe4))
              << " mesh=" << (gun.bound(obj) ? gun.shape : 0);
    }
    trace << '\n';
}
bool enemyFlash(Location position) {
    constexpr DWORD effect=24;
    const auto table=word(0x5db1a0);
    if (!table || !std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z)) return false;
    const auto entry=table+32*effect;
    if (!*reinterpret_cast<const BYTE*>(entry+0x1c) || word(entry+12)==entry+12) return false;
    using Emit=void (__fastcall*)(DWORD,DWORD,const Location*,void*);
    reinterpret_cast<Emit>(0x48ad30)(effect,0,&position,nullptr);
    return true;
}


bool Bot::cast(DWORD obj,DWORD now,bool aimed,float range,unsigned enemyIndex) {
    if (now<powers.retry || now<next || held || rifle.continuing(now)) return false;
    const DWORD ctrl=word(obj+0x980);
    if (!ctrl || ctrl==0x658ab8 || word(ctrl)!=obj) return false;
    auto byte=[](DWORD a){return *reinterpret_cast<const BYTE*>(a);};
    auto readShort=[](DWORD a){return *reinterpret_cast<const short*>(a);};
    const DWORD hp=word(obj+0x18), essence=word(obj+0x4ac);
    const unsigned attack=byte(ctrl+0x14),defense=byte(ctrl+0x15);
    if (!powers.retry) {
        trace << "powerInit actor=" << number(this) << " attack=" << attack << " defense=" << defense
              << " essence=" << essence << " cost=" << readShort(ctrl+0x68)
              << " model=" << !!word(obj+0x4cc+0x484) << std::endl;
        powers.retry=now;
    }
    auto spell=powers.choose(now,hp,word(obj+0x1c),essence,attack,defense,
                             readShort(ctrl+0x68),aimed,range);
    if (spell==Power::none) return false;
    const bool heal=spell==Power::healing, fire=spell==Power::brimstone;
    const DWORD category=heal ? 1 : 0, index=fire ? 2 : 0;
    const DWORD effect=ctrl+(heal ? 0x158 : fire ? 0x110 : 0x60);
    const DWORD base=obj+0x4cc;
    if (word(effect)!=(heal ? 0x52945cu : fire ? 0x529654u : 0x5296fcu) ||
        !word(base+0x47c) || !word(base+0x484) || (word(base+0xc)&8)) return false;
    powers.retry=now+250;
    using Select=void (__thiscall*)(void*,DWORD,DWORD);
    using Ready=int (__thiscall*)(void*,DWORD);
    using Use=void (__thiscall*)(void*,DWORD);
    auto c=reinterpret_cast<void*>(ctrl);
    if (byte(ctrl+0xc+category)!=index)
        reinterpret_cast<Select>(0x4ad5e0)(reinterpret_cast<void*>(obj),category,index);
    if (byte(ctrl+0xc+category)!=index || word(ctrl+0x44+4*category)!=effect ||
        !reinterpret_cast<Ready>(0x4c6980)(c,category)) return false;
    reinterpret_cast<Use>(0x4c69f0)(c,category);
    reinterpret_cast<Use>(0x4c6a50)(c,category);
    DWORD after=word(obj+0x4ac);
    trace << "power=" << (heal ? "healing" : fire ? "brimstone" : "exorcist")
          << " actor=" << number(this) << " target=" << (heal ? number(this) : enemyIndex)
          << " ms=" << now << " before=" << essence << " after=" << after
          << " hp=" << hp << " healed=" << word(obj+0x18) << " range=" << range
          << " aimed=" << aimed << " attack=" << attack << " defense=" << defense
          << " cost=" << readShort(effect+8) << " timer=" << readShort(effect+6) << std::endl;
    if (after>=essence) return false;
    powers.spent(now,spell);
    firePose.remaining=0;
    next=now+500;
    return true;
}

DWORD loopDeadline=420000;
DWORD Bot::fight(DWORD member,DWORD obj,DWORD now,GearRoute& gear) {
    static const bool duel=_wgetenv(L"REQUIEMBOT_TEST_DUEL")!=nullptr;
    const DWORD host=word(human+0xb0);
    const bool observing=spectatorTest() && word(human+0x84)==3;
    if (!host || host==obj || word(host)!=0x5280e0 || word(host+0x2b8)!=human ||
        (!observing && word(human+0x84)!=2) || word(human+0xac)!=1 || word(0x5281ec)!=0x4ac1e0) return 0;
    using Sight=int (__fastcall*)(DWORD,const Location*,DWORD,DWORD,const Location*);
    auto sight=reinterpret_cast<Sight>(0x403c40);
    const DWORD room=word(obj+4);
    Location p{},q{};
    std::memcpy(&p,reinterpret_cast<void*>(obj+0x5c),sizeof p);
    DWORD enemy=host;
    unsigned enemyIndex=0;
    if (population>1 && room && word(room+0x50)) {
        auto rank=[&](DWORD candidate) {
            if (!word(candidate+0x18) || (word(candidate+0x14)&0x40)) return 0.f;
            Location pos{};
            std::memcpy(&pos,reinterpret_cast<void*>(candidate+0x5c),sizeof pos);
            auto aim=aimAt(p,pos);
            if (!aim.valid || !sight(obj,&aim.eye,room,candidate,&aim.center)) return 0.f;
            return targetRank(std::hypot(aim.distance,p.y-pos.y),candidate==target);
        };
        float best=observing ? 0.f : rank(host);
        for (unsigned i=0;i<population;++i) {
            if (&bots[i]==this) continue;
            const auto rival=bots[i].member;
            if (!rival) continue;
            DWORD opponent=word(rival+0xb0);
            if (!opponent || opponent==obj || opponent==host || word(opponent)!=0x5280e0 ||
                word(opponent+0x2b8)!=rival) continue;
            float score=rank(opponent);
            if (score>best || (!best && (target==opponent || (observing && enemy==host)))) {
                best=score;
                enemy=opponent;
                enemyIndex=i+1;
            }
        }
        if (enemy!=target) {
            tactics.expires=tactics.seenAt=tactics.stride=tactics.checkAt=tactics.resumeChase=0;
            engaging=false;
            lastHp=~0u;
            stopped=false;
            rifle={};
            target=enemy;
        }
    }
    if (firefight() && now>=poseAt) {
        poseAt=now+50;
        if (!observing && watched==member) {
            viewRoll.disable(word(0x6ac5e0));
            hostRoll.disable(host);
            if (this==bots && (word(host+0x2ac)&0x30)) {
                float roll{};
                std::memcpy(&roll,reinterpret_cast<void*>(host+0x34),sizeof roll);
                trace << "host strafe ms=" << now << " roll=" << roll << '\n';
            }
        }
        if (now>=1500 && word(obj+0x68)==0x528080) attachPose(obj);
        pose(obj,now,false);
        if (!observing && this==bots) pose(host,now,true);
    }
    const DWORD base=obj+0x4cc;
    if (word(base+0x490)!=obj) return 0;
    auto ptr=reinterpret_cast<void*>(base);
    using Action=void (__thiscall*)(void*);
    auto release=[&] {
        if (!held) return;
        reinterpret_cast<Action>(0x4fff30)(ptr);
        held=false;
    };
    if (!rifle.continuing(now)) release();
    std::memcpy(&q,reinterpret_cast<void*>(enemy+0x5c),sizeof q);
    const auto aim=aimAt(p,q);
    auto inv=inventory(obj);
    if (lowAmmoTest() && !testedReserve && now>=1800 && obj!=word(0x6ac5e0) &&
        owned(id)==this && word(obj+0x2b8)==member && inv.hp && inv.ammo[0]==100) {
        // One private fixture per bot. Only native pickups can replenish this slot.
        testedReserve=true;
        const WORD rounds=number(this)%2 ? 0 : 12;
        *reinterpret_cast<WORD*>(base+0x494)=rounds;
        inv=inventory(obj);
        trace << "reserveTest actor=" << number(this) << " ms=" << now
              << " rounds=" << inv.ammo[0] << std::endl;
    }
    unsigned choice=chooseWeapon(inv);
    const bool automatic=firefight();
    if (automatic && (inv.weapons&32) && inv.ammo[2] && aim.valid && room && word(room+0x50)
        && aim.distance>=48 && aim.distance<=200 && !rifle.continuing(now)) {
        // Check a corridor around the muzzle as well as the full center ray.
        bool lane=true;
        for (float side:{-2.f,2.f}) {
            float dx=(q.x-p.x)/aim.distance,dz=(q.z-p.z)/aim.distance;
            Location edge{p.x+dx*24+dz*side,aim.eye.y+(aim.center.y-aim.eye.y)*24/aim.distance,
                          p.z+dz*24-dx*side};
            if (!sight(obj,&aim.eye,room,enemy,&edge)) lane=false;
        }
        choice=chooseWeapon(inv,aim.distance,lane);
    }
    bool visible=false;
    Steering move{};
    float angles[2]{};
    std::memcpy(angles,reinterpret_cast<void*>(obj+0x2c),sizeof angles);
    if (!std::isfinite(angles[0]) || !std::isfinite(angles[1])) return 0;
    float body=angles[0];
    auto face=[&](float target,float pitch,bool combat) {
        using Orient=void (__thiscall*)(void*,float,float,float);
        bool aligned=true;
        if (firefight()) {
            auto& view=tactics.facing;
            aligned=view.steer(now,angles[0],angles[1],target,pitch,combat);
            target=view.yaw;
            pitch=view.pitch;
        }
        body=target;
        reinterpret_cast<Orient>(0x4ad7e0)(reinterpret_cast<void*>(obj),target,pitch,0);
        return aligned;
    };
    auto sample=[&](const char* event) {
        if (population>1) trace << "actor=" << number(this) << " target="
            << enemyIndex << ' ';
        trace << "combat=" << event << " ms=" << now << " botHp=" << word(obj+0x18)
              << " hostHp=" << word(enemy+0x18) << " hostDead=" << !!(word(enemy+0x14)&0x40)
              << " score=" << int(word(member+0xa8)) << " los=" << visible
              << " hostScore=" << int(word(human+0xa8)) << " armor=" << inv.armor
              << " mask=" << move.mask << " action=" << (move.event ? move.event : "none")
              << " range=" << aim.distance << " yaw=" << body << " targetYaw=" << aim.yaw << " pitch=" << aim.pitch
              << " weapon=" << choice << " ammo=" << inventory(obj).ammo[ammoSlot(choice)]
              << " essence=" << word(obj+0x4ac) << " owned=" << inv.weapons << " rockets=" << inv.ammo[2]
              << " shots=" << shots << " flags=" << word(base+0xc)
              << " pos=" << p.x << ',' << p.y << ',' << p.z
              << " host=" << q.x << ',' << q.y << ',' << q.z << std::endl;
        report=now+750;
        lastHp=word(enemy+0x18);
    };
    const bool down=(observing && enemy==host) || !word(enemy+0x18) || (word(enemy+0x14)&0x40);
    if (down) {
        release(); rifle={};
        tactics.expires=0;
        if (loopTest() && !firefight() && !stopped && int(word(member+0xa8))>=2 && gear.hits)
            loopDeadline=(std::min)(loopDeadline,now+12000);
        if (!stopped || now>=report) sample("down");
        stopped=true;
        if (!loopTest()) return 0;
    } else if (loopTest() && stopped) {
        stopped=false;
        sample("respawn");
    }
    if ((!loopTest() && (stopped || now>=95000)) || now<1800 ||
        !room || !word(room+0x50) || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return 0;
    visible=!down && aim.valid && sight(obj,&aim.eye,room,enemy,&aim.center)!=0;
    if (visible && gear.dm6) gear.contactAt=now;
    auto clear=[&](Location end){
        end.y+=3.5f;
        return sight(obj,&aim.eye,room,enemy,&end)!=0;
    };
    const bool shaft=testMap()==Tick0::Map::dm3;
    const bool shaftPickup=automatic && shaft && !visible && !patrol.ladder.active &&
        gear.finishing(now,p) && now-gear.started<1450 && std::abs(p.y-976)<2 &&
        std::abs(p.y-gear.goal.p.y)<2 && p.range(Ladder::entry)<=45 &&
        gear.goal.p.range(Ladder::entry)<=p.range(Ladder::entry)+10 && clear(gear.goal.p);
    const bool dm7=testMap()==Tick0::Map::dm7;
    const bool stairs=dm7 || testMap()==Tick0::Map::dm2 || testMap()==Tick0::Map::dm4;
    if (automatic && (dm1Routes() || shaft || stairs) && !shaftPickup) {
        auto& ladder=patrol.ladder;
        float heading=0;
        unsigned keys=0;
        const bool finishEntry=shaft && ladder.finishEntry(now,p,aim.distance);
        if (shaft && visible && !ladder.active && ladder.interruptedAt &&
            now-ladder.interruptedAt<12000 && aim.distance<95)
            ladder.retry=(std::max)(ladder.retry,unsigned(now+900));
        const bool available=(!visible || finishEntry) && need==Need::none && now>=recovery.escapeUntil &&
                             (shaft || !patrol.crossing(now)) && inv.hp>55;
        if (auto state=stairs ? ladder.cross(now,p,available && (ladder.active || !gear.finishing(now,p)),
                                               testMap()==Tick0::Map::dm2,clear,heading,keys,dm7)
                             : shaft ? ladder.shaftStep(now,p,available,clear,heading,keys)
                             : ladder.step(now,p,available,clear,heading,keys)) {
            if (!ladder.active || now==ladder.start || now>=ladder.report) {
                trace << "ladder=" << state << " actor=" << number(this) << " ms=" << now
                      << " pos=" << p.x << ',' << p.y << ',' << p.z << " keys=" << keys
                      << " contact=" << !!(word(obj+0x78)&0x2000) << " visible=" << visible << " hp=" << inv.hp << '\n';
                ladder.report=now+180;
            }
            if (shaft) patrol.climb.clear();
            if (ladder.active) {
                release();
                rifle={};
                gear.goal={};
                gear.graph.last=~0u;
                recovery={};
                tactics.expires=0;
                patrol.next=patrol.lootUntil=patrol.exploreUntil=0;
                face(heading,0,false);
                return std::abs(std::remainder(heading-body,360.f))<18 ? keys : 0;
            }
        }
    }
    bool aligned=true;
    if (firefight()) {
        tactics.observe(now,inv,dm1Routes());
        if (visible) {
            aligned=face(aim.yaw,aim.pitch,true);
            move=tactics.track(now,p,q,clear,std::remainder(body-aim.yaw,360.f));
        }
        if (tactics.hurt) sample("hurt");
    }
    Passage passage;
    if (automatic) passage=clear;
    Passage low=[&](Location end){
        Location from=p;
        from.y+=2.6f;
        end.y+=2.6f;
        return sight(obj,&from,room,enemy,&end)!=0;
    };
    if (automatic && !visible && testMap()==Tick0::Map::dm4 &&
        !gear.finishing(now,p) && !tactics.expires) {
        static const bool testApproach=spectatorTest() && _wgetenv(L"REQUIEMBOT_TEST_GALLERY");
        Location gate{};
        bool lower=patrol.lowerBend(now,p,now<recovery.escapeUntil,passage,low,gate);
        bool free=!lower && now>=recovery.escapeUntil;
        bool upper=free && need==Need::none && patrol.gallery(now,p,passage,low,gate);
        bool approach=free && !upper && need==Need::none && testApproach &&
                      patrol.approachGallery(now,p,passage,low,gate);
        if (lower || upper || approach || (free && patrol.westRamp(now,p,passage,low,gate))) {
            patrol.remember(p);
            release();
            rifle={};
            const float turn=aimAt(p,gate).yaw;
            face(turn,0,false);
            if (now>=chaseAt) {
                trace << (lower ? "ramp=lower actor=" : approach ? "ramp=approach actor=" :
                          upper && now<patrol.forkUntil ? "ramp=fork actor=" :
                          upper ? "ramp=gallery actor=" : "ramp=west actor=") << number(this) << " ms=" << now
                      << " pos=" << p.x << ',' << p.y << ',' << p.z << '\n';
                chaseAt=now+200;
            }
            return routeMask(turn-body);
        }
    }
    if (automatic && !visible && (gear.dm2 || gear.dm6 || dm7) &&
        (need==Need::none || (gear.dm2 && p.x<1980 && gear.goal.p.x>=1980)) &&
        !gear.finishing(now,p)) {
        Location gate{};
        bool jump=false;
        bool south=gear.dm2 && need==Need::none && patrol.southDoor(now,p,passage,low,gate);
        bool ledge=gear.dm6 && patrol.eastLedge(now,p,now<recovery.escapeUntil,passage,low,gate,jump);
        bool exiting=gear.dm2 ? (south || patrol.ladderExit(now,p,passage,low,gate)) :
                     gear.dm6 && (ledge || patrol.supplyExit(now,p,passage,low,gate) ||
                                  patrol.armorExit(now,p,now<recovery.escapeUntil,passage,low,gate));
        bool guide=exiting || (gear.dm2 ? patrol.basin(now,p,passage,gate,jump) :
                   dm7 ? patrol.deck(now,p,passage,low,gate) : patrol.upperLane(now,p,passage,low,gate));
        bool step=!guide && gear.dm2 && patrol.lowerStep(now,p,gear.goal,passage,low,gate);
        bool bend=!guide && !step && !dm7 && need==Need::none && patrol.bend(now,p,gear.dm2,passage,low,gate);
        if (guide || bend || step) {
            patrol.remember(p);
            release();
            rifle={};
            const float turn=aimAt(p,gate).yaw;
            face(turn,0,false);
            if (now>=chaseAt) {
                trace << "ramp=" << (ledge ? "ledge" : south ? "south" : exiting ? "exit" : step ? "step" : bend ? "bend" : gear.dm2 ? "basin" : dm7 ? "deck" : p.z>2100 ? "north" : "room")
                      << " actor=" << number(this) << " ms=" << now << " pos=" << p.x << ',' << p.y << ',' << p.z
                      << " jump=" << jump << '\n';
                chaseAt=now+200;
            }
            return routeMask(turn-body) | (jump ? 0x400u : 0u);
        }
    }
    if (automatic && gear.dm6 && !visible && need==Need::none && !gear.finishing(now,p)) {
        Location gate{};
        if (patrol.walkway(now,p,passage,low,gate)) {
            release();
            rifle={};
            const float turn=aimAt(p,gate).yaw;
            face(turn,0,false);
            if (now>=chaseAt) {
                trace << "ramp=walkway actor=" << number(this) << " ms=" << now
                      << " pos=" << p.x << ',' << p.y << ',' << p.z << '\n';
                chaseAt=now+200;
            }
            return routeMask(turn-body);
        }
    }
    auto travel=[&](Steering cmd,bool aiming=false) -> DWORD {
        if (!cmd.mask) return 0;
        float desired=angles[0]+cmd.turn;
        Location kitGate{};
        if (automatic && gear.dm2 && !visible && !aiming && cmd.mask==1 && now>=recovery.escapeUntil &&
            Patrol::kitTurn(p,gear.goal,passage,low,kitGate)) {
            desired=aimAt(p,kitGate).yaw;
            face(desired,0,false);
            return routeMask(desired-body);
        }
        // The steering probes can reach past a kit into the wall behind it.
        if (automatic && (dm1Routes() || gear.scout) && (!visible || aiming) && cmd.mask==1 && gear.goal.id &&
            (gear.dm2 || gear.dm6 || supplies(Need::health,gear.goal.type)) && now-gear.gain<300 &&
            std::abs(p.y-gear.goal.p.y)<2 && p.range(gear.goal.p)<17 &&
            passage(gear.goal.p) && low(gear.goal.p)) {
            desired=aimAt(p,gear.goal.p).yaw;
            if (!aiming) face(desired,0,false);
            return routeMask(desired-body);
        }
        if (automatic && cmd.mask==1) {
            Location lane{};
            if (gear.dm6 && !aiming && !visible && !gear.finishing(now,p) &&
                now>=recovery.escapeUntil && Patrol::eastLane(p,desired,passage,low,lane)) {
                desired=aimAt(p,lane).yaw;
                if (now>=chaseAt) {
                    trace << "ramp=east actor=" << number(this) << " ms=" << now << '\n';
                    chaseAt=now+250;
                }
            }
            if (gear.dm2 && !aiming && !visible && !gear.finishing(now,p) &&
                now>=recovery.escapeUntil && Patrol::northTurn(p,desired,passage,low,lane)) {
                const auto turn=aimAt(p,lane).yaw;
                face(turn,0,false);
                return routeMask(turn-body);
            }
            if (gear.dm2 && !aiming && !visible && !gear.finishing(now,p) &&
                now>=recovery.escapeUntil && patrol.throughLane(now,p,desired,gear.goal.id,passage,low,lane)) {
                desired=aimAt(p,lane).yaw;
                if (now>=chaseAt) {
                    trace << "ramp=lowerLane actor=" << number(this) << " ms=" << now << '\n';
                    chaseAt=now+250;
                }
            }
            unsigned lastHold=recovery.holdUntil;
            unsigned lastSlide=recovery.slideUntil;
            desired=recovery.steer(now,p,desired,clear,aiming ? nullptr : &patrol,low,dm1Routes(),aiming ? nullptr : gear.shared,shaft,gear.dm5,
                                   gear.scout && !gear.goal.id && !tactics.expires && need==Need::none);
            if (lastSlide!=recovery.slideUntil)
                trace << "steer=slide actor=" << number(this) << " ms=" << now
                      << " pos=" << p.x << ',' << p.y << ',' << p.z << '\n';
            if (lastHold!=recovery.holdUntil)
                trace << "steer=avoid actor=" << number(this) << " ms=" << now
                      << " turn=" << std::remainder(desired-angles[0]-cmd.turn,360.f) << '\n';
        }
        if (!aiming) face(std::fmod(desired+720,360.f),0,false);
        // Move along the corridor even while the body catches up with a sharp turn.
        return automatic && cmd.mask==1 ? routeMask(desired-body) : cmd.mask;
    };
    auto loot=[&]() {
        auto items=pickups(true);
        if (population>1) for (auto& rival:bots) {
            if (&rival==this || !rival.member || !rival.gear.goal.id) continue;
            for (auto& item:items)
                if (rival.gear.claims(now,item.id)) item.contested=true;
        }
        return items;
    };
    auto followUp=[&](const Item& first) {
        if (!automatic || visible || !first.id || patrol.crossing(now) ||
            !gear.followUp(now,p,first,inv,loot(),patrol,passage,low)) return false;
        patrol.pocketUntil=patrol.rocketUntil=patrol.exploreUntil=0;
        patrol.lootUntil=now+1800;
        const bool health=dm1Routes() && supplies(Need::health,gear.goal.type) && p.range(gear.goal.p)<=14;
        supplyRetry=now+(health ? 750 : 450);
        if (health) tactics.expires=0;
        need=Need::none;
        trace << "pair=start actor=" << number(this) << " ms=" << now
              << " first=" << first.id << " next=" << gear.goal.id << " leg=" << (gear.secondId ? 2 : 3) << '\n';
        return true;
    };
    if (automatic) patrol.remember(p);
    if (automatic && !visible) {
        const bool exiting=testMap()==Tick0::Map::dm5 && need==Need::none &&
            (now<patrol.rocketUntil || now<patrol.pocketUntil);
        bool divert=!exiting && need==Need::none && !patrol.crossing(now) &&
            (!gear.goal.id || (p.range(gear.goal.p)>16 && !gear.finishing(now,p))) &&
            recovery.closingLoop(now,p,!shaft && !tactics.expires);
        if (divert) {
            recovery.count=recovery.holdUntil=recovery.checkAt=0;
            recovery.escapeUntil=now+1400;
        }
        if (auto event=divert ? "divert" : recovery.observe(now,p,angles[0],exiting)) {
            if (!divert) gear.failed(now,p);
            patrol.failedRoute(now,p);
            trace << "steer=" << event << " actor=" << number(this) << " ms=" << now
                  << " pos=" << p.x << ',' << p.y << ',' << p.z << std::endl;
            if (gear.goal.id) gear.delays.push_back({gear.goal.p,now+12000});
            gear.goal={};
            gear.graph.last=~0u;
            tactics.expires=0;
            need=Need::none;
            supplyRetry=recovery.escapeUntil;
            engaging=false;
        }
    }
    if (automatic && visible) {
        recovery.count=0;
        patrol.pocketUntil=patrol.rocketUntil=0;
        patrol.rampDirection=0;
    }
    if (automatic) {
        const auto wanted=resupply(inv,visible);
        const bool emergency=inv.hp<=55 && need!=Need::health;
        if (need!=Need::none && (emergency || now>=supplyUntil)) {
            if (gear.goal.id && now>=supplyUntil) gear.delays.push_back({gear.goal.p,now+10000});
            gear.goal={};
            need=Need::none;
            supplyRetry=emergency ? 0 : now+1500;
        }
        const bool committed=patrol.crossing(now);
        if (committed && wanted!=Need::none && now>=supplyRetry) {
            trace << "ramp=hold actor=" << number(this) << " ms=" << now
                  << " hp=" << inv.hp << " health=" << (wanted==Need::health) << '\n';
            supplyRetry=now+300;
        }
        Steering cmd{};
        bool starting=false;
        const float tripLimit=supplyLimit(wanted,inv,shaft);
        const bool finishPickup=!visible && tripLimit<190.f &&
            (gear.finishing(now,p) || now+1300<patrol.exitUntil);
        if (!committed && !finishPickup && need==Need::none && wanted!=Need::none && now>=supplyRetry) {
            auto suppliesHere=loot();
            starting=gear.startSupply(now,p,angles[0],inv,suppliesHere,wanted,
                                      visible ? &q : nullptr,passage,&patrol,cmd,tripLimit);
            if (!starting) supplyRetry=now+1200;
        }
        if (starting) {
            need=wanted;
            supplyUntil=now+7500;
            patrol.rampDirection=0;
            patrol.climb.clear();
            tactics.expires=0;
            engaging=false;
            recovery={};
        }
        if (need!=Need::none) {
            auto old=starting ? Item{} : gear.goal;
            if (!starting)
                cmd=gear.step(now,p,angles[0],inv,pickups(true),true,need,visible ? &q : nullptr,passage,&patrol);
            auto item=gear.goal.id ? gear.goal : old;
            if (cmd.event && item.id)
                trace << "supply=" << cmd.event << " actor=" << number(this) << " ms=" << now
                      << " type=" << item.type << " item=" << item.id << " hp=" << inv.hp
                      << " rounds=" << inv.ammo[0] << " rockets=" << inv.ammo[2]
                      << " before=" << gear.before << " after=" << gear.after
                      << " range=" << p.range(item.p) << " los=" << visible << std::endl;
            if (cmd.event && std::strcmp(cmd.event,"collected")==0) {
                patrol.collected(now,p);
                if (followUp(item)) return travel({1,aimAt(p,gear.goal.p).yaw-angles[0],"pair"});
            }
            if (!shaft && cmd.event && std::strcmp(cmd.event,"collected")==0) {
                patrol.next=0;
                patrol.exploreUntil=now+700;
            }
            if (!gear.goal.id || (need==Need::health && inv.hp>75) ||
                (visible && need!=Need::health && wanted==Need::none)) {
                gear.goal={};
                need=Need::none;
                if (!shaft && cmd.event && std::strcmp(cmd.event,"defer")==0) {
                    // Leave the failed corner before considering another destination.
                    patrol.rememberCorner(now,p);
                    patrol.explore(now);
                    patrol.exploreUntil=supplyRetry=now+1450;
                } else supplyRetry=now+(old.id ? 300 : 1200);
            } else if (visible && choice) {
                move={unsigned(travel(cmd,true)),0,"withdraw"};
            } else {
                release();
                rifle={};
                if (visible) {
                    if (aligned || inv.hp<=55) cast(obj,now,aligned,aim.distance,enemyIndex);
                    return travel(cmd,true);
                }
                cast(obj,now,false,aim.distance,enemyIndex);
                return travel(cmd);
            }
        }
    }
    bool fightStop=false;
    if (automatic && (!dm1Routes() || gear.fightUntil || (inv.hp<140 && !patrol.crossing(now))) && visible && choice && need==Need::none && inv.hp>55 &&
        aim.distance>(gear.scout ? 7 : dm1Routes() ? 12 : 18) && (gear.fightUntil || now>=gear.fightCheck)) {
        auto items=loot();
        if (gear.scout && aim.distance<=12 && !gear.fightUntil) for (auto& i:items)
            if (p.range(i.p)>13) i.available=false;
        if (dm1Routes() && !gear.fightUntil) for (auto& i:items)
            if (!supplies(Need::health,i.type) || p.range(i.p)>21) i.available=false;
        if (!gear.fightUntil && gear.fightPickup(now,p,inv,items,passage,low))
            trace << "fightPickup=start actor=" << number(this) << " ms=" << now
                  << " item=" << gear.goal.id << '\n';
        if (gear.fightUntil && gear.goal.id) {
            auto stop=gear.goal;
            auto cmd=gear.step(now,p,body,inv,items,true,Need::none,nullptr,passage,&patrol);
            if (cmd.event && std::strcmp(cmd.event,"collected")==0) {
                patrol.collected(now,p);
                trace << "loop=collected ms=" << now << " actor=" << number(this) << " target=" << stop.id
                      << " type=" << stop.type << " before=" << gear.before << " after=" << gear.after
                      << " range=" << p.range(stop.p) << " fight=1\n";
            } else if (now<gear.fightUntil && gear.goal.id==stop.id && p.range(stop.p)<(shaft ? 28 : gear.scout ? 25 : dm1Routes() ? 23 : 20) &&
                       passage(stop.p) && low(stop.p)) {
                fightStop=true;
                move={routeMask(aimAt(p,stop.p).yaw-body),0,"pickup"};
            }
            if (!fightStop) gear.goal={};
        }
    }
    if (!fightStop) gear.fightUntil=0;
    if (automatic && visible && choice) {
        auto& drive=tactics.drive;
        const auto previous=drive.until;
        const bool tight=dm1Routes();
        const unsigned delay=shaft ? 225 : tight ? (now+400<tactics.dodgeUntil ? 170 : 115) : 165;
        // Both probes to the kit passed above. A shoulder beyond it can hit the wall.
        const bool reachKit=(tight || gear.scout) && fightStop && p.range(gear.goal.p)<(gear.scout ? 16 : 11) && now-gear.gain<180;
        if (reachKit) drive={};
        else move=drive.steer(now,p,body,move,passage,low,delay,tight,&patrol);
        if (move.event && std::strcmp(move.event,"retrace")==0)
            trace << "combat=retrace actor=" << number(this) << " ms=" << now
                  << " pos=" << p.x << ',' << p.y << ',' << p.z << '\n';
        if (drive.until && drive.until!=previous)
            trace << "steer=combatStep actor=" << number(this) << " ms=" << now
                  << " mask=" << move.mask << " pos=" << p.x << ',' << p.y << ',' << p.z << '\n';
    }
    if (!visible || !aligned || choice!=2) { release(); rifle={}; }
    if (firefight() && cast(obj,now,visible && aligned,aim.distance,enemyIndex))
        return move.mask;
    if (!down && (now>=report || lastHp!=word(enemy+0x18))) sample("track");
    if (loopTest()) {
        if (!visible || !choice) {
            if (engaging) {
                sample("resume");
                engaging=false;
                patrol.next=patrol.lootUntil=patrol.exploreUntil=0;
            }
            const float yaw=angles[0];
            if (automatic && gear.dm2 && !visible && need==Need::none && !gear.goal.id &&
                now>=recovery.escapeUntil && !tactics.expires) {
                Location gate{};
                if (patrol.kitExit(now,p,passage,low,gate)) {
                    const float turn=aimAt(p,gate).yaw;
                    face(turn,0,false);
                    if (now>=chaseAt) {
                        trace << "ramp=kits actor=" << number(this) << " ms=" << now << '\n';
                        chaseAt=now+250;
                    }
                    return routeMask(turn-body);
                }
            }
            if (automatic && !visible && testMap()==Tick0::Map::dm6 && need==Need::none &&
                !gear.finishing(now,p)) {
                Location gate{};
                if (patrol.upperExit(now,p,now<recovery.escapeUntil,passage,low,gate)) {
                    const float turn=aimAt(p,gate).yaw;
                    face(turn,0,false);
                    if (now>=chaseAt) {
                        trace << "ramp=upper actor=" << number(this) << " ms=" << now
                              << " pos=" << p.x << ',' << p.y << ',' << p.z << '\n';
                        chaseAt=now+250;
                    }
                    return routeMask(turn-body);
                }
            }
            if (automatic && !visible && testMap()==Tick0::Map::dm5 && need==Need::none &&
                (!gear.goal.id || p.range(gear.goal.p)>18)) {
                Location gate{};
                if (patrol.lowerExit(now,p,now<patrol.exitUntil,passage,low,gate)) {
                    const float turn=aimAt(p,gate).yaw;
                    face(turn,0,false);
                    if (now>=chaseAt) {
                        trace << "ramp=lower actor=" << number(this) << " ms=" << now
                              << " pos=" << p.x << ',' << p.y << ',' << p.z << '\n';
                        chaseAt=now+250;
                    }
                    return routeMask(turn-body);
                }
            }
            // Do not chase a lost target back through a just-cleared lane.
            if (automatic && !visible && tactics.expires && !gear.dm1 &&
                ((((gear.dm6 && p.y<1024) || (testMap()==Tick0::Map::dm4 && std::abs(p.y-1064)<1)) &&
                  now<recovery.holdUntil &&
                  !passage(tactics.seen) && !low(tactics.seen)) ||
                 patrol.doublesBack(now,p,tactics.seen) ||
                 (gear.finishing(now,p) && p.range(gear.goal.p)<22 && passage(gear.goal.p) && low(gear.goal.p))))
                tactics.expires=0;
            if (firefight() && !down && choice && !visible && tactics.expires && !shaftPickup) {
                const bool mutual=enemyIndex && number(this)>enemyIndex &&
                    bots[enemyIndex-1].target==obj && bots[enemyIndex-1].tactics.expires>now;
                move=tactics.pursue(now,p,yaw,clear,mutual);
                if (!move.mask && move.event)
                    trace << "chase=" << move.event << " actor=" << number(this) << " target="
                          << enemyIndex << " ms=" << now << '\n';
                if (move.mask) {
                    auto pursuit=travel(move);
                    if (now>=chaseAt) { sample("pursue"); chaseAt=now+250; }
                    return pursuit;
                }
            }
            Steering cmd{};
            if (automatic && !visible && now>=recovery.escapeUntil && need==Need::none &&
                (!gear.goal.id || !p.nearFloor(gear.goal.p) || p.range(gear.goal.p)>24) &&
                dm1Routes() && patrol.onBend(now,p,yaw,cmd)) {
                if (gear.goal.id) gear.goal={};
                patrol.climb.clear();
                gear.visit(p);
                if (now>=chaseAt) {
                    trace << "bend=" << patrol.rampStep << " actor=" << number(this)
                          << " ms=" << now << " direction=" << patrol.rampDirection << '\n';
                    chaseAt=now+300;
                }
                Location gate{};
                if (patrol.southGate(p,passage,low,gate) && !recovery.pressed(now,p,225)) {
                    const float heading=aimAt(p,gate).yaw;
                    face(heading,0,false);
                    return routeMask(heading-body);
                }
                return travel(cmd);
            }
            if (automatic && !visible && !gear.goal.id && now>=recovery.escapeUntil &&
                patrol.rocketExit(now,p,yaw,passage,cmd)) {
                gear.visit(p);
                if (now>=chaseAt) {
                    trace << "ramp=rocket actor=" << number(this) << " ms=" << now
                          << " pos=" << p.x << ',' << p.y << ',' << p.z << '\n';
                    chaseAt=now+300;
                }
                return travel(cmd);
            }
            bool finishing=shaftPickup;
            if (shaftPickup) {
                patrol.climb.clear();
                patrol.exploreUntil=0;
            }
            if (shaft && automatic && now>=recovery.escapeUntil && std::abs(p.y-976)<2 &&
                !patrol.ladder.active && p.range(Ladder::entry)>32 && inv.hp>55 && now>=patrol.ladder.retry) {
                finishing=gear.goal.id && p.range(gear.goal.p)<43 && std::abs(p.y-gear.goal.p.y)<2 &&
                          now-gear.started<2200 && now-gear.gain<450;
                if (!finishing && now>=gear.nextStop &&
                    gear.onWay(now,p,Ladder::entry,inv,pickups(true),passage)) {
                    finishing=true;
                    trace << "shaftStop=" << gear.goal.id << " actor=" << number(this) << " ms=" << now << '\n';
                }
                if (finishing) {
                    patrol.climb.clear();
                    patrol.exploreUntil=0;
                    patrol.lootUntil=now+500;
                }
            }
            const bool starting=patrol.climb.empty();
            const bool climbing=now>=recovery.escapeUntil &&
                ((dm1Routes() && (!automatic || !starting || !gear.finishing(now,p)) && patrol.ascend(now,p,yaw,gear.network(),cmd,firefight(),passage)) ||
                 (shaft && automatic && !finishing && inv.hp>55 && now>4500 &&
                  patrol.toShaft(now,p,yaw,gear.network(),cmd,passage)));
            if (climbing) {
                if (starting)
                    trace << "loop=climb ms=" << now << " steps=" << patrol.climb.size() << std::endl;
                gear.goal={};
                gear.visit(p);
                patrol.explore(now);
                // Resume pickup checks promptly if an ascent ends or times out.
                if (automatic) patrol.exploreUntil=now+550;
            } else if (now>=patrol.exploreUntil) {
                if (!patrol.lootUntil) patrol.lootUntil=now+(firefight() ? 8500 : 8000);
                auto old=gear.goal;
                auto options=loot();
                if (dm7 && now<patrol.deckRetry) {
                    for (auto& item:options) if (patrol.deckReturn(now,p,item.p)) {
                        if (item.id==old.id) {
                            gear.goal={};
                            trace << "deck=release actor=" << number(this) << " ms=" << now << " target=" << item.id << '\n';
                        }
                        item.available=false;
                    }
                }
                if (!old.id && testMap()==Tick0::Map::dm5 && now<patrol.exitUntil) {
                    // Let the bot leave the pickup lane before planning a long detour.
                    for (auto& item:options)
                        if (p.range(item.p)>90 || patrol.reversesExit(now,p,item.p)) item.available=false;
                }
                cmd=gear.step(now,p,yaw,inv,options,firefight(),Need::none,nullptr,passage,&patrol);
                auto item=gear.goal.id ? gear.goal : old;
                if (automatic && item.id && item.id!=old.id) patrol.lootUntil=now+8500;
                if (cmd.event)
                    trace << "loop=" << cmd.event << " ms=" << now << " actor=" << number(this) << " target=" << item.id
                          << " type=" << item.type << " before=" << gear.before << " after=" << gear.after
                          << " range=" << p.range(item.p) << " vertical=" << item.p.y-p.y
                          << " steps=" << gear.path.size() << std::endl;
                if (automatic && cmd.event && std::strcmp(cmd.event,"collected")==0)
                {
                    patrol.collected(now,p);
                    if (followUp(item)) return travel({1,aimAt(p,gear.goal.p).yaw-yaw,"pair"});
                    if (gear.dm2 && supplies(Need::health,item.type) && p.x<2040 && p.z>=1464 &&
                        p.z<=1473 && p.x>=2031 && std::abs(p.y-944)<1)
                        patrol.kitExitUntil=now+1750;
                    if (testMap()==Tick0::Map::dm5 && item.type==24 && p.x>2560 && p.x<2592 &&
                        std::abs(p.y-1064)<1 && p.z>1434 && p.z<1447) patrol.rocketUntil=now+3300;
                }
                // Allow a nearly complete long trip to finish while still making progress.
                const bool closing=automatic && gear.goal.id && p.nearFloor(gear.goal.p) &&
                    p.range(gear.goal.p)<45 && now-gear.gain<450 && now-gear.started<11500;
                if (!gear.goal.id || (now>=patrol.lootUntil && !closing)) {
                    if (gear.goal.id && firefight()) gear.delays.push_back({gear.goal.p,now+9000});
                    gear.goal={};
                    patrol.explore(now);
                    if (firefight()) patrol.exploreUntil=now+(gear.hits!=0 && cmd.event &&
                        std::strcmp(cmd.event,"collected")==0 ? (shaft || gear.dm5 || gear.scout ? 250 : 400) : (gear.scout ? 300 : shaft || gear.dm5 ? 500 : 850));
                }
            }
            if (!climbing && now<patrol.exploreUntil) {
                gear.visit(p);
                if (automatic && need==Need::none && !tactics.expires && now>=recovery.escapeUntil &&
                    gear.rally(now,p,passage,low,patrol)) {
                    if (now>=chaseAt) {
                        trace << "rally=lane actor=" << number(this) << " ms=" << now << '\n';
                        chaseAt=now+450;
                    }
                    cmd={1,aimAt(p,gear.rallyPoint).yaw-yaw,"rally"};
                } else cmd=patrol.walk(now,p,yaw,clear,gear.shared);
            }
            return travel(cmd);
        }
        if (need==Need::none) recovery={};
        if (!engaging && need==Need::none) {
            patrol.climb.clear();
            if (!fightStop) gear.goal={};
            gear.graph.last=~0u;
            engaging=true;
            sample("engage");
        }
    }
    if (!visible) {
        if (duel && !loopTest() && now>=retryAt && attempts<16 && !shots && inv.hp>0 && inv.hp<=250 &&
            word(0x5282e0)==0x4a9700) {
            // Isolated fixture only. Retry separated spawns before the first shot.
            ++attempts;
            retryAt=now+5000;
            sample("retry");
            using Damage=void (__thiscall*)(void*,int,DWORD);
            reinterpret_cast<Damage>(0x4a9700)(reinterpret_cast<void*>(obj),int(inv.hp),0);
            roam={};
            return 0;
        }
        auto cmd=roam.step(now,{p.x,p.z});
        if (cmd.turn) {
            float yaw{};
            std::memcpy(&yaw,reinterpret_cast<void*>(obj+0x2c),sizeof yaw);
            using Orient=void (__thiscall*)(void*,float,float,float);
            reinterpret_cast<Orient>(0x4ad7e0)(reinterpret_cast<void*>(obj),std::fmod(yaw+cmd.turn+360,360.f),0,0);
        }
        return cmd.mask;
    }
    roam={};
    if (!firefight()) face(aim.yaw,aim.pitch,true);
    if (firefight()) {
        if (now>=motionAt) { sample("motion"); motionAt=now+150; }
    }
    auto actor=reinterpret_cast<void*>(obj);
    if (!aligned || !choice || now<next) return move.mask;
    const DWORD desired=base+0x1c+choice*0x8c;
    if (!word(desired) || !word(desired+4) || word(desired+0x48)!=choice) {
        if (now+750==report) sample("unavailable");
        return 0;
    }
    if (word(base+0x47c)!=desired) {
        using Select=void (__thiscall*)(void*,DWORD);
        reinterpret_cast<Select>(0x4aa170)(actor,choice);
        sample("select");
        next=now+250;
        return move.mask;
    }
    if (word(base+0xc)&8) return move.mask;
    using Ready=int (__thiscall*)(void*);
    reinterpret_cast<Action>(0x500160)(ptr);
    if (reinterpret_cast<Ready>(0x501530)(ptr)) {
        auto cue=reinterpret_cast<volatile short*>(desired+0x50);
        const short soundId=*cue;
        const DWORD mixer=word(0x669378);
        // A bot's opponent can be far from the human listener.
        Location listener{};
        std::memcpy(&listener,reinterpret_cast<void*>(host+0x5c),sizeof listener);
        const float distanceToHost=listenerRange(p,listener);
        const bool local=firefight() && mixer && (*reinterpret_cast<const BYTE*>(mixer)&1) &&
            closeEffect(choice,soundId,distanceToHost);
        // Suppress only the bot descriptor's positional request during this trigger.
        if (local) *cue=-1;
        reinterpret_cast<Action>(0x4ffca0)(ptr);
        if (local) *cue=soundId;
        held=true;
        next=now+250;
        if (inventory(obj).ammo[ammoSlot(choice)]<inv.ammo[ammoSlot(choice)]) {
            if (firefight()) {
                firePose.shot();
                next=now+(choice==2 ? rifle.fired(now) : choice==5 ? 1050u : tactics.burst.delay(now));
                using Effect=WORD (__thiscall*)(void*,int,DWORD);
                const WORD channel=local ? reinterpret_cast<Effect>(0x4ebc60)(
                    reinterpret_cast<void*>(mixer),soundId,0) : 0;
                const bool flash=choice!=5 && enemyFlash(muzzlePoint(aim.eye,body,tactics.facing.pitch,choice));
                trace << "weaponCue=" << soundId << " ms=" << now << " delay=" << next-now
                      << " listenerRange=" << distanceToHost << " actor=" << number(this)
                      << " local=" << local << " channel=" << channel << " flashRequested=" << flash << std::endl;
            }
            ++shots;
            sample("shot");
        }
        else sample("trigger");
    }
    return move.mask;
}

struct Survey {
    Exploration data;
    const char* key=Tick0::key(testMap());
    fs::path file=fs::path(_wgetenv(L"LOCALAPPDATA"))/"requiembot"/(std::string(key)+".waypoints");
    unsigned due=5000;
    Survey() {
        std::ifstream in(file);
        bool loaded=in && data.load(in,key);
        if (!loaded && dm1Routes()) {
            data.map.seed();
            data.map.seedSouthRamp();
        }
        if (loaded && testMap()==Tick0::Map::dm2) data.compact();
        trace<<"survey="<<key<<" loaded="<<loaded<<" nodes="<<data.map.nodes.size()<<std::endl;
    }
    void checkpoint(unsigned now) {
        if (now<due || data.map.nodes.empty()) return;
        due=now+10000;
        auto temp=file;
        temp+=L".tmp";
        std::ofstream out(temp);
        if (testMap()==Tick0::Map::dm2) {
            Exploration snapshot;
            snapshot.map.nodes=data.map.nodes;
            snapshot.compact();
            snapshot.save(out,key);
        } else data.save(out,key);
        out.close();
        bool valid=false;
        if (out) {
            std::ifstream in(temp);
            Exploration check;
            valid=check.load(in,key);
        }
        bool saved=valid && MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
        unsigned edges=0,slopes=0,drops=0;
        for (auto& n:data.map.nodes) for (auto j:n.links) {
            ++edges;
            auto b=data.map.nodes[j].p;
            float dy=std::abs(b.y-n.p.y);
            if (dy>1+n.p.range(b)*.5f) ++drops;
            else if (dy>1) ++slopes;
        }
        trace<<"survey="<<key<<" ms="<<now<<" saved="<<saved<<" nodes="<<data.map.nodes.size()
             <<" links="<<edges<<" slopes="<<slopes<<" drops="<<drops<<" failures="<<data.map.failCount<<" corners="<<data.map.cornerCount<<" riskHits="<<data.map.riskHits<<std::endl;
    }
};
void Bot::control(DWORD member,DWORD elapsed,bool trial) {
    const DWORD obj=word(member+0xb0);
    if (!obj || word(obj)!=0x5280e0 || word(obj+0x2b8)!=member ||
        !word(human+0xb0) || obj==word(human+0xb0) || word(0x5c774c)!=1) return;
    if (!initial) initial=obj;
    if (initial!=obj) return;
    auto record=[&](const char* label) {
        float v[3]{};
        std::memcpy(v,reinterpret_cast<void*>(obj+0x5c),sizeof v);
        trace << label << " ms=" << elapsed << " hp=" << word(obj+0x18)
              << " dead=" << !!(word(obj+0x14)&0x40) << " pos=" << v[0] << ',' << v[1] << ',' << v[2]
              << " humanHp=" << word(word(human+0xb0)+0x18) << std::endl;
    };
    const bool allowed=!word(game+0x238) && !word(game+0x864);
    if (trial && allowed && word(0x5282e0)==0x4a9700 && word(human+0xb0) &&
        !(word(obj+0x14)&0x40) && ((stage==0 && elapsed>=4000 && word(obj+0x18)==100) ||
        (stage==1 && elapsed>=8000 && word(obj+0x18)==75))) {
        record("before");
        using Damage=void (__thiscall*)(void*,int,DWORD);
        reinterpret_cast<Damage>(0x4a9700)(reinterpret_cast<void*>(obj),stage==0 ? 25 : 75,0);
        ++stage;
        record("after");
    }
    const bool dead=(word(obj+0x14)&0x40)!=0;
    if (dead!=seenDead) {
        seenDead=dead;
        record(dead ? "death" : "alive");
        if (trial && !dead && stage==2 && word(obj+0x18)==100) {
            stage=3;
            stopAt=elapsed+3000;
        }
    }
    const bool walk=stage==3 && elapsed>=stopAt-1000 && elapsed<stopAt;
    DWORD mask=input.step(elapsed,dead,allowed,walk);
    static NavigationTest nav;
    static PickupRoute route;
    if (loopTest()) {
        static Survey survey;
        gear.shared=&survey.data.map;
        gear.dm1=dm1Routes();
        gear.dm2=testMap()==Tick0::Map::dm2;
        gear.dm6=testMap()==Tick0::Map::dm6;
        gear.scout=gear.dm2 || testMap()==Tick0::Map::dm4 || gear.dm6;
        gear.dm5=testMap()==Tick0::Map::dm5;
        gear.deepDrops=testMap()==Tick0::Map::dm3;
        // Spawn placement can be several units above the floor.
        if (dead || !allowed || ((gear.scout || testMap()==Tick0::Map::dm7) && patrol.ladder.active && patrol.ladder.mounted) || (population>1 && needsSpawnCheck)) {
            track={};
            sampleMapAt=elapsed+700;
        } else if (elapsed>=sampleMapAt) {
            sampleMapAt=elapsed+100;
            Location position{};
            std::memcpy(&position,reinterpret_cast<void*>(obj+0x5c),sizeof position);
            survey.data.sample(track,elapsed,position,gear.dm2);
            survey.checkpoint(elapsed);
        }
    }
    static const bool gather=_wgetenv(L"REQUIEMBOT_TEST_PICKUP")!=nullptr && !trial;
    static bool wounded{};
    static const bool ramp=_wgetenv(L"REQUIEMBOT_TEST_RAMP")!=nullptr && equipmentTest();
    static unsigned retries{},retryAt{};
    if (gather && !wounded && elapsed>=1800 && !dead && allowed &&
        elapsed>=retryAt && word(obj+0x18)==100 && word(0x5282e0)==0x4a9700) {
        using Damage=void (__thiscall*)(void*,int,DWORD);
        Location spawn{};
        std::memcpy(&spawn,reinterpret_cast<void*>(obj+0x5c),sizeof spawn);
        const bool atRamp=spawn.y>=1000 && spawn.x<=2280 && spawn.z>=1490;
        const bool atLedge=spawn.y>=1000 && std::abs(spawn.x-2375)<10;
        if (ramp && retries<12 && !atRamp && !(retries>=6 && atLedge)) {
            ++retries;
            retryAt=elapsed+4000;
            record("ramp-retry");
            reinterpret_cast<Damage>(0x4a9700)(reinterpret_cast<void*>(obj),100,0);
            return;
        }
        wounded=true;
        reinterpret_cast<Damage>(0x4a9700)(reinterpret_cast<void*>(obj),55,0);
        record("pickup-start");
    }
    static const bool navigate=_wgetenv(L"REQUIEMBOT_TEST_NAV")!=nullptr && !trial;
    if (combatTest() && !trial && !gather) {
        if (!dead && allowed && (!word(obj+0x2ac) || word(obj+0x2ac)==previous)) {
            if (elapsed<sampleAt) return;
            sampleAt=elapsed+(firefight()?20:50);
            mask=fight(member,obj,elapsed,gear);
        } else if (dead && loopTest()) {
            powers={};
            firePose={};
            shownClip=0;
            need=Need::none;
            supplyRetry=0;
            rifle={};
            tactics={};
            target=0;
            patrol={};
            recovery={};
            engaging=false;
            gear.goal={};
            gear.graph.last=~0u;
        }
    } else if (navigate && !dead && allowed && elapsed<(equipmentTest()?95000:55000) && (!gather || wounded)) {
        float xyz[3]{}, angles[3]{};
        std::memcpy(xyz,reinterpret_cast<void*>(obj+0x5c),sizeof xyz);
        std::memcpy(angles,reinterpret_cast<void*>(obj+0x2c),sizeof angles);
        if (std::isfinite(xyz[0]) && std::isfinite(xyz[2]) && std::isfinite(angles[0]) &&
            std::isfinite(angles[1]) && std::isfinite(angles[2]) &&
            (!word(obj+0x2ac) || word(obj+0x2ac)==previous)) {
            Steering cmd{};
            if (gather) {
                static DWORD next{},lastRoom{},reportAt{};
                if (elapsed<next) return;
                next=elapsed+50;
                DWORD room=word(obj+4);
                auto items=pickups(equipmentTest());
                Location here{xyz[0],xyz[1],xyz[2]};
                if (equipmentTest()) {
                    auto inv=inventory(obj);
                    auto old=gear.goal;
                    cmd=gear.step(elapsed,here,angles[0],inv,items);
                    auto item=gear.goal.id ? gear.goal : old;
                    if (cmd.event || elapsed>=reportAt) {
                        reportAt=elapsed+500;
                        trace << "gear=" << (cmd.event ? cmd.event : "sample")
                              << " nodes=" << gear.graph.nodes.size() << " step=" << gear.index
                              << " path=" << gear.path.size() << " target=" << item.id << " type=" << item.type
                              << " armor=" << inv.armor << " weapons=" << inv.weapons
                              << " before=" << gear.before << " after=" << gear.after
                              << " ammo=";
                        for (auto v:inv.ammo) trace << v << ',';
                        trace << ' ';
                        record("gear");
                    }
                } else {
                    const auto old=route.goal;
                    const auto n=route.count;
                    cmd=route.step(elapsed,here,angles[0],word(obj+0x18),room,items);
                    if (room!=lastRoom || elapsed>=reportAt || cmd.event || n!=route.count) {
                        lastRoom=room;
                        reportAt=elapsed+500;
                        trace << "route=" << (cmd.event ? cmd.event : "sample")
                              << " nodes=" << route.count << " items=" << items.size()
                              << " target=" << (route.goal ? route.goal : old) << " type=" << route.kind
                              << " range=" << (old || route.goal ? here.range(route.target) : 0)
                              << " collected=" << route.collected << ' ';
                        record("route");
                    }
                }
            } else cmd=nav.step(elapsed,{xyz[0],xyz[2]});
            mask=cmd.mask;
            if (cmd.turn) {
                using Orient=void (__thiscall*)(void*,float,float,float);
                const float yaw=std::fmod(angles[0]+cmd.turn+360.f,360.f);
                reinterpret_cast<Orient>(0x4ad7e0)(reinterpret_cast<void*>(obj),yaw,angles[1],angles[2]);
            }
            if (cmd.event) {
                float yaw{};
                std::memcpy(&yaw,reinterpret_cast<void*>(obj+0x2c),sizeof yaw);
                trace << "nav=" << cmd.event << " mask=" << mask << " yaw=" << yaw << " turn=" << cmd.turn << ' ';
                record("sample");
            }
        }
    } else if (navigate) {
        nav={};
        if (dead) {
            route={};
            if (gear.graph.last!=~0u || gear.goal.id || gear.hits) gear=GearRoute{};
        }
    }
    if (mask!=previous) {
        auto slot=reinterpret_cast<volatile DWORD*>(obj+0x2ac);
        if (*slot && *slot!=previous) return;
        *slot=mask;
        previous=mask;
        trace << "command=" << mask << ' ';
        record("input");
    }
    if (stage==3 && elapsed>=stopAt+1500) {
        record("settled");
        stage=4;
    }
}

// Run before any bot aims or moves. Each reroll is visible to later checks.
void checkSpawn(Bot& b,DWORD elapsed) {
    const auto obj=word(b.member+0xb0);
    if (!obj || word(obj)!=0x5280e0 || word(obj+0x2b8)!=b.member ||
        obj==word(human+0xb0) || (b.initial && b.initial!=obj)) return;
    if (word(obj+0x14)&0x40) { b.needsSpawnCheck=true; return; }
    if (!b.needsSpawnCheck || !word(obj+0x18)) return;
    auto location=[](DWORD object) {
        Location p{};
        std::memcpy(&p,reinterpret_cast<void*>(object+0x5c),sizeof p);
        return p;
    };
    auto occupied=[&]() {
        auto p=location(obj);
        for (unsigned i=0;i<=population;++i) {
            DWORD m=i ? bots[i-1].member : human;
            if (!m || m==b.member || (!i && spectatorTest() && word(human+0x84)==3)) continue;
            DWORD o=word(m+0xb0);
            if (!o || word(o)!=0x5280e0 || word(o+0x2b8)!=m ||
                !word(o+0x18) || (word(o+0x14)&0x40)) continue;
            if (spawnConflict(p,location(o))) return true;
        }
        return false;
    };
    b.needsSpawnCheck=false;
    b.track={};
    b.sampleMapAt=elapsed+700;
    const auto tries=separateSpawn(occupied,[&] {
        using Place=void (__thiscall*)(void*,DWORD,int);
        reinterpret_cast<Place>(0x497e60)(reinterpret_cast<void*>(game+0x244),b.member,-1);
    });
    auto p=location(obj);
    trace << "spawn bot=" << number(&b) << " ms=" << elapsed << " retries=" << tries
          << " occupied=" << occupied() << " pos=" << p.x << ',' << p.y << ',' << p.z << std::endl;
}

void update() {
    if (finished) return;
    if (!bots[0].router) {
        if (word(game)!=0x527ec0 || word(game+0x28)!=1 || word(game+0x2c)!=1 ||
            word(game+0x1f4)!=1 || word(game+0xd4c)!=0) return;
        session=word(game+0x108);
        if (!session || word(session+0x134)!=1 || word(session+0x188)!=0) return;
        human=word(session+0x1f0);
        if (!human || word(session+0x138)!=human || word(human+0x84)!=(spectatorTest() ? 3u : 2u) ||
            !word(human+0xb0) || word(human+0xac)!=1) return;
        token=word(0x5cc214);
        static bool checked{};
        if (!checked) {
            trace << "active host pathMatch=" << (!_strnicmp(reinterpret_cast<const char*>(0x5e0b68),
                     Tick0::selected(testMap()),sizeof Tick0::path)) << " tokenMatch=" << (word(game+0xc24)==token) << std::endl;
            checked=true;
        }
        if (!sameHost()) return;
        finished=true;
        DWORD flags{};
        auto dp=transport();
        const Id id=word(human+8);
        if (!dp || !id || FAILED(dp->GetPlayerFlags(id,&flags)) || !(flags&DPPLAYER_LOCAL)) {
            trace << "no local transport" << std::endl;
            return;
        }
        alignas(DPSESSIONDESC2) unsigned char storage[4096]{};
        DWORD bytes=sizeof storage;
        if (FAILED(dp->GetSessionDesc(storage,&bytes)) || bytes<sizeof(DPSESSIONDESC2)) return;
        DPSESSIONDESC2 desc{};
        std::memcpy(&desc,storage,sizeof desc);
        if (auto count=_wgetenv(L"REQUIEMBOT_COUNT"); firefight() && count) {
            if (*count<L'1' || *count>L'0'+maxBots || count[1]) return;
            population=unsigned(*count-L'0');
        }
        trace << "capacity=" << desc.dwMaxPlayers << std::endl;
        trace << "session flags=" << desc.dwFlags << " population=" << desc.dwCurrentPlayers << std::endl;
        if (!(desc.dwFlags&DPSESSION_JOINDISABLED) || (desc.dwFlags&DPSESSION_CLIENTSERVER) ||
            desc.dwCurrentPlayers!=1 || desc.dwMaxPlayers<population+1) return;
        if (!install()) { trace << "receive slot unavailable" << std::endl; return; }
        static char labels[][12]={"Stationary","Rook","Vega","Flint"};
        static_assert(sizeof labels/sizeof labels[0]==maxBots);
        HANDLE wake=reinterpret_cast<HANDLE>(word(0x5df344));
        if (!wake || wake==INVALID_HANDLE_VALUE) return;
        for (unsigned i=0;i<population;++i) {
            auto& b=bots[i];
            DPNAME name{};
            name.dwSize=sizeof name;
            name.lpszShortNameA=name.lpszLongNameA=labels[i];
            HRESULT hr=dp->CreatePlayer(&b.id,&name,wake,nullptr,0,0);
            trace << "local registration result=" << hr << std::endl;
            if (FAILED(hr) || !b.id || b.id==id || owned(b.id)!=&b) {
                if (i) *reinterpret_cast<volatile DWORD*>(0x5c774c)=5;
                return;
            }
            b.router.emplace(id,b.id,token,testMap());
        }
        finished=false;
        return;
    }
    static bool linked{};
    if (!sameHost() || !roster()) {
        restoreFirefight();
        if (timer) KillTimer(nullptr,timer);
        for (unsigned i=0;i<population;++i) bots[i].router->retire();
        finished=true;
        trace << "retired, session present=" << !!word(game+0x108) << std::endl;
        return;
    }
    const DWORD now=word(0x5404f0);
    static const DWORD joining=now;
    if (spectatorTest()) {
        static DWORD state{};
        if (state!=word(human+0x84)) {
            state=word(human+0x84);
            trace << "camera player=" << state << std::endl;
        }
    }
    bool ready=true;
    for (unsigned i=0;i<population;++i) {
        auto& b=bots[i];
        const DWORD m=b.member;
        if (!m || !word(m+0xb0) || word(m+0xac)!=1 || word(m+0xe8)) { ready=false; continue; }
        if (!b.played && word(m+0x84)==3) {
            unsigned char frame[9]{};
            if (b.router->play(frame)) {
                if (!timer) timer=SetTimer(nullptr,0,firefight() ? 20 : _wgetenv(L"REQUIEMBOT_TEST_NAV") ? 50 : 500,nullptr);
                if (!timer) { trace << "timer unavailable" << std::endl; return; }
                b.played=sendLocal(b.id,word(human+8),frame,sizeof frame);
            }
        }
        if (!b.played || word(m+0x84)!=1) ready=false;
    }
    if (!ready) {
        if (!linked && population>1 && now-joining>30000 && word(0x5c774c)==1) {
            trace << "join timeout" << std::endl;
            *reinterpret_cast<volatile DWORD*>(0x5c774c)=5;
        }
        return;
    }
    if (!linked) {
        linked=true;
        trace << "second id matches=1 first local=1" << std::endl;
        trace << "active bots=" << population << std::endl;
        for (unsigned i=0;i<population;++i) bots[i].last=now;
    }
    {
        static const DWORD started=now;
        static const bool autoQuit=_wgetenv(L"REQUIEMBOT_TEST_QUIT")!=nullptr;
        static const bool audit=_wgetenv(L"REQUIEMBOT_TEST_AUDIT")!=nullptr;
        static const bool trial=_wgetenv(L"REQUIEMBOT_TEST_LIFE")!=nullptr;
        if (population>1 && word(0x5c774c)==1 && !word(game+0x238) && !word(game+0x864)) {
            for (unsigned i=0;i<population;++i) checkSpawn(bots[i],now-started);
        }
        for (unsigned i=0;i<population;++i)
            bots[i].control(bots[i].member,now-started,trial);
        if (population>1) {
            static DWORD due{};
            if (now-started>=due) {
                due=now-started+50;
                trace << "arena ms=" << now-started;
                for (unsigned i=0;i<=population;++i) {
                    DWORD m=i ? bots[i-1].member : human;
                    DWORD o=word(m+0xb0);
                    if (o && word(o)==0x5280e0 && word(o+0x2b8)==m)
                        trace << ' ' << word(o+0x18) << ',' << int(word(m+0xa8));
                }
                trace << '\n';
            }
        }
        static bool inspected{};
        if (audit && !inspected && now-started>=1000) {
            inspected=true;
            inspectPair(bots[0].member);
        }
        if (autoQuit && now-started>=(spectatorTest() ? 600000u : lowAmmoTest() ? 90000u : firefight() ? 240000u : loopTest() ? loopDeadline : trial ? 25000u : (combatTest() || equipmentTest()) ? 100000u : audit ? 60000u : 160000u) && word(0x5c774c)==1) {
            trace << "test Quit elapsed=" << now-started << std::endl;
            *reinterpret_cast<volatile DWORD*>(0x5c774c)=5;
            return;
        }
        for (unsigned i=0;i<population;++i) {
            auto& b=bots[i];
            if (now-b.last<30000) continue;
            unsigned char idle[8]{};
            if (b.router->idle(idle)) {
                trace << "idle elapsed=" << now-started << " age=" << now-word(b.member+0x8c) << " bot=" << i+1 << std::endl;
                b.last=now;
                sendLocal(b.id,word(human+8),idle,sizeof idle);
            }
        }
    }
}
}
extern "C" LRESULT CALLBACK Dm1Message(int code,WPARAM w,LPARAM l) {
    if (code>=0 && !busy) {
        busy=true;
        static const bool verified=verify();
        if (verified) update();
        busy=false;
    }
    return CallNextHookEx(nullptr,code,w,l);
}
