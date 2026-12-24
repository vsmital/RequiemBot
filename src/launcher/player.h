#pragma once
#include "build_id.h"

struct Player {
    fs::path home, game;
    std::wstring map, bots, spectator;

    bool read() {
        wchar_t path[MAX_PATH]{};
        auto n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if (!n || n>=MAX_PATH) return false;
        home=fs::path(path).parent_path();
        auto ini=home/L"requiembot.ini";
        auto setting=[&](const wchar_t* key) {
            wchar_t value[MAX_PATH]{};
            auto size=GetPrivateProfileStringW(L"RequiemBot",key,L"",value,MAX_PATH,ini.c_str());
            return size<MAX_PATH-1 ? std::wstring(value) : std::wstring();
        };
        auto folder=setting(L"GameDir");
        if (folder.empty()) return false;
        game=(home/folder).lexically_normal();
        if (game.filename().empty()) game=game.parent_path();
        map=setting(L"Map");
        bots=setting(L"Bots");
        spectator=setting(L"Spectator");
        return game.filename()==L"dm-test" && game.native().size()+20<MAX_PATH &&
               bots.size()==1 && bots[0]>=L'1' && bots[0]<=L'4' &&
               map.size()==3 && map.substr(0,2)==L"DM" && map[2]>=L'1' && map[2]<=L'7' &&
               ((map==L"DM1" && spectator==L"0") || (bots==L"4" && spectator==L"1"));
    }

    bool preset() const {
        std::ifstream in(game/L"Gamers"/(map+L".mpc"));
        std::string mode, count, level;
        return std::getline(in,mode) && mode=="0" && std::getline(in,count) && count=="1" &&
               std::getline(in,level) && level==std::string("DM")+static_cast<char>(map[2]) &&
               fs::is_regular_file(game/L"Maps"/(map+L".jam"));
    }

    bool configure() const {
        // Set only play options. No timed quit, audit, controlled trials or guided approaches.
        for (auto k : {L"QUIT",L"AUDIT",L"GALLERY",L"LOW_AMMO",L"LIFE",L"GEAR",
                       L"RAMP",L"PICKUP",L"DUEL",L"NAV",L"LOOP",L"COMBAT",L"FIGHT"}) {
            bool on=std::wstring(k)==L"NAV" || std::wstring(k)==L"LOOP" ||
                    std::wstring(k)==L"COMBAT" || std::wstring(k)==L"FIGHT";
            if (_wputenv_s((std::wstring(L"REQUIEMBOT_TEST_")+k).c_str(),on ? L"1" : L"")) return false;
        }
        return !_wputenv_s(L"REQUIEMBOT_TEST_MAP",map.c_str()) &&
               !_wputenv_s(L"REQUIEMBOT_COUNT",bots.c_str()) &&
               !_wputenv_s(L"REQUIEMBOT_SPECTATE",spectator==L"1" ? L"1" : L"");
    }
};
