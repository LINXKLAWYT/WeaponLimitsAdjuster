// Weapon limits adjuster 2.0 - GTA V Legacy (x64)
// Rewritten from alexguirre/gtav-WeaponLimitsAdjuster (MIT). See LICENSE.txt.
#include "asi_core.h"
using namespace core;

const char* const kName = "Weapon limits adjuster 2.0";
const wchar_t* const kIni = L"WeaponLimitsAdjuster.ini";
const wchar_t* const kLogFile = L"WeaponLimitsAdjuster.log";

namespace {

constexpr int kReferences = 20;        // instructions that use the component list in build 3889
uint32_t g_files, g_components;

// The two limits are independent: one can be raised even if the other is not found.
bool RaiseFiles(const std::vector<Range>& code, bool report) {
    uint8_t* at = FindOne(code, "BA ? ? ? ? 4C 89 83 88 00 00 00 44 89 83 90 00 00 00 E8", 1, report);
    if (!at) return false;
    const uint32_t vanilla = Read<uint32_t>(at);
    if (vanilla < 64 || vanilla > 4096) {
        Log("weapons.meta files: SKIPPED, unexpected limit (%u)", vanilla);
    } else if (g_files <= vanilla) {
        Log("weapons.meta files: nothing to do, the game already allows %u", vanilla);
    } else {
        Patch patch;
        patch.Set(at, (int32_t)g_files);
        if (patch.Commit()) Log("weapons.meta files: OK, %u -> %u", vanilla, g_files);
    }
    return true;
}

bool RaiseComponents(const std::vector<Range>& code, bool report) {
    // xor ebx,ebx / lea rdi,[list] / mov edx,ebx / mov [count],ebx
    uint8_t* load = FindOne(code, "33 DB 48 8D 3D ? ? ? ? 8B D3 89 1D", 0, report);
    // mov edx,"CWeaponComponentInfo" / mov r8d,default size / call GetSizeOfPool
    uint8_t* pool = load ? FindOne(code, "BA CF 3C E3 BA 41 B8 ? ? ? ? E8", 0, report) : nullptr;
    if (!pool) return false;
    uint8_t *list = RipTarget(load + 5), *count = RipTarget(load + 13);
    const uint32_t vanilla = Read<uint32_t>(pool + 7);
    // The counter is stored right after the list, which confirms where the list ends.
    if (vanilla < 256 || vanilla > 4096 || !InGame(list, vanilla * 8 + 4) || count != list + vanilla * 8) {
        Log("Components: SKIPPED, the code was already changed. Is another weapon limits mod installed?");
        return true;
    }
    if (g_components <= vanilla) {
        Log("Components: nothing to do, the game already allows %u", vanilla);
        return true;
    }
    if (Read<uint32_t>(count)) {
        Log("Components: SKIPPED, the game has already loaded its weapons");
        return true;
    }
    uint8_t* fresh = AllocNear(g_components * 8);
    if (!fresh) return true;
    Patch patch;
    const int refs = RelocateTable(code, list, 1, fresh, patch);
    if (refs < kReferences) {
        Log("Components: SKIPPED, only %d references to the list (%d expected)", refs, kReferences);
        return true;
    }
    // The pool must have the size of the list, whatever gameconfig.xml says:
    // "call GetSizeOfPool" (5 bytes) becomes "mov eax, size" (5 bytes).
    patch.Set(pool + 11, (int32_t)(0xB8 | g_components << 8));
    patch.Set(pool + 12, (int32_t)g_components);
    if (patch.Commit()) Log("Components: OK, %u -> %u (%d references)", vanilla, g_components, refs);
    return true;
}

}  // namespace

void ReadSettings() {
    g_files = Setting(L"WeaponLimitsAdjuster", L"CWeaponInfoBlob", 512, 64, 4096);
    g_components = Setting(L"WeaponLimitsAdjuster", L"CWeaponComponentInfo", 1024, 256, 4096);
}

bool TryPatch(bool lastTry) {
    static bool files, components;
    const std::vector<Range> code = CodeRanges();
    if (!files) files = RaiseFiles(code, lastTry);
    if (!components) components = RaiseComponents(code, lastTry);
    return files && components;
}
