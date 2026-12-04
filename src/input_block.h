#pragma once

// Stops the game from seeing keyboard input while the settings menu is open. DMC1 reads the
// keyboard through DirectInput.
namespace input_block {

void Install();  // once, in dmc1.exe

// Set by the menu.
void SetBlocked(bool blocked);

}  // namespace input_block
