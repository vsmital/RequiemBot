#include "bot/receive.h"
#include <cstdlib>
using namespace requiem;
static void check(bool value) { if (!value) std::abort(); }
int main() {
    LocalPair pair(3,4);
    check(pair.route(3,4)==Route::bot && pair.route(4,3)==Route::host);
    check(pair.route(0,3)==Route::system && pair.route(0,4)==Route::discard);
    check(pair.route(3,3)==Route::discard && pair.route(9,3)==Route::discard);
    check(LocalPair(3,3).route(3,3)==Route::discard);
    pair.retire();
    check(pair.route(4,3)==Route::discard && pair.route(3,4)==Route::discard);
    check(pair.route(0,3)==Route::system);
    unsigned char prefix[] = {0,0,0,0,11,0x78,0x56,0x34,0x12,0,12,
        'm','a','p','s',92,'D','M','1','.','j','a','m',
        0, 0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0, 1, 1,0,1,'A',
        2,0,0,0, 7,8, 8,0,0,0, 42,0,0,0, 0,0,0,0};
    Tick0::Reply expected{1,0,0,0,254,255,255,255,0x78,0x56,0x34,0x12,12,
        'm','a','p','s',92,'D','M','1','.','j','a','m'}, reply{};
    for (size_t n=0;n<sizeof prefix;++n) check(!Tick0::respond(prefix,n,1,reply));
    for (int i : {0,4,9,10,18}) {
        prefix[i]^=1;
        check(!Tick0::respond(prefix,sizeof prefix,1,reply));
        prefix[i]^=1;
    }
    check(Tick0::respond(prefix,sizeof prefix,1,reply) && reply==expected);
    for (unsigned i : {23,27,39,42,44,50,61}) {
        auto saved=prefix[i];
        prefix[i]=255;
        check(!Tick0::respond(prefix,sizeof prefix,1,reply));
        prefix[i]=saved;
    }
    auto layout=Tick0::inspect(prefix,sizeof prefix);
    check(layout.bytes==62 && layout.teams==1 && layout.objects==2 && layout.ids==8);
    check(Tick0::matches(reply.data(),reply.size(),1,0x12345678));
    Tick0::Reply other{};
    for (unsigned i=0;i<7;++i) {
        prefix[18]=static_cast<unsigned char>('1'+i);
        for (unsigned j=0;j<7;++j)
            check(Tick0::respond(prefix,sizeof prefix,1,other,Tick0::Map(j))==(i==j));
        check(Tick0::matches(other.data(),other.size(),1,0x12345678,Tick0::Map(i)));
    }
    prefix[18]='1';
    check(!Tick0::respond(prefix,sizeof prefix,1,other,Tick0::Map::dm3));
    prefix[18]='3';
    check(!Tick0::respond(prefix,sizeof prefix,1,other));
    check(Tick0::respond(prefix,sizeof prefix,1,other,Tick0::Map::dm3));
    check(Tick0::matches(other.data(),other.size(),1,0x12345678,Tick0::Map::dm3));
    check(!Tick0::matches(other.data(),other.size(),1,0x12345678));
    check(!Tick0::respond(prefix,sizeof prefix,1,other,Tick0::Map::dm5));
    prefix[18]='5';
    check(Tick0::respond(prefix,sizeof prefix,1,other,Tick0::Map::dm5));
    check(Tick0::matches(other.data(),other.size(),1,0x12345678,Tick0::Map::dm5));
    check(!Tick0::matches(other.data(),other.size(),1,0x12345678,Tick0::Map::dm3));
    prefix[18]='1';
    Receive inbound(3,4,0x12345678);
    unsigned forwards=0, sends=0;
    auto forward = [&](Id,Id,const unsigned char*,size_t) { ++forwards; return true; };
    auto send = [&](Id from,Id to,const unsigned char* buf,size_t n) {
        ++sends;
        return from==4 && to==3 && Tick0::matches(buf,n,1,0x12345678);
    };
    check(inbound.dispatch(9,3,prefix,sizeof prefix,forward,send));
    check(inbound.dispatch(0,3,prefix,sizeof prefix,forward,send));
    check(!inbound.dispatch(3,4,prefix,23,forward,send));
    check(inbound.dispatch(3,4,prefix,sizeof prefix,forward,send));
    check(sends==1 && forwards==2);
    check(inbound.dispatch(4,3,reply.data(),reply.size(),forward,send));
    check(!inbound.dispatch(4,3,reply.data(),reply.size(),forward,send));
    unsigned char play[9]{};
    check(inbound.play(play) && !inbound.play(play));
    check(Tick0::get(play)==2 && Tick0::get(play+4)==0 && play[8]==2);
    check(inbound.dispatch(4,3,play,sizeof play,forward,send));
    check(!inbound.dispatch(4,3,play,sizeof play,forward,send));
    unsigned char idle[8]{};
    check(inbound.idle(idle) && !inbound.idle(idle));
    check(Tick0::get(idle)==3);
    idle[4]=1;
    check(!inbound.dispatch(4,3,idle,8,forward,send));
    idle[4]=0;
    check(inbound.dispatch(4,3,idle,8,forward,send));
    check(!inbound.dispatch(4,3,idle,8,forward,send));
    check(!inbound.dispatch(4,3,play,9,forward,send));
    inbound.retire();
    check(!inbound.idle(idle));
    check(!inbound.play(play));
    check(!inbound.dispatch(3,4,prefix,sizeof prefix,forward,send));
    check(!inbound.dispatch(4,3,reply.data(),reply.size(),forward,send));
    check(sends==1 && forwards==5);
    Receive left(3,4,0x12345678),right(3,5,0x12345678);
    auto both=[](Id from,Id to,const unsigned char* buf,size_t n) {
        return (from==4 || from==5) && to==3 && Tick0::matches(buf,n,1,0x12345678);
    };
    check(left.dispatch(3,4,prefix,sizeof prefix,forward,both));
    check(right.dispatch(3,5,prefix,sizeof prefix,forward,both));
    check(!right.dispatch(4,5,reply.data(),reply.size(),forward,both));
    check(right.dispatch(5,3,reply.data(),reply.size(),forward,both));
    check(right.play(play) && !left.play(play));
    check(left.dispatch(4,3,reply.data(),reply.size(),forward,both));
    check(left.play(play));
    check(left.dispatch(4,3,play,9,forward,both));
    left.retire();
    check(right.dispatch(5,3,play,9,forward,both));
    check(right.idle(idle) && Tick0::get(idle)==3 && !left.idle(idle));
    for (size_t i=0;i<reply.size();++i) {
        reply[i]^=1;
        check(!Tick0::matches(reply.data(),reply.size(),1,0x12345678));
        reply[i]^=1;
    }
}
