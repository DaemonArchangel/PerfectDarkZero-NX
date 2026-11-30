// Original asset-free Horizon diagnostic. No ReXGlue or retail code linked.
#include <switch.h>
#include <arm_neon.h>
#include <atomic>
#include <bit>
#include <cinttypes>
#include <cstdio>
#include <cstdarg>
#include <exception>
#include <thread>

#if !defined(__aarch64__) || !defined(__SWITCH__)
#error AArch64 Horizon required
#endif
static_assert(sizeof(void*) == 8);
static_assert(std::endian::native == std::endian::little);
static_assert(std::byteswap(uint32_t{0x12345678}) == 0x78563412);

namespace {
FILE* log_file = nullptr;
thread_local int tls = 17;
void log(const char* fmt, ...) {
    va_list args, copy;
    va_start(args, fmt);
    va_copy(copy, args);
    std::vprintf(fmt, args);
    if (log_file) {
        std::vfprintf(log_file, fmt, copy);
        std::fflush(log_file);
    }
    va_end(copy);
    va_end(args);
}
void info(InfoType type, const char* name) {
    u64 value = 0;
    const Result rc = svcGetInfo(&value, type, CUR_PROCESS_HANDLE, 0);
    log("%s: rc=%08x value=0x%016" PRIx64 "\n", name, unsigned(rc), uint64_t(value));
}
bool cpu_test() {
    tls = 29;
    std::atomic<bool> worker_ok{false};
    try {
        std::jthread worker([&] {
            worker_ok.store(tls == 17, std::memory_order_release);
            tls = 42;
        });
    } catch (const std::exception& e) {
        log("thread exception: %s\n", e.what());
        return false;
    }
    // Exercise NEON with runtime input and verify byte ordering.
    volatile uint32_t input = 0x12345678u;
    const uint32x4_t v = vdupq_n_u32(input);
    const auto swapped = vreinterpretq_u32_u8(vrev32q_u8(vreinterpretq_u8_u32(v)));
    const bool neon = vgetq_lane_u32(swapped, 0) == 0x78563412u;
    const bool threads = worker_ok.load(std::memory_order_acquire) && tls == 29;
    log("TLS/jthread/atomic: %s\nNEON/endian: %s\n", threads ? "PASS" : "FAIL", neon ? "PASS" : "FAIL");
    return threads && neon;
}
bool guest_test() {
    constexpr size_t span = 0x120000000ULL; // 4.5 GiB virtual, NOT physical RAM.
    constexpr size_t page_size = 0x1000;
    constexpr uintptr_t offsets[] = {0x7f001000, 0xa0001000, 0xc0001000, 0xe0000000, 0x100001000};
    if (!envIsSyscallHinted(0x50)) {
        log("ALIAS_BLOCKED: loader does not hint CreateSharedMemory\n");
        return false;
    }
    virtmemLock();
    void* base = virtmemFindAslr(span, page_size);
    auto* reservation = base ? virtmemAddReservation(base, span) : nullptr;
    virtmemUnlock();
    log("guest virtual arena: %p\n", base);
    if (!reservation) return false;
    Handle handle = INVALID_HANDLE;
    const Result created = svcCreateSharedMemory(&handle, page_size, Perm_Rw, Perm_Rw);
    log("CreateSharedMemory: %08x\n", unsigned(created));
    size_t mapped = 0;
    bool ok = R_SUCCEEDED(created);
    const uintptr_t start = reinterpret_cast<uintptr_t>(base);
    if (ok) {
        for (uintptr_t offset : offsets) {
            Result rc = svcMapSharedMemory(handle, reinterpret_cast<void*>(start + offset), page_size, Perm_Rw);
            log("map 0x%" PRIxPTR ": %08x\n", offset, unsigned(rc));
            if (R_FAILED(rc)) { ok = false; break; }
            ++mapped;
        }
    }
    if (ok) {
        for (size_t i = 0; i < mapped; ++i) {
            const uint32_t expected = 0xaabb0000u + uint32_t(i);
            *reinterpret_cast<volatile uint32_t*>(start + offsets[i]) = expected;
            for (size_t j = 0; j < mapped; ++j)
                ok &= *reinterpret_cast<volatile uint32_t*>(start + offsets[j]) == expected;
        }
        // Inspect permissions without deliberately causing a CPU fault.
        auto* first = reinterpret_cast<void*>(start + offsets[0]);
        const Result protect = svcSetMemoryPermission(first, page_size, Perm_R);
        MemoryInfo mem{}; u32 page_info = 0;
        const Result queried = svcQueryMemory(&mem, &page_info, start + offsets[0]);
        log("reprotect read-only: rc=%08x query=%08x perm=%u type=%u\n",
            unsigned(protect), unsigned(queried), unsigned(mem.perm), unsigned(mem.type));
        if (R_SUCCEEDED(protect)) {
            const Result restore = svcSetMemoryPermission(first, page_size, Perm_Rw);
            log("restore RW: %08x\n", unsigned(restore));
            ok &= R_SUCCEEDED(restore);
        } else {
            log("REPROTECTION_NOT_ESTABLISHED (separate from alias coherence)\n");
        }
    }
    bool cleanup = true;
    while (mapped) {
        --mapped;
        const Result rc = svcUnmapSharedMemory(handle, reinterpret_cast<void*>(start + offsets[mapped]), page_size);
        log("unmap: %08x\n", unsigned(rc));
        cleanup &= R_SUCCEEDED(rc);
    }
    if (R_SUCCEEDED(created)) cleanup &= R_SUCCEEDED(svcCloseHandle(handle));
    virtmemLock();
    virtmemRemoveReservation(reservation);
    virtmemUnlock();
    log("alias coherence: %s; cleanup: %s\n", ok ? "PASS" : "FAIL", cleanup ? "PASS" : "FAIL");
    return ok && cleanup;
}
}
int main() {
    consoleInit(nullptr);
    log_file = std::fopen("sdmc:/switch/pdz-nx-probe.log", "w");
    const bool logging = log_file != nullptr;
    log("PerfectDarkZero-NX M0 | asset-free probe\ncompiler: %s\napplet type: %d\nSD log: %s\n", __VERSION__, int(appletGetAppletType()), logging ? "OPEN" : "FAILED");
    info(InfoType_TotalMemorySize, "total memory");
    info(InfoType_UsedMemorySize, "used memory");
    info(InfoType_AslrRegionAddress, "ASLR base");
    info(InfoType_AslrRegionSize, "ASLR size");
    const bool cpu = cpu_test();
    const bool guest = guest_test();
    const bool pass = cpu && guest && logging;
    log("M0_RESULT: %s\nNot tested: GPU, fault recovery, game, full guest memory.\nPress + to exit.\n", pass ? "PASS" : "FAIL");
    if (log_file) { std::fclose(log_file); log_file = nullptr; }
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
