#pragma once
#include "../bot/local_pair.h"
#include <windows.h>
#include <array>
#include <sstream>

// A consumed buffer can contain old bytes. Report a match only as a diagnostic.
template<class Read>
static const char* tickSample(Read read, DWORD game) {
    using requiem::Tick0;
    constexpr DWORD client = 0xa64, token = 0x5cc214;
    DWORD length{}, parsed{}, current{}, again{};
    unsigned char prefix[24]{};
    if (!read(game+client+0x144,length) || !read(token,current) ||
        !read(game+0xc24,parsed)) return "unknown";
    for (unsigned i=0; i<sizeof prefix; i+=4) {
        DWORD word{};
        if (!read(game+client+0x44+i,word)) return "unknown";
        Tick0::put(prefix+i,word);
    }
    if (!read(game+client+0x144,again) || length!=again ||
        !read(token,again) || current!=again) return "unknown";

    if ((length && length<11+Tick0::length) ||
        !Tick0::prefix(prefix,sizeof prefix,Tick0::configured()) ||
        Tick0::get(prefix+5)!=current) return "absent";
    if (length) return "queued";
    return parsed==current ? "residual" : "absent";
}

struct Identity {
    DWORD session{}, local{}, id{}, serial{};
};

template<class Read>
static std::string observe(Read read, Identity& last, Identity& other) {
    constexpr DWORD game = 0x400000 + 0x1df9b0;
    DWORD state, role, map, mode, session, again, count = 0, local = 0;
    if (!read(game+0x108, session) || !read(game+0x28, state) ||
        !read(game+0x2c, role) || !read(game+0x1f4, map) || !read(game+0xd4c, mode))
        return "unreadable";
    if (session && (session < 0x10000 || session > 0x7ffff000 ||
        !read(session+0x134, count) || !read(session+0x1f0, local)))
        return "session unreadable";
    DWORD playerState = 0, ready = 0, object = 0;
    if (local && (local < 0x10000 || local > 0x7ffff000 ||
        !read(local+0x84, playerState) || !read(local+0xac, ready) ||
        !read(local+0xb0, object))) return "player unreadable";
    std::array<DWORD, 16> slots{}, ids{};
    if (count > slots.size()) return "invalid roster count";
    DWORD localId = 0, matches = 0;
    bool unique = true;
    for (DWORD i = 0; i < count; ++i) {
        if (!read(session+0x138+4*i, slots[i]) ||
            slots[i] < 0x10000 || slots[i] > 0x7ffff000 ||
            !read(slots[i]+8, ids[i])) return "roster unreadable";
        if (slots[i] == local) {
            localId = ids[i];
            ++matches;
        }
        for (DWORD j = 0; j < i; ++j)
            if (ids[i] == ids[j]) unique = false;
    }
    DWORD remote = 0, remoteId = 0, remoteState = 0, remoteReady = 0, remoteObject = 0;
    if (count == 2 && matches == 1 && unique) {
        const unsigned index = slots[0] == local ? 1 : 0;
        remote = slots[index];
        remoteId = ids[index];
        if (!read(remote+0x84, remoteState) || !read(remote+0xac, remoteReady) ||
            !read(remote+0xb0, remoteObject)) return "remote unreadable";
    }
    DWORD selector{}, retained{}, retries{}, stamp{}, clock{};
    std::array<DWORD, 16> old{};
    bool priorRetained = false;
    if (session) {
        if (!read(session+0x130, selector) || !read(session+0x188, retained) ||
            retained > old.size()) return "invalid session metadata";
        for (DWORD i = 0; i < retained; ++i) {
            if (!read(session+0x18c+4*i, old[i])) return "transition";
            // Compare only. The previous member may already have been freed.
            if (other.session == session && other.local == old[i]) priorRetained = true;
        }
        if (remote && (!read(remote+0xe8, retries) || !read(remote+0x8c, stamp) ||
                       !read(0x400000+0x1404f0, clock))) return "transition";
        for (DWORD i = 0; i < retained; ++i)
            if (!read(session+0x18c+4*i, again) || again != old[i]) return "transition";
        if (!read(session+0x188, again) || again != retained ||
            !read(session+0x130, again) || again != selector) return "transition";
    }
    for (DWORD i = 0; i < count; ++i) {
        if (!read(session+0x138+4*i, again) || slots[i] != again ||
            !read(slots[i]+8, again) || ids[i] != again) return "transition";
    }
    if ((session && (!read(session+0x134, again) || count != again ||
                     !read(session+0x1f0, again) || local != again)) ||
        !read(game+0x108, again) || session != again) return "transition";
    std::ostringstream line;
    line << "state=" << state << " role=" << role << " mapFlag=" << map
         << " mode=" << mode << " session=" << bool(session)
         << " count=" << count << " local=" << bool(local)
         << " player=" << playerState << " ready=" << ready << " object=" << bool(object);
    if (local && matches == 1) {
        if (last.session != session || last.local != local || last.id != localId)
            last = {session, local, localId, last.serial + 1};
    } else {
        last.session = 0;
    }
    if (session)
        line << " matches=" << matches << " unique=" << unique
             << " identity=" << (matches == 1 ? last.serial : 0);
    if (remote) {
        if (other.session != session || other.local != remote || other.id != remoteId)
            other = {session, remote, remoteId, other.serial + 1};
        line << " other=" << other.serial << " otherState=" << remoteState
             << " otherReady=" << remoteReady << " otherObject=" << bool(remoteObject);
    } else {
        other.session = 0;
    }
    if (session) {
        line << " selectorMatch=" << (matches == 1 && selector == localId)
             << " retained=" << retained << " priorRetained=" << priorRetained;
        if (remote)
            line << " retries=" << retries << " activity="
                 << (!stamp ? "unset" : clock - stamp > 120000u ? "over" : "within");
    }
    if (session && role==1 && state==1 && map==1 && mode==0 && local)
        line << " tickPrefix=" << tickSample(read,game);
    return line.str();
}
