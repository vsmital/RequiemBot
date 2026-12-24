#pragma once
#include <array>
#include <cstdlib>
#include <cstdint>
#include <cstring>

namespace requiem {
using Id = std::uint32_t;
enum class Route { system, host, bot, discard };

// One isolated two-player session. A retired destination never falls through to host.
class LocalPair {
    Id human, bot;
    bool retired{};
public:
    LocalPair(Id h, Id b) : human(h), bot(b) {}
    void retire() { retired = true; }
    Route route(Id from, Id to) const {
        if (!human || !bot || human == bot) return Route::discard;
        if (!from && to == human) return Route::system;
        if (!retired && from == human && to == bot) return Route::bot;
        if (!retired && from == bot && to == human) return Route::host;
        return Route::discard;
    }
};

// Exact map per run. Object records in the first block are opaque.
struct Tick0 {
    using Byte = unsigned char;
    static constexpr char path[] = "maps\\DM1.jam";
    enum class Map { dm1, dm2, dm3, dm4, dm5, dm6, dm7 };
    static constexpr const char* key(Map map) {
        constexpr const char* names[]={"DM1","DM2","DM3","DM4","DM5","DM6","DM7"};
        return names[unsigned(map)];
    }
    static Map configured() {
        if (auto name=std::getenv("REQUIEMBOT_TEST_MAP"))
            for (unsigned i=0;i<7;++i)
                if (!std::strcmp(name,key(Map(i)))) return Map(i);
        return Map::dm1;
    }
    static constexpr const char* selected(Map map) {
        constexpr const char* paths[]={path,"maps\\DM2.jam","maps\\DM3.jam","maps\\DM4.jam",
                                      "maps\\DM5.jam","maps\\DM6.jam","maps\\DM7.jam"};
        return paths[unsigned(map)];
    }
    static constexpr unsigned length = sizeof(path)-1;
    using Reply = std::array<Byte,13+length>;

    static Id get(const Byte* p) {
        return Id(p[0]) | Id(p[1])<<8 | Id(p[2])<<16 | Id(p[3])<<24;
    }
    static void put(Byte* p, Id n) {
        for (int i=0; i<4; ++i) p[i] = static_cast<Byte>(n >> (8*i));
    }
    static bool prefix(const Byte* data, size_t size, Map map=Map::dm1) {
        if (!data || size < 11+length || get(data) || data[4]!=11 ||
            data[9]!=0 || data[10]!=length || std::memcmp(data+11,selected(map),length)) return false;
        return true;
    }

    struct Layout {
        size_t bytes{}, teams{}, objects{}, ids{};
    };

    // Only the passive observer can inspect a residual buffer without an exact size.
    static Layout inspect(const Byte* data, size_t size, bool residual=false, Map map=Map::dm1) {
        if (size>512 || !prefix(data,size,map)) return {};
        size_t pos=11+length;
        auto skipText = [&]() {
            if (pos>=size) return false;
            const size_t n=data[pos++];
            if (n>size-pos || n>=64 || std::memchr(data+pos,0,n)) return false;
            pos+=n;
            return true;
        };
        if (!skipText() || size-pos<16) return {};
        pos+=3;
        const Id setting=get(data+pos);
        if (get(data+pos+4)!=setting || get(data+pos+8)!=setting) return {};
        pos+=12;
        const unsigned teams=data[pos++];
        if (teams>4) return {};
        for (unsigned i=0;i<teams;++i) {
            if (size-pos<3) return {};
            pos+=2;
            if (!skipText()) return {};
        }
        if (size-pos<8) return {};
        const Id objects=get(data+pos);
        pos+=4;
        if (objects>size-pos-4) return {};
        pos+=objects;
        const Id ids=get(data+pos);
        pos+=4;
        if (ids<4 || ids%4 || ids>size-pos || get(data+pos+ids-4)) return {};
        pos+=ids;
        if (!residual && pos!=size) return {};
        return {pos,teams,objects,ids};
    }
    static bool respond(const Byte* data, size_t size, Id sequence, Reply& out, Map map=Map::dm1) {
        if (!sequence || !inspect(data,size,false,map).bytes) return false;
        put(out.data(),sequence);
        put(out.data()+4,0xfffffffeu);
        put(out.data()+8,get(data+5));
        out[12]=length;
        std::memcpy(out.data()+13,selected(map),length);
        return true;
    }
    static bool matches(const Byte* data, size_t size, Id sequence, Id token, Map map=Map::dm1) {
        return data && size==Reply{}.size() && sequence && get(data)==sequence &&
               get(data+4)==0xfffffffeu && get(data+8)==token && data[12]==length &&
               !std::memcmp(data+13,selected(map),length);
    }
};
}
