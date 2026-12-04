#include "faster.h"
#include "game_addrs.h"
#include "log.h"
#include "settings.h"
#include "speed.h"

#include <windows.h>
#include <cstdio>

namespace {

// Offsets inside the game's structures (same as the DMC1 Practice Mod).
constexpr uintptr_t kTrack = 0x270;   // stage: current track (0 = title screen)
constexpr uintptr_t kRoom = 0x274;    // stage: current room
constexpr uintptr_t kActorHp = 0x17A2;  // player: HP (2 bytes)

bool g_on = true;
double g_speed = 1.0;
faster::Change g_last;

// What was seen last frame.
bool g_haveRoom = false;
uint32_t g_track = 0, g_room = 0;
uintptr_t g_actor = 0;
bool g_haveHp = false;
int g_hp = 0;
uint64_t g_hitCooldownUntil = 0;

uint64_t g_nextResolve = 0;
bool g_resolved = false;
int g_resolveTries = 0;

template <typename T>
bool Read(uintptr_t addr, T& out) {
    SIZE_T got = 0;
    return addr && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(addr), &out, sizeof(T), &got) &&
           got == sizeof(T);
}

double Clamp(double v) {
    if (v < g_settings.minSpeed) v = g_settings.minSpeed;
    if (v > g_settings.maxSpeed) v = g_settings.maxSpeed;
    return v;
}

void WriteSpeedFile() {
    if (!g_settings.writeSpeedFile) return;
    const std::wstring path = settings::Folder() + L"dmc1_faster_speed.txt";
    FILE* f = _wfopen(path.c_str(), L"w");
    if (!f) return;
    fprintf(f, "%.2f\n", g_on ? g_speed : 1.0);
    fclose(f);
}

void Apply() {
    speed::Set(g_on ? g_speed : 1.0);
    WriteSpeedFile();
}

void Bump(double amount, const char* why) {
    const double before = g_speed;
    g_speed = Clamp(g_speed + amount);
    g_last.amount = g_speed - before;
    g_last.atMs = speed::RealMs();
    Apply();
    dlog::Write("%s: %.2fx -> %.2fx", why, before, g_speed);
}

// Forget what was seen, so nothing counts until fresh values come in.
void ForgetState() {
    g_haveRoom = false;
    g_haveHp = false;
}

}  // namespace

void faster::Init() {
    g_on = g_settings.startOn;
    g_speed = Clamp(g_settings.startSpeed);
    Apply();
}

bool faster::AddressesFound() { return g_resolved; }

void faster::Update() {
    const uint64_t now = speed::RealMs();
    if (!g_resolved) {
        // Newer builds keep their code encrypted for a moment after launch: try twice a second.
        if (now < g_nextResolve) return;
        g_nextResolve = now + 500;
        ++g_resolveTries;
        g_resolved = game_addrs::Resolve(g_resolveTries == 120);  // log what's missing after a minute
        if (!g_resolved) return;
    }
    if (!g_on) return;

    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    uintptr_t stage = 0, actor = 0;
    uint32_t track = 0, room = 0;
    if (!Read(base + g_addrs.stage, stage) || !Read(stage + kTrack, track) || !Read(stage + kRoom, room)) {
        ForgetState();
        return;
    }

    // New room: speed up. Not for the title screen (track 0), or for the first room seen.
    const bool roomChanged = g_haveRoom && (track != g_track || room != g_room);
    if (roomChanged && track != 0 && g_track != 0) Bump(g_settings.roomIncrease, "New room");
    g_track = track;
    g_room = room;
    g_haveRoom = true;

    // Hit: HP dropped by more than the threshold since last frame, in the same room, same player.
    uint16_t hp = 0;
    if (track == 0 || !Read(base + g_addrs.actor, actor) || !actor || !Read(actor + kActorHp, hp)) {
        g_haveHp = false;
        return;
    }
    if (roomChanged || actor != g_actor) g_haveHp = false;  // a load can rewrite HP
    g_actor = actor;
    const int hpNow = (int16_t)hp;  // the game stores HP signed; below 0 means dead
    if (g_haveHp && g_hp - hpNow > g_settings.hitThreshold && now >= g_hitCooldownUntil) {
        Bump(-g_settings.hitDecrease, "Hit");
        g_hitCooldownUntil = now + (uint64_t)(g_settings.hitCooldown * 1000.0);
    }
    g_hp = hpNow;
    g_haveHp = true;
}

void faster::Reset() {
    g_speed = Clamp(g_settings.startSpeed);
    g_last = faster::Change{};
    Apply();
    dlog::Write("Speed reset to %.2fx", g_speed);
}

void faster::SetOn(bool on) {
    if (on == g_on) return;
    g_on = on;
    ForgetState();
    Apply();
    dlog::Write(on ? "Mod on (%.2fx)" : "Mod off (normal speed; %.2fx is kept for when it's back on)", g_speed);
}

bool faster::On() { return g_on; }
double faster::Speed() { return g_speed; }
faster::Change faster::LastChange() { return g_last; }

void faster::ApplyLimits() {
    g_speed = Clamp(g_speed);
    Apply();
}
