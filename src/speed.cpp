#include "speed.h"
#include "log.h"

#include <windows.h>
#include <MinHook.h>

namespace {

using QpcFn = BOOL(WINAPI*)(LARGE_INTEGER*);
using Tick64Fn = ULONGLONG(WINAPI*)();
using TickFn = DWORD(WINAPI*)();
using TimeGetTimeFn = DWORD(WINAPI*)();

QpcFn g_realQpc = nullptr;
Tick64Fn g_realTick64 = nullptr;
TimeGetTimeFn g_realTimeGetTime = nullptr;
bool g_installed = false;

SRWLOCK g_lock = SRWLOCK_INIT;
double g_speed = 1.0;

// Each clock runs from a base: fake = fakeBase + (real - realBase) * speed. On a speed change the
// base moves to "now", so the fake clock carries on from where it was.
struct Clock {
    int64_t realBase = 0;
    int64_t fakeBase = 0;
    int64_t Fake(int64_t real, double s) const { return fakeBase + (int64_t)((double)(real - realBase) * s); }
    void Rebase(int64_t real, double oldSpeed) {
        fakeBase = Fake(real, oldSpeed);
        realBase = real;
    }
};
Clock g_qpc, g_tick, g_tgt;

int64_t RealQpc() {
    LARGE_INTEGER v{};
    g_realQpc(&v);
    return v.QuadPart;
}

BOOL WINAPI HookQpc(LARGE_INTEGER* out) {
    if (!out) return g_realQpc(out);
    LARGE_INTEGER real{};
    const BOOL ok = g_realQpc(&real);
    AcquireSRWLockShared(&g_lock);
    out->QuadPart = g_qpc.Fake(real.QuadPart, g_speed);
    ReleaseSRWLockShared(&g_lock);
    return ok;
}

ULONGLONG WINAPI HookTick64() {
    const int64_t real = (int64_t)g_realTick64();
    AcquireSRWLockShared(&g_lock);
    const int64_t v = g_tick.Fake(real, g_speed);
    ReleaseSRWLockShared(&g_lock);
    return (ULONGLONG)v;
}

DWORD WINAPI HookTick() { return (DWORD)HookTick64(); }

DWORD WINAPI HookTimeGetTime() {
    const int64_t real = (int64_t)g_realTimeGetTime();
    AcquireSRWLockShared(&g_lock);
    const int64_t v = g_tgt.Fake(real, g_speed);
    ReleaseSRWLockShared(&g_lock);
    return (DWORD)v;
}

bool Hook(HMODULE mod, const char* name, void* detour, void** original) {
    void* target = mod ? reinterpret_cast<void*>(GetProcAddress(mod, name)) : nullptr;
    if (!target) { dlog::Write("[Speed] %s not found", name); return false; }
    if (MH_CreateHook(target, detour, original) != MH_OK || MH_EnableHook(target) != MH_OK) {
        dlog::Write("[Speed] couldn't hook %s", name);
        return false;
    }
    return true;
}

}  // namespace

bool speed::Install() {
    if (g_installed) return true;
    const MH_STATUS init = MH_Initialize();
    if (init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED) {
        dlog::Write("[Speed] MinHook failed to initialize");
        return false;
    }
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    HMODULE winmm = LoadLibraryW(L"winmm.dll");

    // The originals are known before the hooks go live, so the clocks start equal to real time.
    g_realQpc = reinterpret_cast<QpcFn>(GetProcAddress(k32, "QueryPerformanceCounter"));
    g_realTick64 = reinterpret_cast<Tick64Fn>(GetProcAddress(k32, "GetTickCount64"));
    g_realTimeGetTime = winmm ? reinterpret_cast<TimeGetTimeFn>(GetProcAddress(winmm, "timeGetTime")) : nullptr;
    if (!g_realQpc || !g_realTick64) { dlog::Write("[Speed] clock functions not found"); return false; }
    g_qpc.realBase = g_qpc.fakeBase = RealQpc();
    g_tick.realBase = g_tick.fakeBase = (int64_t)g_realTick64();
    if (g_realTimeGetTime) g_tgt.realBase = g_tgt.fakeBase = (int64_t)g_realTimeGetTime();

    // MinHook hands back trampolines to the real functions; they replace the pointers above.
    bool ok = Hook(k32, "QueryPerformanceCounter", reinterpret_cast<void*>(&HookQpc), reinterpret_cast<void**>(&g_realQpc));
    ok = Hook(k32, "GetTickCount64", reinterpret_cast<void*>(&HookTick64), reinterpret_cast<void**>(&g_realTick64)) && ok;
    TickFn unusedTick = nullptr;  // GetTickCount is answered from GetTickCount64
    ok = Hook(k32, "GetTickCount", reinterpret_cast<void*>(&HookTick), reinterpret_cast<void**>(&unusedTick)) && ok;
    if (g_realTimeGetTime)
        ok = Hook(winmm, "timeGetTime", reinterpret_cast<void*>(&HookTimeGetTime),
                  reinterpret_cast<void**>(&g_realTimeGetTime)) && ok;
    g_installed = true;
    dlog::Write(ok ? "[Speed] game clocks hooked" : "[Speed] some clocks couldn't be hooked (speed changes may be partial)");
    return ok;
}

void speed::Set(double multiplier) {
    if (!g_installed) return;
    AcquireSRWLockExclusive(&g_lock);
    const double old = g_speed;
    if (multiplier != old) {
        g_qpc.Rebase(RealQpc(), old);
        g_tick.Rebase((int64_t)g_realTick64(), old);
        if (g_realTimeGetTime) g_tgt.Rebase((int64_t)g_realTimeGetTime(), old);
        g_speed = multiplier;
    }
    ReleaseSRWLockExclusive(&g_lock);
}

double speed::Get() {
    AcquireSRWLockShared(&g_lock);
    const double s = g_speed;
    ReleaseSRWLockShared(&g_lock);
    return s;
}

uint64_t speed::RealMs() {
    return g_realTick64 ? g_realTick64() : GetTickCount64();
}
