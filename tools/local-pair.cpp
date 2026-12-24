// Standalone DirectPlay test. No game code, discovery, or external peers.
#include <windows.h>
#include <ole2.h>
#include <initguid.h>
using WINBOOL = BOOL;
#define DUMMYUNIONNAME1
#include DPLAY_HEADER
#include "bot/receive.h"
using namespace requiem;
#include <cstdio>
#include <cstring>

static_assert(sizeof(void*) == 4 && sizeof(DPNAME) == 16);
static_assert(offsetof(DPMSG_CREATEPLAYERORGROUP, dwFlags) == 0x2c);

static bool ok(const char* operation, HRESULT hr) {
    if (SUCCEEDED(hr)) return true;
    std::printf("%s failed %08lx\n", operation, hr);
    return false;
}

struct Pair {
    IDirectPlay4A* dp{};
    DPID host{}, second{};
    bool opened{};
    unsigned creates{}, destroys{};
    DPID subject{};
    ~Pair() {
        if (!dp) return;
        if (second) dp->DestroyPlayer(second);
        if (host) dp->DestroyPlayer(host);
        if (opened) dp->Close();
        dp->Release();
    }

    bool drain(DPID source, DPID target, DWORD expected) {
        const auto start = GetTickCount64();
        bool found = false;
        do {
            alignas(8) unsigned char data[4096]{};
            DWORD size = sizeof data;
            DPID from{}, to{};
            HRESULT hr = dp->Receive(&from, &to, DPRECEIVE_ALL, data, &size);
            if (hr == DPERR_NOMESSAGES) {
                Sleep(5);
                continue;
            }
            if (!ok("Receive", hr) || size < sizeof(DWORD)) return false;
            DWORD type;
            std::memcpy(&type, data, sizeof type);
            std::printf("receive from=%lu to=%lu type=%lu size=%lu\n", from, to, type, size);
            LocalPair routes(host,subject);
            if (!second) routes.retire();
            auto route = routes.route(from,to);
            if (route == Route::discard) return false;
            if (route == Route::system) {
                if (type == DPSYS_CREATEPLAYERORGROUP || type == DPSYS_DESTROYPLAYERORGROUP) {
                    if (size < 12) return false;
                    DPID id;
                    std::memcpy(&id, data+8, sizeof id);
                    std::printf("system subject=%lu\n", id);
                    if (id != subject || to != host) return false;
                    if (type == DPSYS_CREATEPLAYERORGROUP) {
                        if (size < sizeof(DPMSG_CREATEPLAYERORGROUP)) return false;
                        DPMSG_CREATEPLAYERORGROUP event{};
                        std::memcpy(&event, data, sizeof event);
                        std::printf("create kind=%lu flags=%lx count=%lu\n",
                                    event.dwPlayerType,event.dwFlags,event.dwCurrentPlayers);
                        if (event.dwPlayerType != DPPLAYERTYPE_PLAYER)
                            return false;
                        ++creates;
                    } else {
                        if (second || size < sizeof(DPMSG_DESTROYPLAYERORGROUP)) return false;
                        ++destroys;
                    }
                }
            } else {
                if (from != source || to != target || type != expected || size != 4 || found)
                    return false;
                found = true;
            }
        } while (GetTickCount64() - start < 300);
        return !expected || found;
    }

    bool exchange(DPID a, DPID b, DWORD value) {
        return ok("Send", dp->Send(a,b,0,&value,sizeof value)) && drain(a,b,value);
    }

    bool receiveFor(DPID recipient, DPID sender, DWORD expected) {
        const auto start = GetTickCount64();
        do {
            DPID from{}, to = recipient;
            DWORD data{}, size = sizeof data;
            HRESULT hr = dp->Receive(&from,&to,DPRECEIVE_TOPLAYER,&data,&size);
            if (hr == DPERR_NOMESSAGES) {
                Sleep(5);
                continue;
            }
            return ok("filtered receive", hr) && from == sender && to == recipient &&
                   size == sizeof data && data == expected;
        } while (GetTickCount64()-start < 500);
        return false;
    }

    // Test tokens only. These are not Requiem packets.
    bool filteredRoundTrip() {
        DWORD challenge = 202, stale = 201;
        if (!ok("challenge",dp->Send(host,second,0,&challenge,sizeof challenge)) ||
            !ok("old reply",dp->Send(second,host,0,&stale,sizeof stale))) return false;
        // Fetch the later host-bound message first, leaving the bot's challenge queued.
        if (!receiveFor(host,second,stale) || !receiveFor(second,host,challenge)) return false;
        DWORD reply = challenge;
        if (!ok("reply",dp->Send(second,host,0,&reply,sizeof reply)) ||
            !receiveFor(host,second,challenge)) return false;
        std::puts("recipient filtering passed");
        return true;
    }

