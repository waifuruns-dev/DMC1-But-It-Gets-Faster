DMC1 BUT IT GETS FASTER  v1.0.0
Devil May Cry HD Collection (PC) - Devil May Cry 1
Created by waifu
=================================================

Every new room you enter speeds the game up. Every hit you take slows it back down. How far you
get before it's too fast to handle is up to you. The current speed is shown on screen, and how
much it goes up and down can be changed in the game.


INSTALL
-------
1. Open the game folder: in Steam, right-click Devil May Cry HD Collection > Manage >
   Browse local files.
2. Copy everything from this zip into that folder (next to dmc1.exe):
     dinput8.dll, dmc1_faster.ini, README.txt, THIRD-PARTY-NOTICES.txt, fonts\
3. Start Devil May Cry 1 from the launcher as usual. The speed shows in the top-right corner.

Only Devil May Cry 1 is affected: DMC2, DMC3 and the launcher run normally.

To uninstall, delete dinput8.dll (and the other files if you like).


KEYS
----
   F6   settings menu (changes are saved when you close it)
   F7   reset the speed to the starting speed
   F8   turn the mod on / off (off = normal speed; your speed is kept for when it's back on)

The keys can be changed in dmc1_faster.ini.


HOW IT WORKS
------------
- Entering a new room: speed goes up by 0.10.
- Getting hit (losing more than 50 HP at once): speed goes down by 0.30. Hits in the half second
  after that don't count again, so one combo slows you down once.
- The speed stays between 0.20x and 5.00x, and starts at 1.00x.
- The title screen doesn't count as a room.
All of these numbers can be changed in the F6 menu or in dmc1_faster.ini.


SETTINGS MENU (F6)
------------------
Up / Down picks a line, Left / Right changes it (hold Shift for bigger steps), Enter on
"Reset speed" resets it. F6 or Esc closes the menu and saves. While the menu is open, the game
doesn't see your keyboard (a controller still works in the game).

   Speed up per new room        how much each new room adds
   Slow down per hit            how much each hit takes away
   A hit counts above (HP)      smaller hits than this are ignored
   Hits after a hit ignored for the cooldown after a counted hit (0 = every hit counts)
   Slowest / Fastest speed      the limits
   Starting speed               where it starts, and where F7 puts it back
   Show speed on screen         the speed display on / off
   Speed position               which corner it's in
   Write speed to file (OBS)    also writes the speed to dmc1_faster_speed.txt, for an OBS
                                text source ("Read from file")


ON STREAM AND IN RECORDINGS
---------------------------
The speed is drawn into the game's own picture, so OBS (Game Capture) shows it.


WITH THE DMC1 PRACTICE MOD
--------------------------
Both mods come as dinput8.dll, so only one can have that name. To use both:
1. Keep the practice mod's dinput8.dll as it is.
2. Rename this mod's dinput8.dll to dmc1_faster.dll and put it in the game folder, with
   dmc1_faster.ini and the other files.
3. In dmc1_practice.ini, set:  ChainLoad = dmc1_faster.dll
The default keys of the two mods don't clash.


IF SOMETHING DOESN'T WORK
-------------------------
The mod writes dmc1_faster.log next to the game. If the speed changes but rooms or hits don't do
anything, the menu says "Waiting for the game" and the log says what wasn't found: please send it.

The mod finds what it needs by searching the game's code, not by fixed addresses, so it works on
both the 2018 Steam build and the newer one, and should survive game updates.


CREDITS
-------
- Made by waifu, with Claude (Anthropic's AI assistant) writing the code.
- Libraries: Dear ImGui and MinHook (licenses in THIRD-PARTY-NOTICES.txt).
- Font: EB Garamond (SIL Open Font License, fonts\EBGaramond-OFL.txt).


VERSION HISTORY
---------------
1.0.0  First release: the original Cheat Engine table turned into a stand-alone mod, with the
       speed on screen and an in-game settings menu.
