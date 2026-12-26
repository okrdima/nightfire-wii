#!/usr/bin/env bash
# Night Fire Wii — CLI helper: host tests, Wii build, and Dolphin launch.
#
# Usage:
#   ./run.sh            # test + check-boundary + build + launch Dolphin
#   ./run.sh test       # host unit tests (native clang, no devkitPro needed)
#   ./run.sh check      # core/platform boundary guards
#   ./run.sh build      # cross-compile build/nightfire_wii.dol (devkitPPC)
#   ./run.sh run        # build if needed, then launch the .dol in Dolphin
#   ./run.sh clean      # remove build artifacts
#   ./run.sh help       # show this help
#
# Override the emulator path with:
#   DOLPHIN_BIN=/path/to/dolphin ./run.sh run

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
DEVKITPPC="${DEVKITPPC:-$DEVKITPRO/devkitPPC}"
DOL="$ROOT/build/nightfire_wii.dol"

usage() {
    sed -n '2,14p' "$0" | sed 's/^# \{0,1\}//'
}

run_tests() {
    echo "==> Running host unit tests..."
    env -u DEVKITPPC -u DEVKITPRO make test
}

run_check() {
    echo "==> Running boundary checks..."
    make check-boundary
}

run_build() {
    if [ ! -d "$DEVKITPPC" ]; then
        echo "error: devkitPPC not found at $DEVKITPPC" >&2
        echo "Set DEVKITPPC/DEVKITPRO or install devkitPro first." >&2
        exit 1
    fi
    export DEVKITPRO DEVKITPPC
    echo "==> Building Wii .dol..."
    make all
    ls -lh "$DOL"
}

find_dolphin() {
    if [ -n "${DOLPHIN_BIN:-}" ]; then
        echo "$DOLPHIN_BIN"
    elif [ -x "/Applications/Dolphin.app/Contents/MacOS/Dolphin" ]; then
        echo "/Applications/Dolphin.app/Contents/MacOS/Dolphin"
    elif command -v dolphin-emu >/dev/null 2>&1; then
        command -v dolphin-emu
    elif command -v dolphin >/dev/null 2>&1; then
        command -v dolphin
    else
        return 1
    fi
}

run_dolphin() {
    run_build
    local dolphin
    if ! dolphin="$(find_dolphin)"; then
        echo "error: Dolphin emulator not found." >&2
        echo "Install Dolphin.app or set DOLPHIN_BIN=/path/to/Dolphin." >&2
        exit 1
    fi
    echo "==> Launching in Dolphin: $DOL"
    "$dolphin" -e "$DOL"
}

run_clean() {
    echo "==> Cleaning build artifacts..."
    make clean
}

case "${1:-all}" in
    test)  run_tests ;;
    check) run_check ;;
    build) run_build ;;
    run)   run_dolphin ;;
    all)
        run_tests
        run_check
        run_build
        run_dolphin
        ;;
    clean) run_clean ;;
    help|-h|--help) usage ;;
    *)
        echo "error: unknown command: $1" >&2
        echo
        usage >&2
        exit 1
        ;;
esac
