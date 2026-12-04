#pragma once

// What's drawn on screen: the current speed (with the last + / - change), short messages, and the
// settings menu.
namespace overlay {

bool SetDisplayHeight(unsigned height);  // true if the UI scale changed (fonts need rebuilding)
void LoadFonts();
void ApplyStyle();

void HandleKeys(bool focused);  // hotkeys and menu navigation, once per frame
void Draw();
bool WantsDraw();

}  // namespace overlay
