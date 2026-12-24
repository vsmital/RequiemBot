#pragma once
#include "local_pair.h"

namespace requiem {
// Common dispatcher for the four arguments of D3D game slot +0x30.
// Ownership must come from a completed local registration, never roster order.
class Receive {
    Id human, owned;
    LocalPair pair;
    Tick0::Map map;
    Id token, sequence{};
public:
    Receive(Id h, Id b, Id current, Tick0::Map selected=Tick0::Map::dm1) : human(h), owned(b), pair(h,b), map(selected), token(current) {}
    bool play(unsigned char (&frame)[9]) {
        if (retired || !sequence || sequence!=sequenceAccepted || playSequence) return false;
        playSequence=++sequence;
        Tick0::put(frame,playSequence);
        Tick0::put(frame+4,0);
        frame[8]=2;
        return true;
    }
    bool idle(unsigned char (&frame)[8]) {
        if (retired || !playSequence || sequenceAccepted!=sequence || sequence==~Id(0)) return false;
        Tick0::put(frame,++sequence);
        Tick0::put(frame+4,0);
        return true;
    }
    void retire() { retired=true; pair.retire(); }

    template<class Forward, class Send>
    bool dispatch(Id from, Id to, const Tick0::Byte* payload, size_t size,
                  Forward forward, Send send) {
        if (!owned || !human || human==owned || (from!=owned && to!=owned))
            return forward(from,to,payload,size);
        switch (pair.route(from,to)) {
        case Route::bot: {
            if (playSequence) return false;
            Tick0::Reply reply{};
            if (!Tick0::respond(payload,size,sequence+1,reply,map) ||
                Tick0::get(payload+5)!=token) return false;
            ++sequence;
            return send(owned,human,reply.data(),reply.size());
        }
        case Route::host:
            if (playSequence && sequence>playSequence && sequenceAccepted!=sequence &&
                payload && size==8 && Tick0::get(payload)==sequence && !Tick0::get(payload+4)) {
                sequenceAccepted=sequence;
                return forward(from,to,payload,size);
            }
            if (playSequence && sequence==playSequence && sequenceAccepted!=playSequence && payload && size==9 &&
                Tick0::get(payload)==playSequence && Tick0::get(payload+4)==0 && payload[8]==2) {
                sequenceAccepted=playSequence;
                return forward(from,to,payload,size);
            }
            if (playSequence || sequenceAccepted == sequence || !Tick0::matches(payload,size,sequence,token,map)) return false;
            sequenceAccepted = sequence;
            return forward(from,to,payload,size);
        default: return false;
        }
    }
private:
    Id sequenceAccepted{}, playSequence{};
    bool retired{};
};
}
