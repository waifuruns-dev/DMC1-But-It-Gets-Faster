#pragma once
#include <cstdint>
#include <string>

// The rules: every new room speeds the game up, every hit slows it down.
namespace faster {

void Init();
void Update();      // once per frame, while the mod is on
void Reset();       // back to the starting speed
void SetOn(bool on);  // off = normal speed, nothing tracked
bool On();

double Speed();     // the mod's current speed (what the game runs at while the mod is on)
void ApplyLimits(); // after the min / max changed in the menu

// The last change, for the overlay: amount (+ / -) and when (real ms). 0 when none yet.
struct Change { double amount = 0; uint64_t atMs = 0; };
Change LastChange();

bool AddressesFound();

}  // namespace faster
