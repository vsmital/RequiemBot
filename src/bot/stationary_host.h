#pragma once
#include "stationary.h"

namespace requiem {
// One admission per instance. Backend operations run synchronously on the host.
// A failed admission must leave no outstanding allocation in the backend.
// Attachment is independent of play state, including during spectator mode.
enum class Binding { unknown, allocated, linked, attached, retained };
struct Admission {
    Binding binding{Binding::unknown};
    bool currentMapAck{}, activityCurrent{};
};
enum class Outcome { waiting, admitted, playing, idle, respawning, released, failed, cleanupRequired, ownershipLost };

class StationaryHost {
    Stationary controller;
    Token owned{};
    Outcome result{Outcome::waiting};
    bool finished{};

    Outcome finish(Outcome value) {
        finished = true;
        return result = value;
    }
public:
    StationaryHost() = default;
    StationaryHost(const StationaryHost&) = delete;
    StationaryHost& operator=(const StationaryHost&) = delete;

    // Pass a current snapshot. Never look up a stale token on a changed map.
    template<class Backend>
    Outcome tick(Backend& backend, const Host& host, const Member& member, Admission admission, bool stop = false) {
        if (finished) return result;
        if (owned && member.token != owned) return finish(Outcome::ownershipLost);
        if (owned && (admission.binding == Binding::unknown ||
                      admission.binding == Binding::retained))
            return finish(Outcome::ownershipLost);
        if (!owned && admission.binding != Binding::unknown)
            return finish(Outcome::ownershipLost);
        auto snapshot = member;
        snapshot.synchronized = member.synchronized && admission.binding == Binding::attached &&
                                admission.currentMapAck && admission.activityCurrent;
        const auto d = controller.step(host, snapshot, stop);
        switch (d.request) {
        case Request::admit:
            owned = backend.admit();
            if (!owned) return finish(Outcome::failed);
            if (owned == host.human) return finish(Outcome::ownershipLost);
            return Outcome::admitted;
        case Request::play:
            if (backend.play(owned)) return Outcome::playing;
            break;
        case Request::idle:
            if (backend.neutral(owned)) return Outcome::idle;
            break;
        case Request::respawn:
            if (backend.respawn(owned)) return Outcome::respawning;
            break;
        case Request::release:
            return finish(cleanup(backend, admission.binding) ? Outcome::released : Outcome::cleanupRequired);
        case Request::abandon:
            return finish(Outcome::ownershipLost);
        default:
            return stop ? finish(Outcome::released) : Outcome::waiting;
        }
        // A rejected command must preserve the snapshot until rollback.
        return finish(cleanup(backend, admission.binding) ? Outcome::failed : Outcome::cleanupRequired);
    }
private:
    template<class Backend>
    bool cleanup(Backend& backend, Binding binding) {
        switch (binding) {
        case Binding::allocated: return backend.rollback(owned);
        case Binding::attached: return backend.remove(owned);
        // No proven unlink for a roster entry lacking a map object.
        default: return false;
        }
    }
};
}
