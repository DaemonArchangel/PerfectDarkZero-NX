# PerfectDarkZero-NX development log

## 2026-11-29 — M0 feasibility

Target: Nintendo Switch (Horizon OS / Atmosphere), primary hardware OLED; full application memory via title takeover. Stock clocks are mandatory for the eventual playable baseline. Initial goal: stable original 30 FPS; no promise of performance, no Linux prerequisite.

### Frozen inputs

- Game upstream: nikolaygorb/PerfectDarkZeroRecomp at b1982fb8821139f266c1cdf56016d7850b294336 (v2.2).
- SDK gitlink: nikolaygorb/rexglue-sdk at 0e59f9332a59b0fcfb72446db8d56518c349c2fe; nominal v0.10.0.
- PAL retail XEX: Title ID 4D5307D3, CRC 375EC9BB, module hash AA1EA03FEC9A549C, Media ID 750FF1D9 (upstream README). User supplies legally dumped assets locally. Never commit or upload proprietary game input or generated game translations to CI.
- Desktop CMake and gitlink remain unchanged during M0.

### SDK / renderer decision

Do not blindly replace the submodule: PDZ expects rexgpu-native and rexgpu-xenos runtime-loaded plugins, title_scene APIs and native memory hooks. The pinned PC SDK has no Horizon platform selector in its top-level CMake, and requires Clang. The nx-mod switch candidate at 678f3ff20ef4229b2653410da7e8328973b2f081 supports Horizon/GCC and explicitly disables Vulkan in Switch builds; it is a useful runtime/deko3d reference, not a drop-in native Vulkan renderer.

Project8 Switch at 3393f2615deb7e8ac11ce51d2cd0e9defded5669 carries a patch series against ReXGlue v0.10.0, adapted in part from StevensND/nfsmw-nx. It supplies Horizon memory, thread, exception, audio, input and VI adapters plus an NVK path. Its optimized native renderer is title-specific and must not be confused with PDZ's native SDK plugin. The known-issues document reports 30 FPS in much of Project8 at 768 MHz GPU, not stock clocks, and Bink cutscene issues. The public NVK probe reports successful triangle presentation but unsupported SharedMem reprotection and missing fragment interlock/stencil export. A runtime build/test and feature audit must precede renderer integration. NVK Switch modifications have GPL licensing implications; keep driver-linked experiments local pending license review.

References:
- https://github.com/R-drg/project8-sw/tree/3393f2615deb7e8ac11ce51d2cd0e9defded5669/patches/rexglue-sdk
- https://github.com/R-drg/project8-sw/blob/3393f2615deb7e8ac11ce51d2cd0e9defded5669/docs/SWITCH_VULKAN_CAPABILITIES.md
- https://github.com/R-drg/project8-sw/blob/3393f2615deb7e8ac11ce51d2cd0e9defded5669/docs/NFSMW_NX_REUSE_ANALYSIS.md
- https://github.com/nx-mod/rexglue-sdk-nx/tree/678f3ff20ef4229b2653410da7e8328973b2f081

Preferred investigation: preserve the PC SDK/codegen revision and port the Horizon platform layer to it. Evaluate static plugin registration and NVK capability gates before committing to Vulkan; deko3d remains an alternative. M0 uses GCC only as a baseline diagnostic; investigate Clang cross compilation with devkitA64 linking before assuming generated code compatibility.

### M0: asset-free test

GitHub Actions: Switch M0 feasibility. Two jobs build an independent libnx NRO and compare game-facing SDK header paths. No submodule recursion or retail content. The devkitPro image currently uses the latest tag; record toolchain versions and pin a tested digest after the first successful build.

Local build (inside devkitpro/devkita64 container or equivalent Linux environment):
```sh
cmake -S switch/probe -B out/switch-probe -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build out/switch-probe
```

Download pdz-nx-m0-probe from Actions. Copy pdz_nx_probe.nro to /switch/pdz_nx_probe/pdz_nx_probe.nro on SD. Launch through full application mode (not Album applet). Do not change clocks. Press + to exit. Return sdmc:/switch/pdz-nx-probe.log and report crash/exit behavior, handheld/docked, HOS and Atmosphere versions.

