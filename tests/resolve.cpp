// Usage: resolve.exe <game exe>. Runs the resolver on the exe without starting it.
#include "../src/resolver.hpp"
#include <cstdio>
// The loader skips relocations with DONT_RESOLVE_DLL_REFERENCES, so apply them here.
static void Relocate(uint8_t* m) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(m + reinterpret_cast<IMAGE_DOS_HEADER*>(m)->e_lfanew);
    auto rd = resolver::Section(m, ".rdata"), rl = resolver::Section(m, ".reloc");
    uint64_t pref; { FILE* f = _wfopen(__wargv[1], L"rb"); uint8_t h[4096]; fread(h, 1, 4096, f); fclose(f);
        pref = reinterpret_cast<IMAGE_NT_HEADERS*>(h + reinterpret_cast<IMAGE_DOS_HEADER*>(h)->e_lfanew)->OptionalHeader.ImageBase; }
    int64_t delta = reinterpret_cast<int64_t>(m) - int64_t(pref);
    (void)nt; DWORD old; VirtualProtect(rd.p, rd.n, PAGE_READWRITE, &old);
    for (uint8_t* p = rl.p; p < rl.p + rl.n;) {
        auto* b = reinterpret_cast<IMAGE_BASE_RELOCATION*>(p);
        if (!b->SizeOfBlock) break;
        auto* e = reinterpret_cast<uint16_t*>(b + 1);
        for (size_t i = 0; i < (b->SizeOfBlock - 8) / 2; ++i) {
            uint8_t* a = m + b->VirtualAddress + (e[i] & 0xFFF);
            if ((e[i] >> 12) == 10 && a >= rd.p && a < rd.p + rd.n) {
                auto* v = reinterpret_cast<int64_t*>(a);
                if (uint64_t(*v) - pref < 0x10000000) *v += delta;
            }
        }
        p += b->SizeOfBlock;
    }
}
int wmain(int c, wchar_t** v) {
    if (c < 2) return 2;
    auto* m = reinterpret_cast<uint8_t*>(LoadLibraryExW(v[1], nullptr, DONT_RESOLVE_DLL_REFERENCES));
    if (!m) { printf("load failed %lu\n", GetLastError()); return 2; }
    Relocate(m);
    ue::Globals g; std::string e; DWORD t = GetTickCount();
    bool ok = resolver::Run(m, g, e);
    printf("ok=%d %s tick=%llX slots=%zu objects=%llX names=%llX pe=%d constrain=%llX field=%X %lums\n", ok, e.c_str(), (unsigned long long)((uint8_t*)g.tick - m), g.tickSlots.size(),
        (unsigned long long)((uint8_t*)g.objects - m), (unsigned long long)(g.namePool - m), g.processEventIndex, (unsigned long long)(g.constrainMask ? g.constrainMask - m : 0), g.constrainField, GetTickCount() - t);
    return !ok;
}
