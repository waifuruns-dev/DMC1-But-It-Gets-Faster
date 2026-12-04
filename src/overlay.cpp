#include "overlay.h"
#include "faster.h"
#include "input_block.h"
#include "log.h"
#include "settings.h"
#include "speed.h"
#include "version.h"

#include <windows.h>
#include <imgui.h>

#include <cmath>
#include <cstdio>
#include <string>

namespace {

float g_uiScale = 1.0f;
ImFont* g_uiFont = nullptr;
ImFont* g_bigFont = nullptr;

bool g_menuOpen = false;
bool g_unblockPending = false;  // menu closed: the game gets the keyboard back once Esc is let go
int g_row = 0;
bool g_down[256] = {};  // key states last frame (for presses)

std::string g_message;
uint64_t g_messageUntil = 0;

constexpr uint64_t kChangeShowMs = 1500;  // how long "+0.10" / "-0.30" stays next to the speed

float S(float px) { return px * g_uiScale; }

void Say(const std::string& m, int ms = 2500) {
    g_message = m;
    g_messageUntil = speed::RealMs() + ms;
}

bool Pressed(int vk, bool focused) {
    const bool down = focused && (GetAsyncKeyState(vk) & 0x8000) != 0;
    const bool pressed = down && !g_down[vk & 0xFF];
    g_down[vk & 0xFF] = down;
    return pressed;
}

std::string Narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &out[0], n, nullptr, nullptr);
    return out;
}

