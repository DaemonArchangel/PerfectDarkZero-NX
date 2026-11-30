#!/usr/bin/env bash
# Isolated reference sources, not a replacement for PDZ's actual SDK submodule.
set -euo pipefail
sdk="$(realpath -m "${1:?SDK destination}")"
patches="$(realpath -m "${2:?patch reference destination}")"
sdk_sha=f5337cdc947ff6d4c4196737e2c807a48f2a1fc2
sdk_remote=https://github.com/rexglue/rexglue-sdk.git
case "${3:-reference}" in
    reference) ;;
    pdz) sdk_sha=0e59f9332a59b0fcfb72446db8d56518c349c2fe; sdk_remote=https://github.com/nikolaygorb/rexglue-sdk.git ;;
    *) echo "Unknown SDK baseline" >&2; exit 1 ;;
esac
ref_sha=3393f2615deb7e8ac11ce51d2cd0e9defded5669
fetch_ref() {
    local dst="$1" remote="$2" sha="$3"
    test ! -e "$dst" || { echo "Use a fresh directory: $dst" >&2; exit 1; }
    git init "$dst"
    git -C "$dst" fetch --depth=1 "$remote" "$sha"
    git -C "$dst" checkout --detach FETCH_HEAD
    test "$(git -C "$dst" rev-parse HEAD)" = "$sha"
}
fetch_ref "$sdk" "$sdk_remote" "$sdk_sha"
fetch_ref "$patches" https://github.com/R-drg/project8-sw.git "$ref_sha"
# Only the platform header and standalone guest memory/exception units.
# 0001/0002 and later renderer patches do not modify these units.
filter=(
    '--include=include/rex/platform.h'
    '--include=src/core/guest_memory_switch.*'
    '--include=src/core/exception_handler_switch.cpp'
    '--include=src/core/resume_ctx.h'
    '--include=src/core/rex_decode.h'
    '--include=src/core/switch_exception_probe.h'
)
for n in 0003 0004 0005 0006 0007; do
    p=("$patches"/patches/rexglue-sdk/"$n"-*.patch)
    test "${#p[@]}" -eq 1 && test -f "${p[0]}"
    git -C "$sdk" apply --check "${filter[@]}" "${p[0]}"
    git -C "$sdk" apply "${filter[@]}" "${p[0]}"
done
git -C "$sdk" status --short
