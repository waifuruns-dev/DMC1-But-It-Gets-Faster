#include "game_addrs.h"
#include "log.h"

#include <windows.h>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

GameAddrs g_addrs;

namespace {

// Pattern tokens: hex byte, "??" any byte, "D" a 4-byte relative field to capture (rip-relative
// data or a call target: target = field address + 4 + value), "[" ... "]" an optional group.
struct Tok { enum Kind { Byte, Any, Cap, OptBegin, OptEnd } kind; uint8_t value = 0; int match = -1; };

std::vector<Tok> Compile(const char* pattern) {
    std::vector<Tok> out;
    std::vector<int> stack;
    const char* p = pattern;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        const char* start = p;
        while (*p && *p != ' ') ++p;
        const std::string tok(start, p);
        if (tok == "[") { stack.push_back((int)out.size()); out.push_back({Tok::OptBegin}); }
        else if (tok == "]") {
            const int open = stack.back();
            stack.pop_back();
            out[open].match = (int)out.size();
            out.push_back({Tok::OptEnd});
        }
        else if (tok == "??") out.push_back({Tok::Any});
        else if (tok == "D") out.push_back({Tok::Cap});
        else out.push_back({Tok::Byte, (uint8_t)strtoul(tok.c_str(), nullptr, 16)});
    }
    return out;
}

bool MatchAt(const uint8_t* data, size_t size, size_t pos, const std::vector<Tok>& t, size_t ti,
             std::vector<size_t>& caps) {
    while (ti < t.size()) {
        const Tok& k = t[ti];
        switch (k.kind) {
            case Tok::Byte:
                if (pos >= size || data[pos] != k.value) return false;
                ++pos; ++ti; break;
            case Tok::Any:
                if (pos >= size) return false;
                ++pos; ++ti; break;
            case Tok::Cap:
                if (pos + 4 > size) return false;
                caps.push_back(pos);
                pos += 4; ++ti; break;
            case Tok::OptBegin: {
                const size_t mark = caps.size();
                if (MatchAt(data, size, pos, t, ti + 1, caps)) return true;
                caps.resize(mark);
                ti = k.match + 1;
                break;
            }
            case Tok::OptEnd: ++ti; break;
        }
    }
    return true;
}

struct Text { const uint8_t* data = nullptr; size_t size = 0; uintptr_t rva = 0; };

Text CodeSection() {
    Text t;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec) {
        if (memcmp(sec->Name, ".text", 5) == 0) {
            t.data = reinterpret_cast<const uint8_t*>(base + sec->VirtualAddress);
            t.size = sec->Misc.VirtualSize;
            t.rva = sec->VirtualAddress;
        }
    }
    return t;
}

// The pattern must occur exactly once. Returns its captures' targets as offsets from the exe base.
bool Find(const Text& text, const char* name, const char* pattern, std::vector<uintptr_t>& targets,
          bool logMisses) {
    const std::vector<Tok> toks = Compile(pattern);
    const uint8_t first = toks[0].value;
    int hits = 0;
    std::vector<size_t> caps, found;
    for (size_t pos = 0; pos < text.size; ++pos) {
        if (text.data[pos] != first) continue;
        caps.clear();
        if (MatchAt(text.data, text.size, pos, toks, 0, caps) && ++hits == 1) found = caps;
    }
    if (hits != 1) {
        if (logMisses) dlog::Write("[Addrs] %s: pattern matched %d times (needs exactly 1)", name, hits);
        return false;
    }
    targets.clear();
    for (size_t c : found) {
        int32_t rel;
        memcpy(&rel, text.data + c, 4);
        targets.push_back(text.rva + c + 4 + rel);
    }
    return true;
}

}  // namespace

bool game_addrs::Resolve(bool logMisses) {
    const Text text = CodeSection();
    if (!text.data) { dlog::Write("[Addrs] no .text section in dmc1.exe?"); return false; }
    GameAddrs found;
    std::vector<uintptr_t> t;

    // mov rdx,[session] ; mov rcx,[stage] ; (mov rbx,rdx) ; cmp byte [rdx+1E65],1
    if (Find(text, "stage", "48 8B 15 D 48 8B 0D D [ 48 8B DA ] 80 BA 65 1E 00 00 01", t, logMisses))
        found.stage = t[1];
    // Re-equip after a load: player pointer, then form / gun / melee compared and switched in turn.
    if (Find(text, "player",
             "48 8B 05 D 0F B6 0D ?? ?? ?? ?? 38 88 4C 1C 00 00 74 ?? [ 0F B6 C9 ] E8 D "
             "48 8B 05 ?? ?? ?? ?? 0F B6 0D ?? ?? ?? ?? 38 88 48 1C 00 00 74 ?? [ 0F B6 C9 ] E8 D "
             "48 8B 05 ?? ?? ?? ?? 0F B6 0D ?? ?? ?? ?? 38 88 CC 1B 00 00 74 ?? [ 0F B6 C9 ] 33 D2 E8 D",
             t, logMisses))
        found.actor = t[0];

    if (!found.stage || !found.actor) return false;
    g_addrs = found;
    dlog::Write("[Addrs] stage +%llX, player +%llX", (unsigned long long)found.stage,
                (unsigned long long)found.actor);
    return true;
}