// UTF-8 path (what ImGui takes), so game folders with any characters work.
bool FileExists(const std::string& utf8) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &w[0], n);
    return GetFileAttributesW(w.c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::string Fmt(const char* fmt, double v) {
    char buf[64];
    snprintf(buf, sizeof(buf), fmt, v);
    return buf;
}

std::string KeyName(int vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    char buf[16];
    snprintf(buf, sizeof(buf), "key 0x%02X", vk);
    return buf;
}

// ---- Settings menu -------------------------------------------------------------------------

enum Row {
    kRoomIncrease, kHitDecrease, kHitThreshold, kHitCooldown, kMinSpeed, kMaxSpeed, kStartSpeed,
    kShowSpeed, kCorner, kSpeedFile, kResetNow, kRowCount
};

const char* kCorners[] = {"Top left", "Top right", "Bottom left", "Bottom right"};

std::string RowLabel(int r) {
    switch (r) {
        case kRoomIncrease: return "Speed up per new room";
        case kHitDecrease: return "Slow down per hit";
        case kHitThreshold: return "A hit counts above (HP)";
        case kHitCooldown: return "Hits after a hit ignored for";
        case kMinSpeed: return "Slowest speed";
        case kMaxSpeed: return "Fastest speed";
        case kStartSpeed: return "Starting speed";
        case kShowSpeed: return "Show speed on screen";
        case kCorner: return "Speed position";
        case kSpeedFile: return "Write speed to file (OBS)";
        case kResetNow: return "Reset speed to starting speed";
    }
    return "";
}

std::string RowValue(int r) {
    const Settings& s = g_settings;
    switch (r) {
        case kRoomIncrease: return Fmt("+%.2f", s.roomIncrease);
        case kHitDecrease: return Fmt("-%.2f", s.hitDecrease);
        case kHitThreshold: return Fmt("%.0f", s.hitThreshold);
        case kHitCooldown: return Fmt("%.1f s", s.hitCooldown);
        case kMinSpeed: return Fmt("%.2fx", s.minSpeed);
        case kMaxSpeed: return Fmt("%.2fx", s.maxSpeed);
        case kStartSpeed: return Fmt("%.2fx", s.startSpeed);
        case kShowSpeed: return s.showSpeed ? "On" : "Off";
        case kCorner: return kCorners[s.corner];
        case kSpeedFile: return s.writeSpeedFile ? "On" : "Off";
        case kResetNow: return "Enter";
    }
    return "";
}

double Snap(double v, double step) { return std::round(v / step) * step; }

void Adjust(int r, int dir, bool big) {
    Settings& s = g_settings;
    const double sp = big ? 0.25 : 0.05;  // speeds: 0.05 per press, 0.25 with Shift
    auto adj = [&](double& v, double step, double lo, double hi) {
        v = Snap(v + dir * step, 0.01);
        if (v < lo) v = lo;
        if (v > hi) v = hi;
    };
    switch (r) {
        case kRoomIncrease: adj(s.roomIncrease, sp, 0.0, 5.0); break;
        case kHitDecrease: adj(s.hitDecrease, sp, 0.0, 5.0); break;
        case kHitThreshold: {
            double t = s.hitThreshold;
            adj(t, big ? 100.0 : 10.0, 0.0, 10000.0);
            s.hitThreshold = (int)t;
            break;
        }
        case kHitCooldown: adj(s.hitCooldown, big ? 0.5 : 0.1, 0.0, 5.0); break;
        case kMinSpeed: adj(s.minSpeed, sp, 0.05, s.maxSpeed); faster::ApplyLimits(); break;
        case kMaxSpeed: adj(s.maxSpeed, sp, s.minSpeed, 20.0); faster::ApplyLimits(); break;
        case kStartSpeed: adj(s.startSpeed, sp, 0.05, 20.0); break;
        case kShowSpeed: s.showSpeed = !s.showSpeed; break;
        case kCorner: s.corner = (s.corner + dir + 4) % 4; break;
        case kSpeedFile: s.writeSpeedFile = !s.writeSpeedFile; faster::ApplyLimits(); break;
        default: return;
    }
}

void CloseMenu() {
    g_menuOpen = false;
    g_unblockPending = true;
    if (settings::Save()) Say("Settings saved");
    else Say("Couldn't save dmc1_faster.ini (see dmc1_faster.log)", 5000);
}

void MenuKeys(bool focused) {
    const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    if (Pressed(VK_ESCAPE, focused)) { CloseMenu(); return; }
    if (Pressed(VK_UP, focused)) g_row = (g_row + kRowCount - 1) % kRowCount;
    if (Pressed(VK_DOWN, focused)) g_row = (g_row + 1) % kRowCount;
    if (Pressed(VK_LEFT, focused)) Adjust(g_row, -1, shift);
    if (Pressed(VK_RIGHT, focused)) Adjust(g_row, +1, shift);
    if (Pressed(VK_RETURN, focused)) {
        if (g_row == kResetNow) { faster::Reset(); Say("Speed reset"); }
        else Adjust(g_row, +1, false);
    }
}

// ---- Drawing -------------------------------------------------------------------------------

ImVec2 CornerPos(int corner, ImVec2& pivot) {
    const ImVec2 d = ImGui::GetIO().DisplaySize;
    const float m = S(24.0f);
    const bool right = corner == 1 || corner == 3, bottom = corner >= 2;
    pivot = ImVec2(right ? 1.0f : 0.0f, bottom ? 1.0f : 0.0f);
    return ImVec2(right ? d.x - m : m, bottom ? d.y - m : m);
}

constexpr ImGuiWindowFlags kPanel = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                    ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                    ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

void DrawSpeed() {
    ImVec2 pivot;
    const ImVec2 pos = CornerPos(g_settings.corner, pivot);
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always, pivot);
    ImGui::SetNextWindowBgAlpha(0.45f);
    ImGui::Begin("##speed", nullptr, kPanel);

    ImGui::TextDisabled("SPEED");
    if (g_bigFont) ImGui::PushFont(g_bigFont);
    ImGui::Text("%.2fx", faster::Speed());
    if (g_bigFont) ImGui::PopFont();

    const faster::Change c = faster::LastChange();
    const uint64_t now = speed::RealMs();
    if (c.atMs && now - c.atMs < kChangeShowMs && c.amount != 0.0) {
        const float fade = 1.0f - (float)(now - c.atMs) / kChangeShowMs;
        const ImVec4 col = c.amount > 0 ? ImVec4(0.45f, 1.0f, 0.5f, fade) : ImVec4(1.0f, 0.4f, 0.35f, fade);
        ImGui::SameLine();
        ImGui::TextColored(col, "%+.2f", c.amount);
    }
    ImGui::End();
}

