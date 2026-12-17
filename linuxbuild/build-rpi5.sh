#!/usr/bin/env bash
# Build natively on Raspberry Pi OS Bookworm 64-bit, using Clang 16.
set -euo pipefail
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo"
if [[ $(uname -m) != aarch64 ]] || [[ $(getconf LONG_BIT) != 64 ]]; then
    echo 'This script requires a 64-bit ARM Linux userspace (aarch64).' >&2
    exit 1
fi
jobs=${JOBS:-3}
build=${BUILD_DIR:-$repo/build-rpi5}
CC=${CC:-clang-16} CXX=${CXX:-clang++-16} cmake -S linuxbuild -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-mcpu=cortex-a76 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a76
cmake --build "$build" --parallel "$jobs" --target EXE_Lithtech NOLF2_ObjectDLL NOLF2_ClientShellDLL NOLF2_ClientFXDLL
file "$build/client/Lithtech" "$build/ClientShellDLL/libCShell.so" "$build/ObjectDLL/libObject.lto" "$build/ClientFxDLL/libClientFx.so"
