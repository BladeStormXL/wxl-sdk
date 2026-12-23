#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds and tests the SDK (Windows binaries, x86 for the 32-bit client or x64 for a 64-bit host) with clang for
# mingw-w64, from Linux or from Git for Windows bash, and installs it; ./build.sh --help.
set -euo pipefail

usage() {
    cat <<'TEXT'
./build.sh [--arch x86|x64] [--config Release|Debug] [--clean] [--test] [--wow <Wow.exe>] [--install <prefix>]

  --arch       the target, x86 (default, the 32-bit client) or x64 (a 64-bit host); each has its tree, build/<arch>
  --test       runs ctest; the tests are Windows programs, run under wine from Linux and directly on Windows
  --wow        the stock 3.3.5a Wow.exe the stock-image test maps (kept in the cache); without it the test is skipped
  --install    installs the package into <prefix>, for find_package(WarcraftXL) with CMAKE_PREFIX_PATH=<prefix>

Toolchain: $CMAKE_TOOLCHAIN_FILE when set, otherwise cmake/toolchain/mingw-i686.cmake for x86 and mingw-x86_64.cmake
for x64 (clang mingw-w64).
$LLVM_MINGW_ROOT, when set, names the llvm-mingw folder whose bin is put first on PATH. On Windows, llvm-mingw and Ninja
are also taken from %LOCALAPPDATA%\Programs\llvm-mingw and %LOCALAPPDATA%\Programs\ninja when they are not named or
on PATH.
TEXT
}

# Git for Windows bash: cmake.exe and the compiler read D:/..., not /d/...
windows=0
case "$(uname -s)" in MINGW*|MSYS*) windows=1 ;; esac
native() { if [[ $windows -eq 1 ]]; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }

root="$(native "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)")"
arch="x86"
config="Release"
wow=""
prefix=""
clean=0
test=0
reconfigure=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --arch)    arch="$2"; shift 2 ;;
        --config)  config="$2"; shift 2 ;;
        --clean)   clean=1; shift ;;
        --test)    test=1; shift ;;
        --wow)     wow="$(native "$(cd "$(dirname "$2")" && pwd)/$(basename "$2")")"; reconfigure=1; shift 2 ;;
        --install) prefix="$2"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [[ $windows -eq 1 && -n "${LOCALAPPDATA:-}" ]]; then
    programs="$(cygpath -u "$LOCALAPPDATA")/Programs"
    if [[ -z "${LLVM_MINGW_ROOT:-}" && -d "$programs/llvm-mingw/bin" ]]; then
        LLVM_MINGW_ROOT="$programs/llvm-mingw"
    fi
    if ! command -v ninja >/dev/null 2>&1 && [[ -x "$programs/ninja/ninja.exe" ]]; then
        PATH="$programs/ninja:$PATH"
    fi
fi
if [[ -n "${LLVM_MINGW_ROOT:-}" ]]; then
    [[ -d "$LLVM_MINGW_ROOT/bin" ]] || { echo "LLVM_MINGW_ROOT '$LLVM_MINGW_ROOT' has no bin folder." >&2; exit 1; }
    [[ $windows -eq 1 ]] && LLVM_MINGW_ROOT="$(cygpath -u "$LLVM_MINGW_ROOT")"
    PATH="$LLVM_MINGW_ROOT/bin:$PATH"
fi

case "$arch" in
    x86) triple_arch="i686" ;;
    x64) triple_arch="x86_64" ;;
    *) echo "unknown --arch '$arch': x86 or x64" >&2; exit 2 ;;
esac
build_dir="$root/build/$arch"
toolchain="${CMAKE_TOOLCHAIN_FILE:-$root/cmake/toolchain/mingw-$triple_arch.cmake}"

if [[ $clean -eq 1 ]]; then
    rm -rf "${build_dir:?}"
fi
if [[ $clean -eq 1 || $reconfigure -eq 1 || ! -f "$build_dir/CMakeCache.txt" ]]; then
    cmake -S "$root" -B "$build_dir" -G Ninja \
        -DCMAKE_BUILD_TYPE="$config" \
        -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
        ${wow:+-DWXL_WOW_EXE="$wow"}
fi
cmake --build "$build_dir" --parallel

if [[ $test -eq 1 ]]; then
    # One wine server for every test, instead of one started and stopped per test; it leaves 30 s after the last.
    if command -v wineserver >/dev/null; then
        (wineserver -p30 >/dev/null 2>&1 &)
    fi
    ctest --test-dir "$build_dir" --output-on-failure
fi

if [[ -n "$prefix" ]]; then
    cmake --install "$build_dir" --prefix "$prefix"
fi
