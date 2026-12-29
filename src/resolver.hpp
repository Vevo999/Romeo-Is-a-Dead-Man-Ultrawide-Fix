// Finds every engine address from code patterns, so a game patch does not need new offsets.
#pragma once
#include "ue.hpp"
#include <map>
#include <algorithm>

namespace resolver {
struct Range { uint8_t* p = nullptr; size_t n = 0; };

inline Range Section(uint8_t* base, const char* name) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s)
        if (!strncmp(reinterpret_cast<char*>(s->Name), name, 8)) return {base + s->VirtualAddress, s->Misc.VirtualSize};
    return {};
}
// Pattern: -1 is a wildcard. The first byte must be fixed.
template <class F> void Scan(Range r, const std::vector<int>& pat, F f) {
    if (r.n < pat.size()) return;
    uint8_t *p = r.p, *end = r.p + r.n - pat.size();
    while (p <= end && (p = static_cast<uint8_t*>(memchr(p, pat[0], end - p + 1)))) {
        size_t i = 1;
        while (i < pat.size() && (pat[i] < 0 || p[i] == pat[i])) ++i;
        if (i == pat.size() && !f(p)) return;
        ++p;
    }
}
inline uint8_t* Rel(uint8_t* disp) { return disp + 4 + *reinterpret_cast<int32_t*>(disp); }

inline bool Run(uint8_t* base, ue::Globals& g, std::string& error) {
    Range text = Section(base, ".text"), rdata = Section(base, ".rdata");
    if (!text.p || !rdata.p) { error = "sections not found"; return false; }

    // GUObjectArray: mov rax,[Objects]; mov rcx,[rax+rcx*8]; lea rax,[rcx+rdx*8]. Most common target wins.
    std::map<uint8_t*, int> votes;
    Scan(text, {0x48,0x8B,0x05,-1,-1,-1,-1,0x48,0x8B,0x0C,0xC8,0x48,0x8D,0x04,0xD1}, [&](uint8_t* p) { ++votes[Rel(p + 3)]; return true; });
    int total = 0; std::pair<uint8_t*, int> best{nullptr, 0};
    for (auto& v : votes) { total += v.second; if (v.second > best.second) best = v; }
    if (best.second < 20 || best.second * 10 < total * 8) { error = "GUObjectArray not found"; return false; }
    g.objects = reinterpret_cast<ue::ObjectArray*>(best.first);

    // FNamePool: je +9; lea rdx,[pool]; jmp +16h; lea rcx,[pool]. Both operands must agree.
    bool conflict = false;
    Scan(text, {0x74,0x09,0x48,0x8D,0x15,-1,-1,-1,-1,0xEB,0x16,0x48,0x8D,0x0D}, [&](uint8_t* p) {
        uint8_t *a = Rel(p + 5), *b = Rel(p + 14);
        if (a == b) { if (g.namePool && g.namePool != a) conflict = true; g.namePool = a; }
        return true;
    });
    if (!g.namePool || conflict) { error = "FNamePool not found"; return false; }

    // UGameEngine::Tick: the virtual function that contains a reference to L"causeevent=".
    uint8_t* str = nullptr;
    Scan(rdata, {'c',0,'a',0,'u',0,'s',0,'e',0,'e',0,'v',0,'e',0,'n',0,'t',0,'=',0,0,0}, [&](uint8_t* p) { str = p; return false; });
    if (!str) { error = "tick anchor string not found"; return false; }
    std::vector<uint8_t*> refs;
    for (int rex : {0x48, 0x4C})
        Scan(text, {rex, 0x8D, -1, -1, -1, -1, -1}, [&](uint8_t* p) {
            if ((p[2] & 0xC7) == 0x05 && Rel(p + 3) == str) refs.push_back(p);
            return true;
        });
    if (refs.size() != 1) { error = "tick anchor reference not unique"; return false; }
    auto** q = reinterpret_cast<uint8_t**>(rdata.p); size_t n = rdata.n / 8;
    uint8_t* tick = nullptr;
    for (size_t i = 0; i < n; ++i) if (q[i] <= refs[0] && q[i] + 0x1000 > refs[0] && q[i] > tick) tick = q[i];
    if (!tick || (tick > text.p && tick[-1] != 0xCC && tick[-1] != 0xC3)) { error = "UGameEngine::Tick not found"; return false; }
    g.tick = tick;
    for (size_t i = 0; i < n; ++i) if (q[i] == tick) g.tickSlots.push_back(reinterpret_cast<void**>(&q[i]));

    // UObject::ProcessEvent: the only early virtual that tests FUNC_Native and FUNC_HasOutParms on FunctionFlags.
    auto inText = [&](uint8_t* p) { return p >= text.p && p < text.p + text.n; };
    auto has = [&](uint8_t* f, size_t len, std::vector<int> pat) {
        bool r = false; len = std::min<size_t>(len, text.p + text.n - f);
        Scan({f, len}, pat, [&](uint8_t*) { r = true; return false; });
        return r;
    };
    auto** slot = reinterpret_cast<uint8_t**>(g.tickSlots[0]);
    for (int tickIndex = 80; tickIndex < 115 && g.processEventIndex < 0; ++tickIndex) {
        auto** vt = slot - tickIndex;
        // The vtable start is the entry that constructors load, so look for a lea to it.
        if (!inText(vt[0]) || (reinterpret_cast<uint8_t*>(vt) - rdata.p) < 8 || inText(vt[-1])) continue;
        for (int i = 60; i < 90; ++i) {
            uint8_t* f = vt[i];
            if (inText(f) && has(f, 0x400, {0xF7,-1,0xB0,0,0,0,0,4,0,0}) && has(f, 0xF00, {0xF7,-1,0xB0,0,0,0,0,0,0x40,0})) {
                if (g.processEventIndex >= 0) { error = "ProcessEvent is ambiguous"; return false; }
                g.processEventIndex = i;
            }
        }
    }
    if (g.processEventIndex < 0) { error = "ProcessEvent not found"; return false; }

    // UCameraComponent::GetCameraView copies bConstrainAspectRatio to the view: "and ecx, 1". Optional.
    int hits = 0;
    Scan(text, {0x89,-1,-1,0x0F,0xB6,-1,-1,-1,0,0,0x33,-1,-1,0x83,-1,0x01}, [&](uint8_t* p) {
        ++hits; g.constrainMask = p + 15; g.constrainField = *reinterpret_cast<uint32_t*>(p + 6); return true;
    });
    if (hits != 1) g.constrainMask = nullptr;
    return true;
}
}  // namespace resolver