    bool handshake(LocalPair& routes) {
        // Synthetic DM1 frame with a two-byte opaque object block.
        unsigned char request[] = {0,0,0,0,11,0x78,0x56,0x34,0x12,0,12,
            'm','a','p','s',92,'D','M','1','.','j','a','m',
        0, 0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0, 1, 1,0,1,'A',
        2,0,0,0, 7,8, 8,0,0,0, 42,0,0,0, 0,0,0,0};
        constexpr Id token = 0x12345678;
        if (!ok("Tick0 frame",dp->Send(host,second,0,request,sizeof request))) return false;
        Receive inbound(host,second,token);
        unsigned sent=0, accepted=0;
        auto send = [&](Id from, Id to, unsigned char* buf, size_t n) {
            if (++sent == 1) buf[8]^=1;
            return ok("Tick0 reply",dp->Send(from,to,0,buf,DWORD(n)));
        };
        auto forward = [&](Id from, Id to, const unsigned char* buf, size_t n) {
            if (from!=second || to!=host || !Tick0::matches(buf,n,2,token)) return false;
            ++accepted;
            return true;
        };
        const auto start = GetTickCount64();
        bool retried=false;
        while (GetTickCount64()-start < 1500) {
            unsigned char data[512]{};
            DWORD size=sizeof data;
            DPID from{},to{};
            HRESULT hr=dp->Receive(&from,&to,DPRECEIVE_ALL,data,&size);
            if (hr==DPERR_NOMESSAGES) { Sleep(5); continue; }
            if (!ok("Tick0 receive",hr)) return false;
            if (!inbound.dispatch(from,to,data,size,forward,send)) {
                if (retried || routes.route(from,to)!=Route::host ||
                    !Tick0::matches(data,size,1,token^1)) return false;
                retried=true;
                if (!ok("Tick0 retry",dp->Send(host,second,0,request,sizeof request))) return false;
            }
            if (accepted) {
                inbound.retire();
                return retried && sent==2 && accepted==1 &&
                       !inbound.dispatch(host,second,request,sizeof request,forward,send);
            }
        }
        return false;
    }

    bool population(DWORD expected) {
        alignas(8) unsigned char storage[4096]{};
        DWORD size = sizeof storage;
        if (!ok("GetSessionDesc", dp->GetSessionDesc(storage,&size)) ||
            size < sizeof(DPSESSIONDESC2)) return false;
        DPSESSIONDESC2 current{};
        std::memcpy(&current,storage,sizeof current);
        std::printf("session players=%lu\n",current.dwCurrentPlayers);
        return current.dwCurrentPlayers == expected;
    }

    bool run(bool server) {
        HMODULE lib = LoadLibraryExW(L"dplayx.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!lib) return false;
        auto create = reinterpret_cast<decltype(&DirectPlayCreate)>(GetProcAddress(lib,"DirectPlayCreate"));
        GUID provider = DPSPGUID_TCPIP;
        IDirectPlay* base{};
        if (!create || !ok("DirectPlayCreate", create(&provider, &base, nullptr))) return false;
        HRESULT hr = base->QueryInterface(IID_IDirectPlay4A, reinterpret_cast<void**>(&dp));
        base->Release();
        if (!ok("IDirectPlay4A",hr)) return false;
        DPSESSIONDESC2 desc{};
        desc.dwSize = sizeof desc;
        desc.dwFlags = DPSESSION_PRIVATE | (server ? DPSESSION_CLIENTSERVER : DPSESSION_JOINDISABLED);
        desc.dwMaxPlayers = 8;
        GUID secret{};
        if (FAILED(CoCreateGuid(&desc.guidApplication)) || FAILED(CoCreateGuid(&secret))) return false;
        char password[33]{}, title[] = "Local pair test";
        for (int i=0; i<16; ++i)
            std::sprintf(password+2*i,"%02x",reinterpret_cast<unsigned char*>(&secret)[i]);
        desc.lpszSessionNameA = title;
        desc.lpszPasswordA = password;
        if (!ok("Open",dp->Open(&desc,DPOPEN_CREATE))) return false;
        opened = true;
        char human[]="Control", bot[]="Stationary";
        DPNAME name{};
        name.dwSize = sizeof name;
        name.lpszShortNameA = name.lpszLongNameA = human;
        if (!ok("first",dp->CreatePlayer(&host,&name,nullptr,nullptr,0,server ? DPPLAYER_SERVERPLAYER : 0))) return false;
        name.lpszShortNameA = name.lpszLongNameA = bot;
        HRESULT secondResult = dp->CreatePlayer(&second,&name,nullptr,nullptr,0,0);
        if (server) {
            std::printf("server host=%lu second result=%08lx\n",host,secondResult);
            if (secondResult!=DPERR_ACCESSDENIED || !population(1)) return false;
            if (!ok("remove host",dp->DestroyPlayer(host))) return false;
            host=0;
            if (!ok("Close",dp->Close())) return false;
            opened=false;
            return true;
        }
        if (!ok("second",secondResult)) return false;
        std::printf("host=%lu second=%lu\n",host,second);
        subject = second;
        DWORD flags{};
        if (!host || !second || second==host || !ok("flags",dp->GetPlayerFlags(second,&flags)) ||
            !(flags & DPPLAYER_LOCAL) || !drain(0,0,0) || creates != 1 || destroys) return false;
        if (!population(2) || !exchange(host,second,101) || !exchange(second,host,102)) return false;
        LocalPair routes(host,second);
        if (!filteredRoundTrip() || !handshake(routes)) return false;
        std::puts("DM1 frame routed, stale token rejected, current reply matched");
        routes.retire();
        if (!ok("remove second",dp->DestroyPlayer(second))) return false;
        DPID removed = second;
        second = 0;
        if (!drain(0,0,0) || creates != 1 || destroys != 1) return false;
        if (!population(1) || !ok("host after removal",dp->GetPlayerFlags(host,&flags)) ||
            !(flags & DPPLAYER_LOCAL) || SUCCEEDED(dp->GetPlayerFlags(removed,&flags))) return false;
        if (!ok("remove host",dp->DestroyPlayer(host))) return false;
        host = 0;
        if (!ok("Close",dp->Close())) return false;
        opened = false;
        return true;
    }
};

int main(int argc, char** argv) {
    const bool server=argc==2 && !std::strcmp(argv[1],"--server");
    if (!server && argc!=1) return 2;
    if (FAILED(CoInitialize(nullptr))) return 2;
    bool passed = Pair{}.run(server);
    CoUninitialize();
    std::puts(!passed ? "probe failed" : server ? "server limitation reproduced" : "local pair passed");
    return passed ? 0 : 1;
}
