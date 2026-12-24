#include "launcher/observe.h"
#include <map>
#include <cstdlib>

int main() {
    constexpr DWORD g=0x5df9b0, s=0x10000, h=0x20000, r=0x30000;
    std::map<DWORD,DWORD> words{
        {g+0x108,s},{g+0x28,1},{g+0x2c,1},{g+0x1f4,1},{g+0xd4c,0},
        {s+0x134,2},{s+0x1f0,h},{s+0x130,7},{s+0x138,h},{s+0x13c,r},{s+0x188,0},
        {h+8,7},{h+0x84,2},{h+0xac,1},{h+0xb0,1},
        {r+8,8},{r+0x84,1},{r+0xac,1},{r+0xb0,1},{r+0xe8,0},
        {r+0x8c,1},{0x5404f0,120001}
    };
    constexpr DWORD client=g+0xa64;
    unsigned char prefix[24]={0,0,0,0,11,1,0,0,0,0,12,'m','a','p','s',92,'D','M','1','.','j','a','m'};
    for (unsigned i=0;i<24;i+=4) words[client+0x44+i]=requiem::Tick0::get(prefix+i);
    words[0x5cc214]=words[g+0xc24]=1;
    words[client+0x144]=64;
    Identity local{}, other{};
    auto read = [&](DWORD address, DWORD& value) {
        if (words.at(s+0x134)==1 && address>=r && address<r+256) std::abort();
        value = words.at(address);
        return true;
    };
    auto expect = [&](const char* fragment) {
        if (observe(read,local,other).find(fragment)==std::string::npos) std::abort();
    };
    expect("selectorMatch=1 retained=0 priorRetained=0 retries=0 activity=within");
    expect("tickPrefix=queued");
    words[client+0x144]=0;
    expect("tickPrefix=residual");
    words[0x5cc214]=2;
    expect("tickPrefix=absent");
    ++words[0x5404f0];
    words[r+0xe8]=21;
    expect("retries=21 activity=over");
    words[r+0x8c]=0;
    expect("activity=unset");
    words[s+0x134]=1;
    words[s+0x188]=1;
    words[s+0x18c]=r;
    expect("retained=1 priorRetained=1");
    expect("retained=1 priorRetained=0");
    words[s+0x130]=0xffffffff;
    expect("selectorMatch=0");
    words[s+0x188]=17;
    expect("invalid session metadata");
}
