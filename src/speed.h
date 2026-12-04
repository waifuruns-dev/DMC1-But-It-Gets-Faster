#pragma once
#include <cstdint>

// Game speed, the same way Cheat Engine's speedhack does it: the Windows clocks the game reads
// (QueryPerformanceCounter, GetTickCount / GetTickCount64, timeGetTime) are made to run faster or
// slower than real time. Changing the speed never makes a clock jump or go backwards.
namespace speed {

bool Install();             // hooks the clocks; call once, in dmc1.exe only
void Set(double multiplier);  // 1.0 = normal
double Get();

// Real (unscaled) time, for the mod's own timers.
uint64_t RealMs();

}  // namespace speed
