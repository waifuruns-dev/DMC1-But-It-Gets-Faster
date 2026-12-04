# DMC1 But It Gets Faster (v1.0.0)

Created by **waifu**.

A challenge mod for Devil May Cry 1 (HD Collection, PC): every new room speeds the game up, every
hit you take slows it back down.
- the current speed on screen, with a green `+0.10` or red `-0.30` when it changes
- an in-game settings menu (F6) for how much it speeds up and slows down, the limits, and more
- F7 resets the speed, F8 turns the mod off and on
- only DMC1 is affected; DMC2, DMC3 and the launcher are left alone
- drawn into the game's own frame, so OBS shows it; it can also write the speed to a text file

Player instructions are in `README.txt` (the one that ships in the release zip).

## Download
Get the zip from the Releases page and copy everything in it next to `dmc1.exe`.

## How it works
This started as a Cheat Engine table with a Lua script, featured in a video. The mod does the same
thing without Cheat Engine:
- `speed.*`: the game speed. Like Cheat Engine's speedhack, it makes the Windows clocks the game
  reads (`QueryPerformanceCounter`, `GetTickCount(64)`, `timeGetTime`) run faster or slower.
- `faster.*`: the rules. Watches the current room (stage `+0x270` track, `+0x274` room) and the
  player's HP (player `+0x17A2`) every frame.
- `game_addrs.*`: finds the stage and player pointers by searching the game's code (the same
  search as the DMC1 Practice Mod), so there are no hardcoded addresses.
- `overlay.*`: the speed display and the settings menu (Dear ImGui).
- `hooks.*`: draws in the D3D11 swap chain's Present, through its function table, before capture
  software sees the frame.
- `settings.*`: `dmc1_faster.ini`.
- `proxy.cpp`, `input_block.*`: the `dinput8.dll` proxy, and keeping menu keys away from the game.

## Building
CMake with a MinGW-w64 (llvm-mingw) or MSVC toolchain targeting x64 Windows; ImGui and MinHook
are fetched by CMake.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Pushing a tag like `v1.0.0` builds the DLL on GitHub and attaches the release zip
(`.github/workflows/release.yml`).

## Credits
- Original Cheat Engine table and idea: **waifu**
- Room and player research shared with the DMC1 Practice Mod (thanks to **serpentiem**'s DDMK and
  the community Cheat Engine tables by **Chris** and **Aisu**)
- Libraries: [Dear ImGui](https://github.com/ocornut/imgui) (MIT),
  [MinHook](https://github.com/TsudaKageyu/minhook) (BSD 2-Clause); see `THIRD-PARTY-NOTICES.txt`
- Font: EB Garamond by Georg Duffner and Octavio Pardo (SIL Open Font License 1.1)

## License
MIT (see `LICENSE`). Use it, change it, build your own things on it. If you do, a credit to
**waifu** is appreciated.

## About how this was made
This mod was made with the help of AI. The code was written with Claude (Anthropic's AI
assistant), directed and tested in-game by waifu.
