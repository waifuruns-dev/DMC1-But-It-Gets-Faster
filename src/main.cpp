#include "faster.h"
#include "hooks.h"
#include "input_block.h"
#include "log.h"
#include "settings.h"
#include "speed.h"
#include "version.h"

#include <windows.h>
#include <string>

namespace {

HMODULE g_self = nullptr;

std::wstring FolderOf(HMODULE mod) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(mod, path, MAX_PATH);
    std::wstring p(path);
    const size_t slash = p.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"" : p.substr(0, slash + 1);
}

std::wstring ExeName() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p(path);
    const size_t slash = p.find_last_of(L"\\/");
    return slash == std::wstring::npos ? p : p.substr(slash + 1);
}

bool InTargetGame() { return _wcsicmp(ExeName().c_str(), g_settings.targetExe.c_str()) == 0; }

DWORD WINAPI InitThread(LPVOID) {
    // Another mod that also wants to be dinput8.dll (e.g. the DMC1 Practice Mod, renamed).
    if (!g_settings.chainLoad.empty()) {
        const std::wstring full = settings::Folder() + g_settings.chainLoad;
        if (LoadLibraryW(full.c_str())) dlog::Write("Chain-loaded %ls", g_settings.chainLoad.c_str());
        else dlog::Write("Couldn't chain-load %ls (error %lu)", g_settings.chainLoad.c_str(), GetLastError());
    }

    // The HD Collection folder also holds dmc2.exe, dmc3.exe and the launcher, which load this DLL
    // too. Nothing is changed in them.
    if (!InTargetGame()) return 0;

    speed::Install();
    faster::Init();
    input_block::Install();

    // Wait for the game to load D3D11 before hooking it.
    for (int i = 0; i < 300 && !GetModuleHandleW(L"d3d11.dll"); ++i) Sleep(100);
    // Loaded by another mod (renamed): let that mod hook the game's drawing first, so the two
    // overlays chain instead of both grabbing it at the same moment.
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(g_self, self, MAX_PATH);
    const wchar_t* file = wcsrchr(self, L'\\');
    if (_wcsicmp(file ? file + 1 : self, L"dinput8.dll") != 0) Sleep(3000);
    if (!hooks::InstallD3D11()) dlog::Write("Overlay disabled: D3D11 hook failed (the speed still changes)");
    return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = mod;
        DisableThreadLibraryCalls(mod);

        const std::wstring folder = FolderOf(mod);
        settings::SetFolder(folder);

        // Only the game itself writes the log (the launcher and dmc2 / dmc3 would overwrite it).
        // Read the target exe name from the INI first.
        wchar_t target[MAX_PATH];
        GetPrivateProfileStringW(L"General", L"TargetExe", L"dmc1.exe", target, MAX_PATH,
                                 (folder + L"dmc1_faster.ini").c_str());
        if (_wcsicmp(ExeName().c_str(), target) != 0) {
            g_settings.targetExe = target;
            return TRUE;
        }
        dlog::Open(folder + L"dmc1_faster.log");
        dlog::Write("DMC1 But It Gets Faster %s by waifu", kVersion);
        {
            const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
            dlog::Write("Game: %ls, PE timestamp %08X", ExeName().c_str(), nt->FileHeader.TimeDateStamp);
        }
        settings::Load(folder + L"dmc1_faster.ini");
        dlog::Write("Room +%.2f, hit -%.2f (above %d HP), speed %.2f-%.2f, start %.2f",
                    g_settings.roomIncrease, g_settings.hitDecrease, g_settings.hitThreshold,
                    g_settings.minSpeed, g_settings.maxSpeed, g_settings.startSpeed);

        // Heavy work happens on a separate thread; DllMain must stay minimal.
        HANDLE t = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
