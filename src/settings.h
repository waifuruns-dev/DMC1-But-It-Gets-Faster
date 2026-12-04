#pragma once
#include <string>

// Everything in dmc1_faster.ini. The in-game menu changes these and saves them back.
struct Settings {
    // [Speed]
    double startSpeed = 1.0;   // speed when the game starts and after a reset
    double roomIncrease = 0.1;  // added each time you enter a new room
    double hitDecrease = 0.3;   // taken away each time you get hit
    double minSpeed = 0.2;
    double maxSpeed = 5.0;
    int hitThreshold = 50;      // a hit must take away more than this much HP to count
    double hitCooldown = 0.5;   // seconds (real time) after a counted hit in which further hits don't count

    // [Display]
    bool showSpeed = true;
    int corner = 1;             // 0 top left, 1 top right, 2 bottom left, 3 bottom right
    float uiScale = 0.0f;       // 0 = automatic from the window height
    bool writeSpeedFile = false;  // dmc1_faster_speed.txt, for an OBS text source

    // [Keys] (virtual-key codes)
    int menuKey = 0x75;    // F6
    int resetKey = 0x76;   // F7
    int toggleKey = 0x77;  // F8: the whole mod on / off
    bool startOn = true;

    // [General]
    std::wstring targetExe = L"dmc1.exe";
    std::wstring chainLoad;  // another proxy DLL to load too (e.g. the practice mod renamed)
};

extern Settings g_settings;

namespace settings {
void Load(const std::wstring& iniPath);
bool Save();  // writes the [Speed] and [Display] values back to the INI
const std::wstring& Folder();  // folder of the DLL, with a trailing backslash
void SetFolder(const std::wstring& folder);
}  // namespace settings
