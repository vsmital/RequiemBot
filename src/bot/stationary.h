#pragma once
#include <cstdint>

namespace requiem {
// Logical handles belong to the adapter. None of these are game offsets or IDs.
using Token = std::uint64_t;
struct Host {
    Token session{}, map{}, human{};
    bool hostedDeathmatch{}, playing{}, rosterValid{}, freeSlot{};
};
struct Member {
    Token token{};
    bool owned{}, synchronized{}, placed{}, active{}, dead{};
};
enum class Request { none, admit, wait, play, idle, respawn, release, abandon };
struct Decision {
    Request request{};
    Token target{};
};

class Stationary {
    Host origin{};
    Token bot{};
    bool pending{}, playSent{}, entered{}, respawnSent{};

    bool sameMatch(const Host& h) const {
        return h.session == origin.session && h.map == origin.map && h.human == origin.human;
    }
public:
    // A single outstanding admission must be resolved or cancelled by the adapter.
    Decision step(const Host& h, const Member& m = {}, bool stop = false) {
        const bool valid = h.hostedDeathmatch && h.session && h.map && h.human && h.rosterValid;
        if (!pending && !bot) {
            if (!valid || !h.playing || !h.freeSlot || stop || m.token) return {};
            origin = h;
            pending = true;
            return {Request::admit};
        }
        if (!valid || !sameMatch(h) || (m.token && (!m.owned || m.token == h.human)) ||
            (bot && bot != m.token)) {
            *this = {};
            return {Request::abandon};
        }
        if (pending && !m.token) {
            if (!stop && h.playing) return {Request::wait};
            *this = {};
            return {Request::abandon};
        }
        pending = false;
        bot = m.token;
        if (stop || !h.playing) {
            *this = {};
            return {Request::release, m.token};
        }
        if (!m.synchronized) return {Request::wait};
        if (m.dead) {
            if (!entered || respawnSent) return {Request::wait};
            respawnSent = true;
            return {Request::respawn, bot};
        }
        if (!m.active) {
            if (playSent) return {Request::wait};
            playSent = true;
            return {Request::play, bot};
        }
        if (!m.placed) return {Request::wait};
        playSent = true;
        entered = true;
        respawnSent = false;
        return {Request::idle, bot};
    }
};
}