The test exercises C++23 TLS/thread/atomic, NEON/endian, process memory info, SD logging, a 4.5 GiB virtual address reservation and five one-page aliases. Reprotection is reported separately; it is not assumed to work. No intentional fault. A pass is NOT proof of complete ReXGlue memory, GPU, or game functionality.

### Gates and next work

- [x] Fork and baseline inspection.
- [x] CI build and hardware M0 log.
- [ ] M1: SDK header/API inventory, host codegen / target runtime split, static plugin registration, asset-free SDK runtime test.
- [ ] M2: guest memory sparse mapping/reprotection/exception state, audio/input/VI, GPU capability and triangle tests.
- [ ] M3: local XEX codegen and first game boot; log missing imports; test title menu.
- [ ] M4: first mission, saves, audio, cinematics; maintain correctness.
- [ ] M5: stock-clock profiling, 30 FPS target and memory budgets.

Build status: unverified at authoring. No game build or hardware test has yet been performed.

## M0 hardware result / M1a groundwork

M0 CI run 46342640352 succeeded; user reports visible console output. Original hardware log: GCC 15.2.0, applet type 0, SD OPEN, total 0xcd500000 (3285 MiB), used 0xcd123000 (3281.14 MiB), ASLR size 0xff8000000 (63.875 GiB), 4.5 GiB virtual arena at 0x4cfd1b000; TLS/jthread/atomic and NEON/endian pass; all five aliases coherent; all five unmaps succeed. M0_RESULT PASS. SharedMem read-only reprotection rejected with 0xd401, state 6 and perm 3. The memory-used counter may include the hbloader heap reservation; it is not evidence of actual allocations. Clocks/mode/firmware not independently logged.

Important new compatibility finding: the pinned nx-mod candidate's RexGmProtect explicitly converts REX_GM_READ to REX_GM_WRITE, relying on deko3d hashing instead of the PC Vulkan write-watch model. It is **not** an acceptable drop-in for PDZ GPU coherence. Its basic sparse mapping and shadow backing are still worth testing. The Project8/NFSMW exception-based path remains a reference for preserving logical write watching. Do not treat passing mapping tests as proof of write-watch correctness.

M1a CI (Switch M1 runtime groundwork) builds the unmodified pinned BSD SDK guest_memory_switch.cpp in isolation, using an original diagnostic. No full SDK, GPU, exception handler or game code. Tests 4 KiB and 2 MiB backing, explicit lazy mapping, five mirrors, accounting, shadow coherence, logical no-access guard, restore and decommit. The read-only policy is reported independently. No intentional fault. Source and license fetched at exact commit; SDK license included in artifact. The original PDZ SDK remains untouched.

