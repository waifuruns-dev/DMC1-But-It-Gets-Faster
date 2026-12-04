#include "input_block.h"
#include "log.h"

#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>

#include <MinHook.h>
#include <atomic>
#include <cstring>
#include <map>
#include <mutex>

namespace {

// {6F1D2B61-D5A0-11CF-BFC7-444553540000} and {BF798031-483A-4DA2-AA99-5D64ED369700}, defined here so
// we don't need dxguid.lib.
const GUID kSysKeyboard = {0x6F1D2B61, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID kIidDirectInput8W = {0xBF798031, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}};

using GetDeviceStateFn = HRESULT(STDMETHODCALLTYPE*)(IDirectInputDevice8W*, DWORD, LPVOID);
using GetDeviceDataFn = HRESULT(STDMETHODCALLTYPE*)(IDirectInputDevice8W*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);
using CreateFn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);

GetDeviceStateFn g_origGetState = nullptr;
GetDeviceDataFn g_origGetData = nullptr;

std::atomic<bool> g_blocked{false};
std::mutex g_mutex;
std::map<void*, bool> g_isKeyboard;  // device -> keyboard?, asked once per device

bool IsKeyboard(IDirectInputDevice8W* dev) {
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_isKeyboard.find(dev);
        if (it != g_isKeyboard.end()) return it->second;
    }
    DIDEVICEINSTANCEW info{};
    info.dwSize = sizeof(info);
    const bool kb = SUCCEEDED(dev->GetDeviceInfo(&info)) && GET_DIDEVICE_TYPE(info.dwDevType) == DI8DEVTYPE_KEYBOARD;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_isKeyboard[dev] = kb;
    return kb;
}

HRESULT STDMETHODCALLTYPE HookedGetState(IDirectInputDevice8W* dev, DWORD size, LPVOID data) {
    HRESULT hr = g_origGetState(dev, size, data);
    if (SUCCEEDED(hr) && g_blocked && data && IsKeyboard(dev)) memset(data, 0, size);
    return hr;
}

HRESULT STDMETHODCALLTYPE HookedGetData(IDirectInputDevice8W* dev, DWORD objSize, LPDIDEVICEOBJECTDATA data,
                                        LPDWORD inOut, DWORD flags) {
    HRESULT hr = g_origGetData(dev, objSize, data, inOut, flags);
    // Still drain the buffer, but report no key events.
    if (SUCCEEDED(hr) && g_blocked && inOut && IsKeyboard(dev)) *inOut = 0;
    return hr;
}

}  // namespace

// Every DirectInput device shares the same functions inside the system's dinput8.dll. A keyboard
// device of our own shows where they are, so the game's keyboard is covered however this DLL was
// loaded (as dinput8.dll, or chain-loaded by another mod) and whenever the game made its device.
void input_block::Install() {
    wchar_t path[MAX_PATH];
    GetSystemDirectoryW(path, MAX_PATH);
    lstrcatW(path, L"\\dinput8.dll");
    HMODULE real = LoadLibraryW(path);
    auto create = real ? reinterpret_cast<CreateFn>(GetProcAddress(real, "DirectInput8Create")) : nullptr;
    IDirectInput8W* di = nullptr;
    IDirectInputDevice8W* kb = nullptr;
    if (!create || FAILED(create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, kIidDirectInput8W,
                                 reinterpret_cast<void**>(&di), nullptr)) || !di ||
        FAILED(di->CreateDevice(kSysKeyboard, &kb, nullptr)) || !kb) {
        dlog::Write("[Input] couldn't make a DirectInput keyboard; menu keys will also reach the game");
        if (di) di->Release();
        return;
    }
    void** vt = *reinterpret_cast<void***>(kb);
    const MH_STATUS init = MH_Initialize();
    const bool ok = (init == MH_OK || init == MH_ERROR_ALREADY_INITIALIZED) &&
                    MH_CreateHook(vt[9], reinterpret_cast<void*>(&HookedGetState), reinterpret_cast<void**>(&g_origGetState)) == MH_OK &&
                    MH_CreateHook(vt[10], reinterpret_cast<void*>(&HookedGetData), reinterpret_cast<void**>(&g_origGetData)) == MH_OK &&
                    MH_EnableHook(vt[9]) == MH_OK && MH_EnableHook(vt[10]) == MH_OK;
    dlog::Write(ok ? "[Input] keyboard hooks installed" : "[Input] couldn't hook the keyboard; menu keys will also reach the game");
    // Our device is only needed to find the functions; the hooks live on in dinput8.dll, which stays loaded.
    kb->Release();
    di->Release();
}

void input_block::SetBlocked(bool blocked) { g_blocked = blocked; }
