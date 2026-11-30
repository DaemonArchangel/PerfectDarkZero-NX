// Original PDZ diagnostic; compiles the pinned reference SDK memory module only.
#include <switch.h>
#include <cstdio>
#include <cstdarg>
#include <cstdint>
#include "guest_memory_switch.h"

namespace {
FILE* file;
void log(const char* fmt, ...) {
    va_list a, b;
    va_start(a, fmt); va_copy(b, a);
    std::vprintf(fmt, a);
    if (file) { std::vfprintf(file, fmt, b); std::fflush(file); }
    va_end(b); va_end(a);
}
bool check(const char* name, bool value) {
    log("%s: %s (last rc=%08x)\n", name, value ? "PASS" : "FAIL", unsigned(RexGmLastResult()));
    return value;
}
bool permission(const void* ptr, u32 required) {
    MemoryInfo info{}; u32 page{};
    Result rc = svcQueryMemory(&info, &page, reinterpret_cast<uintptr_t>(ptr));
    log("query %p rc=%08x perm=%u type=%u\n", ptr, unsigned(rc), unsigned(info.perm), unsigned(info.type));
    return R_SUCCEEDED(rc) && (info.perm & required) == required;
}
bool scenario(size_t size) {
    log("\n--- %zu byte backing ---\n", size);
    auto* base = RexGmInit(0x120000000ULL);
    if (!check("RESERVE", base != nullptr)) return false;
    struct Shutdown { ~Shutdown() { RexGmShutdown(); } } cleanup;
    constexpr size_t physical = 0x100400000ULL;
    // Synthetic aligned views of the same backing, not full Xbox 360 heap layout.
    constexpr size_t views[] = {0x7f400000, 0xa0400000, 0xc0400000, 0xe0400000, physical};
    bool registered = true;
    for (size_t off : views) registered &= RexGmAddView(base + off, physical, size);
    if (!check("VIEWS", registered)) return false;
    if (!check("EMPTY", RexGmCommittedBytes() == 0 && RexGmMappedBytes() == 0)) return false;
    if (!check("COMMIT", RexGmCommit(physical, size, REX_GM_WRITE))) return false;
    if (!check("LAZY_COMMIT", RexGmCommittedBytes() == size && RexGmMappedBytes() == 0)) return false;
    auto* shadow = static_cast<volatile uint8_t*>(RexGmShadowFor(reinterpret_cast<uintptr_t>(base + views[0])));
    if (!check("SHADOW", shadow != nullptr)) return false;
    shadow[0] = 0x35; shadow[size - 1] = 0x79;
    size_t mapped = 0;
    for (size_t off : views) {
        auto* ptr = base + off;
        if (!check("EXPLICIT_FAULT_IN", RexGmFaultIn(reinterpret_cast<uintptr_t>(ptr)))) return false;
        mapped += size;
        if (!check("MAP_ACCOUNTING", RexGmMappedBytes() == mapped)) return false;
        if (!permission(ptr, Perm_Rw) || !permission(ptr + size - 1, Perm_Rw)) return false;
        auto* v = static_cast<volatile uint8_t*>(ptr);
        if (!check("MIRROR_CONTENT", v[0] == 0x35 && v[size - 1] == 0x79)) return false;
    }
    auto* writer = static_cast<volatile uint8_t*>(base + views[2]);
    writer[0] = 0xa5;
    bool coherent = shadow[0] == 0xa5;
    for (size_t off : views) coherent &= static_cast<volatile uint8_t*>(base + off)[0] == 0xa5;
    if (!check("MIRROR_WRITE_COHERENCE", coherent)) return false;

    auto* guarded = base + views[1];
    if (!check("GUARD_NONE", RexGmProtect(guarded, 0x1000, REX_GM_NONE, nullptr))) return false;
    RexGmAccess access = REX_GM_WRITE; size_t range = 0x1000;
    if (!check("LOGICAL_NONE", RexGmQueryProtect(guarded, &range, &access) && access == REX_GM_NONE)) return false;
    MemoryInfo info{}; u32 page{};
    Result rc = svcQueryMemory(&info, &page, reinterpret_cast<uintptr_t>(guarded));
    if (!check("GUARD_NO_ACCESS", R_SUCCEEDED(rc) && info.perm == Perm_None)) return false;
    // Never access the guard; automatic exception recovery is a future test.
    if (!check("GUARD_RESTORE", RexGmProtect(guarded, 0x1000, REX_GM_WRITE, nullptr))) return false;
    if (!permission(guarded, Perm_Rw)) return false;
    if (!check("RESTORED_CONTENT", static_cast<volatile uint8_t*>(guarded)[0] == 0xa5)) return false;

    // Record candidate policy separately: this fork deliberately downgrades READ to WRITE.
    const bool read_request = RexGmProtect(guarded, 0x1000, REX_GM_READ, nullptr);
    range = 0x1000; access = REX_GM_NONE;
    const bool read_query = RexGmQueryProtect(guarded, &range, &access);
    log("READ_POLICY request=%d query=%d logical=%u\n", int(read_request), int(read_query), unsigned(access));
    if (!read_request || !read_query) log("READ_WATCH_NOT_ESTABLISHED\n");
    else if (access == REX_GM_WRITE) log("READ_WATCH_DOWNGRADED_TO_RW\n");
    else log("READ_WATCH_REQUIRES_EXCEPTION_TEST\n");
    if (!check("RESET_RW", RexGmProtect(guarded, 0x1000, REX_GM_WRITE, nullptr))) return false;
    if (!check("DECOMMIT", RexGmDecommit(physical, size))) return false;
    return check("EMPTY_AFTER_DECOMMIT", RexGmCommittedBytes() == 0 && RexGmMappedBytes() == 0);
}
}
int main() {
    consoleInit(nullptr);
    file = std::fopen("sdmc:/switch/pdz-nx-memory.log", "w");
    log("PerfectDarkZero-NX M1a | reference guest memory only\ncompiler=%s applet=%d own_process=%08x\n", __VERSION__, int(appletGetAppletType()), unsigned(envGetOwnProcessHandle()));
    log("Reference nx-mod/rexglue-sdk-nx 678f3ff20ef4229b2653410da7e8328973b2f081\n");
    const bool small = scenario(0x1000);
    const bool large = scenario(0x200000);
    const bool pass = small && large && file != nullptr;
    log("M1A_MAPPING_RESULT: %s\nNo automatic exception handler, GPU, or game linked.\nPress + to exit.\n", pass ? "PASS" : "FAIL");
    if (file) { std::fclose(file); file = nullptr; }
    PadState pad{};
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(nullptr);
    }
    consoleExit(nullptr);
    return pass ? 0 : 1;
}
