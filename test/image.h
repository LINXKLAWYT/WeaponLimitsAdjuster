// Loads a copy of the memory of GTA5.exe (game build 3889) at the address where it was taken, so
// that its real functions can run without the game. The copy is not included: it belongs to Rockstar.
#pragma once
#include <cstdlib>
static int g_checks, g_failed;
static void Check(bool ok, const char* what) {
    ++g_checks;
    if (!ok) { ++g_failed; printf("FAILED: %s\n", what); }
}
static uint8_t* LoadImageCopy(const char* path, unsigned long long address) {
    FILE* f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    const size_t size = (size_t)ftell(f);
    rewind(f);
    static uint8_t* at;
    if (!at) at = (uint8_t*)VirtualAlloc((void*)address, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!at || fread(at, 1, size, f) != size) { printf("cannot load the copy\n"); exit(2); }
    fclose(f);
    return core::g_testImage = at;
}
template <class F> static F Fn(uintptr_t rva) { return (F)(core::Base() + rva); }
static int Finish() { printf("%d checks, %d failed\n", g_checks, g_failed); return g_failed; }
static void ShowLog() {
    char line[600];
    if (FILE* f = _wfopen(core::g_logPath, L"rb")) { while (fgets(line, sizeof line, f)) printf("  | %s", line); fclose(f); }
    DeleteFileW(core::g_logPath);
}
static void Prepare() { core::SiblingPath(core::g_logPath, L"test.log"); DeleteFileW(core::g_logPath); }
