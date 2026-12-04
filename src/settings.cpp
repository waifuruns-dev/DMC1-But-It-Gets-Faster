#include "settings.h"
#include "log.h"

#include <windows.h>
#include <cstdio>
#include <cwchar>

Settings g_settings;

namespace {

std::wstring g_ini;
std::wstring g_folder;

std::wstring Str(const wchar_t* section, const wchar_t* key, const wchar_t* def) {
    wchar_t buf[512];
    GetPrivateProfileStringW(section, key, def, buf, 512, g_ini.c_str());
    return buf;
}

double Num(const wchar_t* section, const wchar_t* key, double def) {
    const std::wstring s = Str(section, key, L"");
    if (s.empty()) return def;
    wchar_t* end = nullptr;
    const double v = wcstod(s.c_str(), &end);
    return end == s.c_str() ? def : v;
}

// Keys as F1-F12 or a hex virtual-key code (0x75).
int Key(const wchar_t* key, int def) {
    const std::wstring s = Str(L"Keys", key, L"");
    if (s.empty()) return def;
    if ((s[0] == L'F' || s[0] == L'f') && s.size() > 1) {
        const int n = _wtoi(s.c_str() + 1);
        if (n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    const int v = (int)wcstol(s.c_str(), nullptr, 0);
    return v > 0 && v < 256 ? v : def;
}

std::wstring KeyName(int vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return L"F" + std::to_wstring(vk - VK_F1 + 1);
    wchar_t buf[16];
    swprintf(buf, 16, L"0x%02X", vk);
    return buf;
}

double Clamp(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

void PutNum(const wchar_t* section, const wchar_t* key, double v, const wchar_t* fmt) {
    wchar_t buf[64];
    swprintf(buf, 64, fmt, v);
    WritePrivateProfileStringW(section, key, buf, g_ini.c_str());
}

}  // namespace

void settings::Load(const std::wstring& iniPath) {
    g_ini = iniPath;
    Settings& s = g_settings;
    s.startSpeed = Clamp(Num(L"Speed", L"StartSpeed", s.startSpeed), 0.05, 20.0);
    s.roomIncrease = Clamp(Num(L"Speed", L"RoomIncrease", s.roomIncrease), 0.0, 5.0);
    s.hitDecrease = Clamp(Num(L"Speed", L"HitDecrease", s.hitDecrease), 0.0, 5.0);
    s.minSpeed = Clamp(Num(L"Speed", L"MinSpeed", s.minSpeed), 0.05, 20.0);
    s.maxSpeed = Clamp(Num(L"Speed", L"MaxSpeed", s.maxSpeed), s.minSpeed, 20.0);
    s.hitThreshold = (int)Clamp(Num(L"Speed", L"HitThreshold", s.hitThreshold), 0, 10000);
    s.hitCooldown = Clamp(Num(L"Speed", L"HitCooldown", s.hitCooldown), 0.0, 5.0);

    s.showSpeed = Num(L"Display", L"ShowSpeed", s.showSpeed ? 1 : 0) != 0;
    s.corner = (int)Clamp(Num(L"Display", L"Corner", s.corner), 0, 3);
    s.uiScale = (float)Clamp(Num(L"Display", L"UiScale", s.uiScale), 0.0, 3.0);
    s.writeSpeedFile = Num(L"Display", L"WriteSpeedFile", s.writeSpeedFile ? 1 : 0) != 0;

    s.menuKey = Key(L"Menu", s.menuKey);
    s.resetKey = Key(L"ResetSpeed", s.resetKey);
    s.toggleKey = Key(L"ModOnOff", s.toggleKey);
    s.startOn = Num(L"Keys", L"StartOn", s.startOn ? 1 : 0) != 0;

    s.targetExe = Str(L"General", L"TargetExe", s.targetExe.c_str());
    s.chainLoad = Str(L"General", L"ChainLoad", L"");

    if (GetFileAttributesW(g_ini.c_str()) == INVALID_FILE_ATTRIBUTES) {
        dlog::Write("dmc1_faster.ini not found: writing one with the defaults");
        Save();
        WritePrivateProfileStringW(L"Keys", L"Menu", KeyName(s.menuKey).c_str(), g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"ResetSpeed", KeyName(s.resetKey).c_str(), g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"ModOnOff", KeyName(s.toggleKey).c_str(), g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"StartOn", L"1", g_ini.c_str());
    }
}

bool settings::Save() {
    const Settings& s = g_settings;
    PutNum(L"Speed", L"StartSpeed", s.startSpeed, L"%.2f");
    PutNum(L"Speed", L"RoomIncrease", s.roomIncrease, L"%.2f");
    PutNum(L"Speed", L"HitDecrease", s.hitDecrease, L"%.2f");
    PutNum(L"Speed", L"MinSpeed", s.minSpeed, L"%.2f");
    PutNum(L"Speed", L"MaxSpeed", s.maxSpeed, L"%.2f");
    PutNum(L"Speed", L"HitThreshold", s.hitThreshold, L"%.0f");
    PutNum(L"Speed", L"HitCooldown", s.hitCooldown, L"%.2f");
    PutNum(L"Display", L"ShowSpeed", s.showSpeed ? 1 : 0, L"%.0f");
    PutNum(L"Display", L"Corner", s.corner, L"%.0f");
    PutNum(L"Display", L"UiScale", s.uiScale, L"%.2f");
    const BOOL ok = WritePrivateProfileStringW(L"Display", L"WriteSpeedFile", s.writeSpeedFile ? L"1" : L"0", g_ini.c_str());
    if (!ok) dlog::Write("Couldn't save dmc1_faster.ini (error %lu)", GetLastError());
    return ok != FALSE;
}

const std::wstring& settings::Folder() { return g_folder; }
void settings::SetFolder(const std::wstring& folder) { g_folder = folder; }