void DrawMenu() {
    const ImVec2 d = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(d.x * 0.5f, d.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowBgAlpha(0.88f);
    ImGui::Begin("##menu", nullptr, kPanel);

    ImGui::Text("DMC1 But It Gets Faster  v%s", kVersion);
    ImGui::TextDisabled("Current speed %.2fx", faster::Speed());
    if (!faster::AddressesFound())
        ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.3f, 1.0f), "Waiting for the game (rooms and HP not found yet)");
    ImGui::Separator();

    if (ImGui::BeginTable("rows", 2, ImGuiTableFlags_SizingFixedFit)) {
        for (int r = 0; r < kRowCount; ++r) {
            ImGui::TableNextRow();
            const bool sel = r == g_row;
            const ImVec4 col = sel ? ImVec4(1.0f, 0.85f, 0.35f, 1.0f) : ImGui::GetStyle().Colors[ImGuiCol_Text];
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(col, "%s %s", sel ? ">" : " ", RowLabel(r).c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::Dummy(ImVec2(S(24.0f), 0));
            ImGui::SameLine();
            ImGui::TextColored(col, sel && r != kResetNow ? "<  %s  >" : "   %s", RowValue(r).c_str());
        }
        ImGui::EndTable();
    }
    ImGui::Separator();
    ImGui::TextDisabled("Up / Down choose   Left / Right change (Shift: bigger steps)");
    ImGui::TextDisabled("%s or Esc: close and save   %s: reset speed   %s: mod on / off",
                        KeyName(g_settings.menuKey).c_str(), KeyName(g_settings.resetKey).c_str(),
                        KeyName(g_settings.toggleKey).c_str());
    ImGui::End();
}

void DrawMessage() {
    if (g_message.empty() || speed::RealMs() >= g_messageUntil) return;
    const ImVec2 d = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(d.x * 0.5f, S(40.0f)), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.6f);
    ImGui::Begin("##message", nullptr, kPanel);
    ImGui::TextUnformatted(g_message.c_str());
    ImGui::End();
}

}  // namespace

bool overlay::SetDisplayHeight(unsigned height) {
    float target = g_settings.uiScale > 0.0f ? g_settings.uiScale : (height ? height / 1080.0f : 1.0f);
    if (target < 0.5f) target = 0.5f;
    if (target > 3.0f) target = 3.0f;
    if (std::fabs(target - g_uiScale) < 0.02f && g_uiFont) return false;
    g_uiScale = target;
    dlog::Write("UI scale %.2f (window height %u)", target, height);
    return true;
}

void overlay::LoadFonts() {
    ImGuiIO& io = ImGui::GetIO();
    std::string path = Narrow(settings::Folder()) + "fonts\\EBGaramond-Regular.ttf";
    if (!FileExists(path)) path = "C:\\Windows\\Fonts\\segoeui.ttf";
    g_uiFont = FileExists(path) ? io.Fonts->AddFontFromFileTTF(path.c_str(), S(22.0f)) : nullptr;
    g_bigFont = g_uiFont ? io.Fonts->AddFontFromFileTTF(path.c_str(), S(48.0f)) : nullptr;
    if (!g_uiFont) {
        dlog::Write("No font file found; using the built-in font");
        io.Fonts->AddFontDefault();
        io.FontGlobalScale = g_uiScale * 1.4f;
    } else {
        io.FontGlobalScale = 1.0f;
        dlog::Write("Font: %s", path.c_str());
    }
}

void overlay::ApplyStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();
    ImGui::StyleColorsDark(&style);
    style.WindowRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.WindowPadding = ImVec2(14.0f, 10.0f);
    style.ScaleAllSizes(g_uiScale);
}

void overlay::HandleKeys(bool focused) {
    const Settings& s = g_settings;
    if (g_unblockPending && !(GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
        g_unblockPending = false;
        if (!g_menuOpen) input_block::SetBlocked(false);
    }
    if (Pressed(s.toggleKey, focused)) {
        faster::SetOn(!faster::On());
        if (!faster::On() && g_menuOpen) CloseMenu();
        Say(faster::On() ? "Gets Faster: on" : "Gets Faster: off (normal speed)");
    }
    if (!faster::On()) return;
    if (Pressed(s.menuKey, focused)) {
        if (g_menuOpen) CloseMenu();
        else { g_menuOpen = true; input_block::SetBlocked(true); }
    } else if (g_menuOpen) {
        MenuKeys(focused);
    }
    if (Pressed(s.resetKey, focused)) {
        faster::Reset();
        Say("Speed reset");
    }
}

void overlay::Draw() {
    if (g_uiFont) ImGui::PushFont(g_uiFont);
    if (faster::On() && g_settings.showSpeed) DrawSpeed();
    if (g_menuOpen) DrawMenu();
    DrawMessage();
    if (g_uiFont) ImGui::PopFont();
}

bool overlay::WantsDraw() {
    return (faster::On() && (g_settings.showSpeed || g_menuOpen)) ||
           (!g_message.empty() && speed::RealMs() < g_messageUntil);
}
