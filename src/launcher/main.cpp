#include "player.h"
// Fixed-base D3D build. Only read the documented observation fields.
#include "observe.h"
#include "motion.h"

static std::string sample(HANDLE process, Identity& last, Identity& other) {
    auto read = [process](DWORD address, DWORD& value) {
        SIZE_T n{};
        return ReadProcessMemory(process, reinterpret_cast<void*>(address),
                                 &value, sizeof value, &n) && n == sizeof value;
    };
    return observe(read, last, other);
}

// Observe the local queue twice. No raw player or map data leaves the process pair.
static bool captureMap(HANDLE process, std::ofstream& out) {
    using namespace requiem;
    constexpr DWORD game=0x5df9b0, queue=game+0xa64+0x44;
    struct Buffer { unsigned char bytes[256]; DWORD length; } a{}, b{};
    auto read = [&](DWORD address, auto& value) {
        SIZE_T n{};
        return ReadProcessMemory(process,reinterpret_cast<void*>(address),&value,sizeof value,&n)
            && n==sizeof value;
    };
    const auto map=Tick0::configured();
    DWORD role{}, token{}, parsed{}, session{}, after{};
    if (!read(game+0x2c,role) || role!=1 || !read(game+0x108,session) || !session ||
        !read(queue,a) || a.length>sizeof a.bytes || !Tick0::prefix(a.bytes,sizeof a.bytes,map) ||
        !read(0x5cc214,token) || Tick0::get(a.bytes+5)!=token ||
        !read(game+0xc24,parsed) || (!a.length && parsed!=token) ||
        !read(queue,b) || std::memcmp(&a,&b,sizeof a) ||
        !read(game+0x108,after) || after!=session) return false;
    auto layout=Tick0::inspect(a.bytes,a.length ? a.length : sizeof a.bytes,!a.length,map);
    if (!layout.bytes) return false;
    out << (a.length ? "queued" : "residual") << " bytes=" << layout.bytes
        << " teams=" << layout.teams << " objects=" << layout.objects
        << " ids=" << layout.ids << std::endl;
    return a.length!=0;
}

int wmain(int argc, wchar_t** argv) {
    Player options;
    const bool checkPackage=argc==2 && std::wstring(argv[1])==L"--check-package";
    const bool checkGame=argc==2 && std::wstring(argv[1])==L"--check-game";
    const bool play=argc==1 || checkPackage || checkGame;
    HMODULE module{};
    HOOKPROC callback{};
    if (play) {
        if (!options.read() || !options.configure()) {
            std::cerr << "Invalid requiembot.ini. See README.txt for game folder, map and bot settings.\n";
            return 7;
        }
        module=LoadLibraryW((options.home/L"requiembot-dm1.dll").c_str());
        callback=module ? reinterpret_cast<HOOKPROC>(GetProcAddress(module,"Dm1Message")) : nullptr;
        if (!callback) {
            std::cerr << "Missing or incompatible requiembot-dm1.dll\n";
            return 8;
        }
        std::wcout << options.map << L" bots=" << options.bots << L" spectator=" << options.spectator << std::endl;
        if (checkPackage) return 0;
    }
    const bool duelMotion = argc == 2 && std::wstring(argv[1]) == L"--dm1-motion";
    const bool motion = duelMotion || (argc == 2 && std::wstring(argv[1]) == L"--observe-motion");
    const bool stationary = play || duelMotion || (argc == 2 && std::wstring(argv[1]) == L"--dm1-stationary");
    const bool client = argc == 2 && std::wstring(argv[1]) == L"--client";
    auto exe = play ? options.game/L"D3D.exe" : fs::absolute(client ? L"vendor/dm-client/D3D.exe" : L"vendor/dm-test/D3D.exe");
    if (!supported(exe)) {
        std::cerr << "Missing or unsupported D3D.exe\n";
        return 2;
    }
    if (play && !options.preset()) {
        std::cerr << "Missing map or unsupported preset. Use one matching free-for-all map.\n";
        return 9;
    }
    if (checkGame) return 0;
    if (argc == 2 && std::wstring(argv[1]) == L"--check") return 0;
    if (!stationary && !client && !motion && (argc != 2 || std::wstring(argv[1]) != L"--observe")) return 3;
    auto base = _wgetenv(L"LOCALAPPDATA");
    if (!base) return 4;
    auto dir = fs::path(base) / L"requiembot";
    fs::create_directories(dir);
    std::ofstream log(dir / (client ? L"client.log" : L"requiembot.log"), std::ios::app);
    if (!log) return 5;
    STARTUPINFOW si{sizeof si};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE, 0,
                        nullptr, exe.parent_path().c_str(), &si, &pi)) {
        std::cerr << "CreateProcess failed " << GetLastError() << '\n';
        return 6;
    }
    HHOOK gameHook{};
    if (stationary) {
        if (!play) module=LoadLibraryW(fs::absolute(L"build/requiembot-dm1.dll").c_str());
        if (!play) callback=module ? reinterpret_cast<HOOKPROC>(GetProcAddress(module,"Dm1Message")) : nullptr;
        DWORD error=callback ? ERROR_SUCCESS : GetLastError();
        if (callback) {
            // The new game thread can still be initializing its message queue.
            for (unsigned attempt=0;attempt<101;++attempt) {
                gameHook=SetWindowsHookExW(WH_GETMESSAGE,callback,module,pi.dwThreadId);
                if (gameHook) break;
                error=GetLastError();
                if (error!=ERROR_INVALID_PARAMETER || WaitForSingleObject(pi.hThread,50)!=WAIT_TIMEOUT) break;
            }
        }
        if (!gameHook) std::cerr << "DM1 callback unavailable " << error << '\n';
        else log << "DM1 callback registered pid=" << pi.dwProcessId << std::endl;
    }
    CloseHandle(pi.hThread);
    std::cout << pi.dwProcessId << std::endl;
    log << "D3D observer pid=" << pi.dwProcessId << " bots=" << stationary << std::endl;
    const auto start = GetTickCount64();
    std::string previous;
    Identity identity{}, other{};
    unsigned heartbeat = 0;
    std::ofstream frames;
    if (!client) frames.open(dir / L"dm1-frame.log",std::ios::trunc);
    MotionSampler sampler;
    std::ofstream positions;
    if (motion) positions.open(dir / L"motion.csv",std::ios::trunc);
    bool gotFrame=false;
    ULONGLONG fastUntil=0, nextSample=0;
    while (WaitForSingleObject(pi.hProcess, motion ? 4 : GetTickCount64()<fastUntil ? 1 : 100) == WAIT_TIMEOUT) {
        const auto now=GetTickCount64();
        if (motion && positions) sampler.poll(pi.hProcess,positions,duelMotion);
        if (!client && !gotFrame && now<fastUntil)
            gotFrame=captureMap(pi.hProcess,frames);
        if (now<nextSample) continue;
        nextSample=now+100;
        auto current = sample(pi.hProcess, identity, other);
        if (!client && !fastUntil && current.rfind("state=1 ",0)==0)
            fastUntil=now+10000;
        if (previous != current || ++heartbeat >= 50) {
            log << GetTickCount64()-start << "ms " << current << std::endl;
            previous = current;
            heartbeat = 0;
        }
    }
    DWORD code{};
    GetExitCodeProcess(pi.hProcess, &code);
    log << "exit=" << code << std::endl;
    if (gameHook) UnhookWindowsHookEx(gameHook);
    CloseHandle(pi.hProcess);
    return stationary && !gameHook ? 10 : 0;
}
