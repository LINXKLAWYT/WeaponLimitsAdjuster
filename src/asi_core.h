// Shared plumbing for the patches: log, settings, safe pattern search, reference
// search, all-or-nothing writes and retry while the game is still encrypted.
//
// The mod defines:
//   const char* kName;                 title written in the log
//   const wchar_t *kIni, *kLogFile;    files next to the .asi
//   void ReadSettings();
//   bool TryPatch(bool lastTry);       false = game code not ready yet, try again
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

extern const char* const kName;
extern const wchar_t* const kIni;
extern const wchar_t* const kLogFile;
void ReadSettings();
bool TryPatch(bool lastTry);

namespace core {

constexpr LONG kMaxRetries = 16;
inline HMODULE g_self;
inline wchar_t g_logPath[MAX_PATH];

// ---------------------------------------------------------------- log and ini

__attribute__((format(printf, 1, 2))) inline void Log(const char* fmt, ...) {
    char line[512];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(line, sizeof(line) - 2, fmt, args);
    va_end(args);
    if (n < 0) return;
    if (n > (int)sizeof(line) - 3) n = sizeof(line) - 3;
    line[n++] = '\r';
    line[n++] = '\n';
    HANDLE f = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(f, line, (DWORD)n, &written, nullptr);
    CloseHandle(f);
}

inline bool SiblingPath(wchar_t (&out)[MAX_PATH], const wchar_t* name) {
    DWORD len = GetModuleFileNameW(g_self, out, MAX_PATH);
    if (!len || len >= MAX_PATH) return false;
    wchar_t* slash = wcsrchr(out, L'\\');
    if (!slash || (size_t)(slash + 1 - out) + wcslen(name) >= MAX_PATH) return false;
    wcscpy(slash + 1, name);
    return true;
}

// Reads a number and keeps it inside [lo, hi]. Missing or invalid = default.
inline uint32_t Setting(const wchar_t* section, const wchar_t* key, int def, int lo, int hi) {
    wchar_t ini[MAX_PATH];
    int v = SiblingPath(ini, kIni) ? (int)GetPrivateProfileIntW(section, key, 0, ini) : 0;
    int used = v <= 0 ? def : v < lo ? lo : v > hi ? hi : v;
    if (v <= 0) Log("%ls: no valid value in the .ini, using %d", key, used);
    else if (v != used) Log("%ls: %d is outside %d-%d, using %d", key, v, lo, hi, used);
    else Log("%ls: %d", key, used);
    return (uint32_t)used;
}

inline void LogGameVersion() {
    HMODULE exe = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(exe, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(16) /* RT_VERSION */);
    HGLOBAL data = res ? LoadResource(exe, res) : nullptr;
    auto* p = data ? (const uint8_t*)LockResource(data) : nullptr;
    DWORD size = res ? SizeofResource(exe, res) : 0;
    for (DWORD i = 0; p && i + 16 <= size; i += 4) {
        uint32_t v[4];
        memcpy(v, p + i, 16);
        if (v[0] == 0xFEEF04BD) {
            Log("Game version: %u.%u.%u.%u", v[2] >> 16, v[2] & 0xFFFF, v[3] >> 16, v[3] & 0xFFFF);
            return;
        }
    }
    Log("Game version: unknown");
}

// ---------------------------------------------------------------- game image

#ifdef TEST_IMAGE
inline uint8_t* g_testImage;             // a copy of the game's memory, see test/
inline uint8_t* Base() { return g_testImage; }
#else
inline uint8_t* Base() { return (uint8_t*)GetModuleHandleW(nullptr); }
#endif
inline IMAGE_NT_HEADERS64* Nt() {
    return (IMAGE_NT_HEADERS64*)(Base() + ((IMAGE_DOS_HEADER*)Base())->e_lfanew);
}
inline bool InGame(const void* p, size_t size = 1) {
    auto a = (uintptr_t)p, b = (uintptr_t)Base();
    return a >= b && a + size <= b + Nt()->OptionalHeader.SizeOfImage;
}
template <class T> T Read(const void* p) {
    T v;
    memcpy(&v, p, sizeof(v));
    return v;
}
inline uint8_t* RipTarget(uint8_t* disp) { return disp + 4 + Read<int32_t>(disp); }
inline unsigned long long Rva(const void* p) { return (unsigned long long)((uint8_t*)p - Base()); }

struct Range { uint8_t *begin, *end; };

// Readable stretches of the executable sections.
inline std::vector<Range> CodeRanges() {
    std::vector<Range> out;
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(Nt());
    for (WORD i = 0; i < Nt()->FileHeader.NumberOfSections; ++i, ++s) {
        if (!(s->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t* cur = Base() + s->VirtualAddress;
        uint8_t* end = cur + s->Misc.VirtualSize;
        bool open = false;
        while (cur < end) {
            MEMORY_BASIC_INFORMATION m;
            if (!VirtualQuery(cur, &m, sizeof(m))) break;
            uint8_t* next = (uint8_t*)m.BaseAddress + m.RegionSize;
            if (next > end) next = end;
            const DWORD ok = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                             PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            if (m.State == MEM_COMMIT && (m.Protect & ok) && !(m.Protect & PAGE_GUARD)) {
                if (open) out.back().end = next;
                else out.push_back({cur, next});
                open = true;
            } else {
                open = false;
            }
            cur = next;
        }
    }
    return out;
}

// Finds a pattern ("48 8B ? 05") that must appear exactly once. Returns the
// address plus offset, or nullptr. Two matches mean we cannot know which one is
// right, so that counts as not found.
inline uint8_t* FindOne(const std::vector<Range>& code, const char* text, int offset, bool report) {
    uint8_t value[64];
    bool any[64];
    size_t n = 0;
    auto hex = [](char c) { return (uint8_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10); };
    for (const char* p = text; *p && n < 64;) {
        any[n] = *p == '?';
        value[n] = any[n] ? 0 : (uint8_t)(hex(p[0]) << 4 | hex(p[1]));
        p += any[n] ? 1 : 2;
        if (*p == ' ') ++p;
        ++n;
    }
    uint8_t* found = nullptr;
    int count = 0;
    for (const Range& r : code) {
        uint8_t* cur = r.begin;
        while ((size_t)(r.end - cur) >= n) {
            auto* p = (uint8_t*)memchr(cur, value[0], (size_t)(r.end - cur) - n + 1);
            if (!p) break;
            size_t i = 1;
            while (i < n && (any[i] || p[i] == value[i])) ++i;
            if (i == n) {
                if (!count++) found = p;
            }
            cur = p + 1;
        }
    }
    if (count == 1) return found + offset;
    if (report) Log("Pattern with %d matches (1 expected): %s", count, text);
    return nullptr;
}

// ---------------------------------------------------------------- patching

// Collects every change first and writes them only when all of them are known
// to be valid, so the game is never left half patched.
class Patch {
    struct Item { uint8_t* at; int32_t value; DWORD old; };
    std::vector<Item> items_;
public:
    void Set(uint8_t* at, int32_t value) { items_.push_back({at, value, 0}); }
    bool Commit() {
        size_t n = 0;
        while (n < items_.size() &&
               VirtualProtect(items_[n].at, 4, PAGE_EXECUTE_READWRITE, &items_[n].old)) ++n;
        const bool ok = n == items_.size();
        if (ok) for (const Item& i : items_) memcpy(i.at, &i.value, 4);
        while (n--) {                  // reverse order, to end up with the original protection
            DWORD ignored;
            VirtualProtect(items_[n].at, 4, items_[n].old, &ignored);
        }
        FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
        if (!ok) Log("ERROR: Windows refused to change the game's memory");
        return ok;
    }
};

// Queues the relocation of every reference to [table, table + size) in the
// code, whatever function it is in. Returns how many there are.
//   - lea/mov reg, [rip + disp32]
//   - mov reg, [imagebase + index*8 + disp32]
inline int RelocateTable(const std::vector<Range>& code, uint8_t* table, size_t size,
                         uint8_t* newTable, Patch& patch) {
    int count = 0;
    const int64_t rva = table - Base(), newRva = newTable - Base();
    for (const Range& r : code) {
        for (uint8_t* p = r.begin; r.end - p >= 8; ++p) {
            if ((p[0] & 0xF8) != 0x48) continue;                  // REX.W
            const uint8_t op = p[1], modrm = p[2];
            if (op != 0x8D && op != 0x8B && op != 0x89) continue;
            if ((modrm & 0xC7) == 0x05) {
                const int64_t delta = RipTarget(p + 3) - table;
                if (delta < 0 || delta >= (int64_t)size) continue;
                patch.Set(p + 3, (int32_t)(newTable + delta - (p + 7)));
                ++count;
            } else if ((modrm & 0xC7) == 0x84 && op != 0x8D && (p[3] & 0xC0) == 0xC0) {
                const int64_t delta = Read<int32_t>(p + 4) - rva;
                if (delta < 0 || delta >= (int64_t)size) continue;
                patch.Set(p + 4, (int32_t)(newRva + delta));
                ++count;
            }
        }
    }
    return count;
}

// Zeroed memory close enough to the game for 32-bit offsets.
inline uint8_t* AllocNear(size_t size, DWORD protect = PAGE_READWRITE) {
    const uintptr_t step = 0x10000, reach = 0x60000000;
    const uintptr_t base = (uintptr_t)Base(), top = base + Nt()->OptionalHeader.SizeOfImage;
    MEMORY_BASIC_INFORMATION m;
    for (uintptr_t a = (top + step - 1) & ~(step - 1); a < base + reach;) {
        if (!VirtualQuery((void*)a, &m, sizeof(m))) break;
        const uintptr_t end = (uintptr_t)m.BaseAddress + m.RegionSize;
        if (m.State == MEM_FREE && end - a >= size)
            if (void* p = VirtualAlloc((void*)a, size, MEM_RESERVE | MEM_COMMIT, protect))
                return (uint8_t*)p;
        a = (end + step - 1) & ~(step - 1);
    }
    const uintptr_t low = base > reach ? base - reach : step;
    for (uintptr_t a = (base & ~(step - 1)) - step; a > low; a -= step) {
        if (!VirtualQuery((void*)a, &m, sizeof(m))) break;
        if (m.State == MEM_FREE && (uintptr_t)m.BaseAddress + m.RegionSize - a >= size)
            if (void* p = VirtualAlloc((void*)a, size, MEM_RESERVE | MEM_COMMIT, protect))
                return (uint8_t*)p;
    }
    Log("ERROR: no free memory near the game");
    return nullptr;
}

// A small jump near the game, so that a 32-bit call can reach a function of this mod.
inline uint8_t* JumpTo(void* target) {
    uint8_t* stub = AllocNear(0x1000);
    if (!stub) return nullptr;
    const uint8_t jump[6] = {0xFF, 0x25, 0, 0, 0, 0};      // jmp [rip+0] / address
    memcpy(stub, jump, sizeof(jump));
    memcpy(stub + sizeof(jump), &target, sizeof(target));
    DWORD old;
    return VirtualProtect(stub, 0x1000, PAGE_EXECUTE_READ, &old) ? stub : nullptr;
}

// ---------------------------------------------------------------- retry
// The game decrypts itself at startup. If the .asi is loaded before that, two
// functions called by the C runtime right afterwards are hooked to try again.

using TimeFn = void(WINAPI*)(LPFILETIME);
using StartupFn = void(WINAPI*)(LPSTARTUPINFOW);
struct Hook { const char* function; void* replacement; void** slot; void* original; };
void WINAPI HookTime(LPFILETIME t);
void WINAPI HookStartup(LPSTARTUPINFOW s);
inline Hook g_hooks[] = {
    {"GetSystemTimeAsFileTime", (void*)HookTime, nullptr, nullptr},
    {"GetStartupInfoW", (void*)HookStartup, nullptr, nullptr},
};
inline volatile LONG g_busy, g_done, g_retries;

inline bool WriteSlot(void** slot, void* expected, void* value) {
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    const bool ok = InterlockedCompareExchangePointer(slot, value, expected) == expected;
    VirtualProtect(slot, sizeof(void*), old, &old);
    return ok;
}
inline void RemoveHooks() {
    for (Hook& h : g_hooks)
        if (h.slot) WriteSlot(h.slot, h.replacement, h.original);
}
inline int InstallHooks() {
    uint8_t* base = Base();
    const auto& dir = Nt()->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return 0;
    int installed = 0;
    for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); d->Name; ++d) {
        if (!d->OriginalFirstThunk) continue;
        auto* names = (IMAGE_THUNK_DATA64*)(base + d->OriginalFirstThunk);
        auto* slots = (void**)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)) continue;
            auto* import = (IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            for (Hook& h : g_hooks) {
                if (h.slot || strcmp((const char*)import->Name, h.function)) continue;
                h.original = *slots;   // must be set before the hook can run
                if (WriteSlot(slots, h.original, h.replacement)) {
                    h.slot = slots;
                    ++installed;
                }
            }
        }
    }
    return installed;
}
inline void Retry() {
    if (g_done || InterlockedExchange(&g_busy, 1)) return;
    if (!g_done) {
        const bool last = InterlockedIncrement(&g_retries) >= kMaxRetries;
        const bool ok = TryPatch(last);
        if (ok || last) {
            if (!ok) Log("ERROR: the code listed above was not found. That patch was not applied.");
            InterlockedExchange(&g_done, 1);
            RemoveHooks();
        }
    }
    InterlockedExchange(&g_busy, 0);
}
inline void WINAPI HookTime(LPFILETIME t) {
    Retry();
    ((TimeFn)g_hooks[0].original)(t);
}
inline void WINAPI HookStartup(LPSTARTUPINFOW s) {
    Retry();
    ((StartupFn)g_hooks[1].original)(s);
}

}  // namespace core

#ifndef TEST_IMAGE
extern "C" BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID terminating) {
    if (reason == DLL_PROCESS_ATTACH) {
        core::g_self = self;
        DisableThreadLibraryCalls(self);
        if (core::SiblingPath(core::g_logPath, kLogFile)) DeleteFileW(core::g_logPath);
        core::Log("%s", kName);
        core::LogGameVersion();
        ReadSettings();
        if (!TryPatch(false)) {
            if (core::InstallHooks()) core::Log("Game code not found yet, trying again during startup...");
            else core::Log("ERROR: some game code was not found. That patch was not applied.");
        }
    } else if (reason == DLL_PROCESS_DETACH && !terminating) {
        core::RemoveHooks();
    }
    return TRUE;
}
#endif
