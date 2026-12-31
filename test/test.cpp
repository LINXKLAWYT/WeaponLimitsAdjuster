#define TEST_IMAGE
#include "../src/WeaponLimitsAdjuster.cpp"
#include "image.h"
static uint8_t info[1024][32], files[3][0xEC8];
static void* filePointers[3] = {files[0], files[1], files[2]};
int main(int, char** a) {
    Prepare();
    uint8_t* g = LoadImageCopy(a[1], strtoull(a[2], nullptr, 16));
    g_files = 512; g_components = 1024;
    Check(TryPatch(true) && Read<uint32_t>(g + 0x1082888 + 3) == (uint32_t)(0x28DE850 - 0x108288F), "with the weapons loaded, it does not touch the list");
    ShowLog();
    LoadImageCopy(a[1], strtoull(a[2], nullptr, 16));
    memset(g + 0x28DE850, 0, 470 * 8 + 4);                 // as it is at startup
    const uint32_t after = Read<uint32_t>(g + 0x28DF704);
    Check(RaiseFiles(CodeRanges(), true) && RaiseComponents(CodeRanges(), true), "patched");
    Check(Read<uint32_t>(g + 0x103162D) == 512, "files");
    Check(g[0x1063884] == 0xB8 && Read<uint32_t>(g + 0x1063885) == 1024 && g[0x1063889] == 0x4C, "pool size");
    // 1020 components in 3 files, in random order, loaded by the real function of the game
    uint32_t seed = 1;
    for (int i = 0; i < 1020; ++i) {
        seed = seed * 1664525 + 1013904223;
        const uint32_t hash = seed | 1;
        memcpy(info[i] + 16, &hash, 4);
        void* p = info[i];
        memcpy(files[i / 340] + 16 + i % 340 * 8, &p, 8);
    }
    const int each = 340; const uint16_t n = 3; void* list = filePointers;
    for (auto& f : files) memcpy(f + 0xEC0, &each, 4);
    memcpy(g + 0x28DF708, &list, 8);
    memcpy(g + 0x28DF710, &n, 2);
    Fn<void (*)()>(0x1082874)();
    Check(Read<uint32_t>(g + 0x28DF700) == 1020 && Read<uint32_t>(g + 0x28DF704) == after, "all loaded, nothing overwritten");
    uint8_t* fresh = RipTarget(g + 0x1082888 + 3);
    bool sorted = true, untouched = true;
    for (int i = 1; i < 1020; ++i) sorted = sorted && Read<uint32_t>(Read<uint8_t*>(fresh + i * 8 - 8) + 16) <= Read<uint32_t>(Read<uint8_t*>(fresh + i * 8) + 16);
    for (int i = 0; i < 470; ++i) untouched = untouched && !Read<uint64_t>(g + 0x28DE850 + i * 8);
    Check(sorted, "sorted by the game"); Check(untouched, "the old list is not used");
    // The search of the game, returning right after it: mov rax,rsi / restore registers / ret
    const uint8_t end[] = {0x48,0x8B,0xC6, 0x48,0x8B,0x5C,0x24,0x60, 0x48,0x8B,0x6C,0x24,0x68, 0x48,0x8B,0x74,0x24,0x70, 0x48,0x83,0xC4,0x40, 0x41,0x5F,0x41,0x5E,0x5F,0xC3};
    memcpy(g + 0x1034E62, end, sizeof end);
    auto find = Fn<uint8_t* (*)(void*, uint32_t)>(0x1034E00);
    int found = 0;
    for (int i = 0; i < 1020; ++i) found += find(nullptr, Read<uint32_t>(info[i] + 16)) == info[i];
    Check(found == 1020 && !find(nullptr, 2), "the game finds every component");
    Check(!RaiseComponents(CodeRanges(), false), "it cannot be applied twice");
    ShowLog();
    return Finish();
}
