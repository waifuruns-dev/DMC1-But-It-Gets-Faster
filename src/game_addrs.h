#pragma once
#include <cstdint>

// Addresses inside dmc1.exe (offsets from the exe's base) that move between game builds. Found at
// startup by searching the game's code for the instructions that use them, so the mod works on
// both the 2018 Steam build and the newer one, and survives updates that keep the same code.
// Same search as the DMC1 Practice Mod. 0 = not found yet.
struct GameAddrs {
    uintptr_t stage = 0;  // -> stage / room manager (+0x270 track, +0x274 room)
    uintptr_t actor = 0;  // -> player (+0x17A2 HP)
};

extern GameAddrs g_addrs;

namespace game_addrs {

// One search; true if everything was found. Newer builds keep their code encrypted until the game
// has started (Steam's protection), so the caller retries until this succeeds.
bool Resolve(bool logMisses);

}  // namespace game_addrs
