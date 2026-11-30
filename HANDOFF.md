# PerfectDarkZero-NX — developer handoff

Updated 2026-11-30. Read this file first in a new chat, then DEVELOPMENT.md for historical evidence. Verify the live HEAD and GitHub Actions status before proceeding.

## Mission
Native Horizon OS / Atmosphere NRO of Perfect Dark Zero, primary test hardware modded Switch OLED. Target stable original 30 FPS at stock clocks; no mandatory overclocking, no Switchroot. GitHub Actions primarily for asset-free builds, user tests hardware and returns logs. Preserve desktop upstream behavior. User supplies legally dumped extracted game locally. No retail assets or generated game code in public repo/CI.

## Baselines
- Repo: https://github.com/DaemonArchangel/PerfectDarkZero-NX (main).
- Game upstream b1982fb8821139f266c1cdf56016d7850b294336 (v2.2).
- Actual SDK gitlink nikolaygorb/rexglue-sdk 0e59f9332a59b0fcfb72446db8d56518c349c2fe (nominal v0.10.0). Do not replace blindly.
- PAL XEX: title 4D5307D3, CRC 375EC9BB, module hash AA1EA03FEC9A549C, media 750FF1D9.
- Host codegen: generated/rexglue.cmake invokes rex::rexglue, emits generated/default. Split host codegen from target compiler. Desktop stages shared rexruntime, rexgpu-native, rexgpu-xenos; NRO needs static registry/linkage. PDZ relies on title_scene and native memory hooks.
- Reference SDK upstream f5337cdc947ff6d4c4196737e2c807a48f2a1fc2 + selected BSD Project8 patches 0003–0007 at 3393f2615deb7e8ac11ce51d2cd0e9defded5669. nx-mod 678f3ff20ef4229b2653410da7e8328973b2f081 sparse memory works but downgrades READ to RW, unsuitable unchanged for Vulkan write watches.

## Verified gates
| Gate | Status | Evidence |
|---|---|---|
| M0 | CI + hardware PASS | 1b77a54 / run 46342640352; GCC 15.2, 4.5 GiB virtual reservation, five SharedMem aliases, TLS, NEON, console, SD |
| M1a | CI + hardware PASS | 74f8313 / run 46343647998; 4 KiB/2 MiB sparse mapping, guards, independent Clang 19.1.7 NRO |
| M1b | CI + hardware PASS | d49f67d / run 46344873829; 29 individual checks, 16 SIMD/FP exceptions, 5 lazy faults, 257 watched reads, 1 watched write |
| M1c | implemented, CI + hardware pending | 42ae1d7 / run 46352568490; pinned SDK exception component under Clang plus exact guest layout and separate patch applicability audit |
| Full SDK runtime, GPU, game, stock FPS | untested | no complete runtime or game code linked |

SharedMem reprotection rejected 0xd401, mode 2 unmapping and shadow emulation validated in reference M1b for tested access patterns. GPU write-watch integration not yet verified. Application type 0; 3285 MiB total memory, used counter likely includes loader heap. Hardware clocks and firmware not independently logged.

## Resume plan
1. Inspect [M1c run 46352568490](https://github.com/DaemonArchangel/PerfectDarkZero-NX/actions/runs/46352568490); fix actual CI errors from logs. If successful, download pdz-nx-m1c-pinned, run pdz_nx_pinned.nro in sdmc:/switch/pdz_nx_pinned/ and collect probe.log, exception-registers.log, rex_crash.log if present. Require M1C_PINNED_RESULT PASS and SIMD self-test PASS. Review pdz-nx-m1c-overlay-audit artifact. M1c must use PDZ baseline, Clang and correct nine guest views, including separate 0x80000000/0x90000000 XEX backing and E-view +0x1000 physical bias.
2. Integrate memory API, xmemory.cpp and MMIO retry behavior without replacing newer PDZ code. Avoid upfront 512 MiB physical commitment. Then core threading/fibers/time/filesystem, static plugins, libnx audio/input/VI. Asset-free runtime test before retail game boot.
3. Evaluate Vulkan/NVK first, deko3d alternate; verify GPU features and licensing before distribution. Xenos correctness path before native plugin optimization. Disable optional desktop enhancements, aim original 30 FPS and stock clocks; profile rather than guess.
4. After CI success, user runs requested NRO via title takeover and returns logs. Missing summary, hang or crash is not pass. Keep hardware results separate from build status.

## Workflow
- switch/probe M0, switch/memory M1a, switch/exception M1b, switch/pinned M1c, switch/cmake Clang toolchain. CI in .github/workflows/switch-*.yml. devkitPro image still floating; pin tested digest later.
- DEVELOPMENT.md is chronological engineering log: exact errors, fixes, decisions, hardware evidence and limits. HANDOFF.md is current compact resumable state. Update both each meaningful batch; retain history. Review raw logs for secrets and retail data before committing. Verify HEAD before pushing; preserve all licenses and upstream behavior. No dedicated SDK fork or game release yet.
