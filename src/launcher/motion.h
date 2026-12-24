#pragma once
#include <chrono>
#include <map>
#include <iomanip>

// Passive sampling only. Rediscover room members periodically and verify each
// cached object's class and room before taking a position sample.
struct MotionSampler {
    using Clock=std::chrono::steady_clock;
    Clock::time_point start=Clock::now();
    struct Track { DWORD table,room,id; };
    std::map<DWORD,Track> tracks;
    DWORD serial{};
    long long refresh{},flush{};
    void poll(HANDLE process,std::ofstream& out,bool duel) {
        auto read=[&](DWORD address,auto& data) {
            SIZE_T n{};
            return ReadProcessMemory(process,reinterpret_cast<void*>(address),&data,sizeof data,&n)
                && n==sizeof data;
        };
        auto us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
        if (duel) {
            // The paired host's first slot is local. Tag the second only after verifying ownership.
            DWORD session{},local{},roster[3]{},obj{},owner{},table{};
            if (read(0x5df9b0+0x108,session) && session && read(session+0x1f0,local) && local &&
                read(session+0x134,roster) && roster[0]==2 && roster[1]==local &&
                roster[2] && roster[2]!=local && read(roster[2]+0xb0,obj) && obj &&
                read(obj,table) && table==0x5280e0 && read(obj+0x2b8,owner) && owner==roster[2]) {
                float xyz[3]{};
                if (read(obj+0x5c,xyz))
                    out << std::setprecision(9) << us << ",bot,1280e0," << xyz[0] << ','
                        << xyz[1] << ',' << xyz[2] << '\n';
            }
        } else if (us>=refresh) {
            refresh=us+100000;
            std::map<DWORD,Track> next;
            for (DWORD root : {0x6afe34u,0x6ac5e0u}) {
                DWORD view{},room{},node{};
                if (!read(root,view) || !view || !read(view+4,room) || !room ||
                    !read(room+0x54,node)) continue;
                for (int i=0; node && i<512; ++i) {
                    DWORD obj=node,table{},slots[3]{};
                    if (!read(obj+8,node) || next.count(obj)) break;
                    if (!read(obj,table) || !table || !read(table+0xec,slots) ||
                        slots[0]!=0x4c1210 || slots[1]!=0x4c1220 || slots[2]!=0x4c1230) continue;
                    auto old=tracks.find(obj);
                    DWORD id=old!=tracks.end() && old->second.table==table ? old->second.id : ++serial;
                    next.emplace(obj,Track{table,room,id});
                }
            }
            tracks.swap(next);
        }
        for (auto& [object,t] : tracks) {
            DWORD header[2]{};
            float xyz[3]{};
            if (!read(object,header) || header[0]!=t.table || header[1]!=t.room ||
                !read(object+0x5c,xyz)) continue;
            out.precision(9);
            out << us << ',' << t.id << ',' << std::hex << t.table-0x400000 << std::dec
                << ',' << xyz[0] << ',' << xyz[1] << ',' << xyz[2] << '\n';
        }
        if (us>=flush) { out.flush(); flush=us+1000000; }
    }
};