In parallel, M1a builds the original M0 diagnostic with Clang 19 frontend and devkitA64 GCC linker, following the documented Project8 toolchain pattern (https://github.com/R-drg/project8-sw/tree/3393f2615deb7e8ac11ce51d2cd0e9defded5669/tools/cross). This tests emulated TLS and actual Horizon execution, not full generated game code. CI image remains floating latest until pinned after tests.

Hardware procedure after CI passes:
1. Copy pdz_nx_memory.nro and pdz_nx_clang.nro to separate directories under sdmc:/switch. Launch via title takeover at stock clocks.
2. Run memory probe first, then return sdmc:/switch/pdz-nx-memory.log.
3. Run Clang probe, then return sdmc:/switch/pdz-nx-probe.log (overwrites M0 filename; save old log first).
4. Press + to exit each; report any crash or hang. M1A_MAPPING_RESULT is a mapping gate, not a complete runtime pass.

Next: select and adapt memory/exception layer with genuine write watches, integrate static runtime and plugin registry into pinned PC SDK, then test NVK feature gates and game boot. M1a build and hardware results pending at this commit.

## M1a results / M1b exception groundwork

Both M1a hardware logs passed; CI run 46343647998 succeeded. The memory diagnostic recorded 60 individual PASS checks plus M1A_MAPPING_RESULT PASS, zero FAIL markers and SDK last result zero throughout. Both 4096-byte and 2097152-byte backing tests successfully reserved, committed, mapped five mirrors, verified coherence and map accounting, guarded and restored access, and decommitted with zero remaining committed/mapped bytes. The candidate's READ policy returned logical 3 (RW) in both cases. The independent Clang 19.1.7 build also passed TLS/jthread/atomic, NEON/endian, five aliases and cleanup; the SharedMem permission transition still returned 0xd401. Both report application applet type 0. Clock mode and firmware were not logged.

M1b uses a different reference deliberately: ReXGlue v0.10.0 commit f5337cdc947ff6d4c4196737e2c807a48f2a1fc2 plus the platform header and memory/exception units selected from Project8 BSD patches 0003–0007, pinned at 3393f2615deb7e8ac11ce51d2cd0e9defded5669. The Project8 notices explicitly license the SDK patches BSD-3-Clause (not the game renderer's GPL). No driver or game code is linked. Source retrieval and filtered application are reproducible; included notices accompany diagnostic binaries. Our actual PC SDK gitlink remains unchanged.

M1b exercises actual fault-in (CPU load from a committed but unmapped view), automatic handler entry/resume, the reference startup SIMD/FPCR/FPSR regression test, logical READ and real write callback, shadow emulation, concurrent watched reads, restore and cleanup. No deliberate illegal access outside synthetic guest memory. The startup reference probe deliberately uses a recoverable undefined instruction; failures may abort to Horizon. Diagnostic SEH is explicitly unsupported and profiling is limited to counters. Hot-read unwatching remains disabled. This is not full runtime integration or proof of GPU cache coherence. First M1b build/hardware results pending.

Run M1b artifact pdz-nx-m1b-exception: put pdz_nx_exception.nro in sdmc:/switch/pdz_nx_exception/; launch with title takeover at stock clocks, press + to exit. Return probe.log, exception-registers.log, and rex_crash.log if produced (all under sdmc:/switch/pdz_nx_exception/). Record any crash/hang and visible result. Retain logs after failure; do not assume a missing summary is a pass. GCC is used initially to isolate the exception adapter; actual generated PPC code under Clang is still untested.

## 2026-11-30 — M1b hardware breakthrough

CI run 46344873829 completed successfully. Hardware probe.log contains 29 individual PASS checks and M1B_EXCEPTION_RESULT PASS, no failures, all memory results zero. exception-registers.log: 32 vector registers, FPCR and FPSR preserved over 16 scheduled exceptions. Five actual lazy mapping faults, 257 watched-read emulations (256 concurrent reads plus initial read), one watched-write emulation. Callback fired once; shadow and mirror data matched; watch stayed active, RW restore and decommit succeeded. Protection mode 2 (unmapping). GCC 15.2.0, applet type 0. No clocks or firmware logged. This validates the reference workaround for tested scalar access patterns; no complete SDK, MMIO, GPU or game test yet.

Next: apply selected working units to actual PDZ SDK revision under Clang, verify exact mapping table. PDZ xmemory.cpp differs from upstream: distinct XEX backing at 0x80000000/0x90000000 and E-view offset +0x1000; preserve both, and newer MMIO retry/access logic. Do not overwrite wholesale. Maintain this chronological log and HANDOFF.md each meaningful batch so fresh chats resume from repository evidence rather than memory. No raw retail files or generated code in CI.

### M1c implementation (42ae1d7)

CI run 46352568490: https://github.com/DaemonArchangel/PerfectDarkZero-NX/actions/runs/46352568490 (queued at authoring). New switch/pinned diagnostic applies the selected M1b reference memory/exception units to a separate checkout of the actual PDZ SDK pin, compiling with Clang 19 and devkitA64 linkage. Repeats M1b checks and adds exact nine views from PDZ xmemory.cpp, automatic 4 MiB physical backing, five aliases with E-view +0x1000 bias and distinct XEX backing. It does NOT link actual xmemory.cpp or complete runtime. Separate patch applicability audit reports clean vs needs merge/prerequisite for 0003/0004 sections on pristine PDZ; does not apply them. No submodule replacement, game or GPU code. First build and hardware pending. Initial publishing attempt timed out without changing main; split documentation and code commits successfully.

Test after successful workflow: download pdz-nx-m1c-pinned artifact, place pdz_nx_pinned.nro in sdmc:/switch/pdz_nx_pinned/, launch via title takeover at stock clocks, return probe.log and exception-registers.log plus rex_crash.log if produced from that directory. Require M1C_PINNED_RESULT PASS and register test pass. If CI fails inspect job logs; if hardware fails retain partial logs. See HANDOFF.md.
