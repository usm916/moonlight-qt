#!/usr/bin/env bash
# Build the shared custom client and its regression tests with the native macOS SDK.
set -euo pipefail

if [[ "$(uname -s)" != Darwin ]]; then
    echo "This script requires macOS, Apple Clang, and the macOS Qt SDK." >&2
    exit 2
fi
if [[ $# -gt 1 || ( $# -eq 1 && "$1" != --tests-only ) ]]; then
    echo "Usage: bash scripts/build-custom-macos.sh [--tests-only]" >&2
    exit 2
fi
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
qmake_bin="${QMAKE:-$(command -v qmake6 || command -v qmake || true)}"
if [[ -z "$qmake_bin" ]]; then
    echo "Add the macOS Qt 6.11+ bin directory to PATH or set QMAKE." >&2
    exit 2
fi
jobs="${JOBS:-4}"
if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
    echo "JOBS must be a positive integer." >&2
    exit 2
fi
build="$root/cmake-build-macos-custom-release"
results="$build/test-results"
mkdir -p "$results"

git submodule sync --recursive
git submodule update --init --recursive
common_commit="$(git -C moonlight-common-c/moonlight-common-c rev-parse HEAD)"
if [[ "$common_commit" != ae67fe009386d536569fecc34ba156d581309b54 ]]; then
    echo "Unexpected common-C revision: $common_commit" >&2
    exit 1
fi
if [[ ! -d libs/mac ]]; then
    python3 setup-deps.py
fi
export DYLD_LIBRARY_PATH="$root/libs/mac/lib${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
export QT_QPA_PLATFORM=offscreen
export QT_QUICK_BACKEND=software
native_arch="$(uname -m)"

xcrun clang -Wall -Wextra -I "$root/moonlight-common-c/moonlight-common-c/src" \
    "$root/moonlight-common-c/moonlight-common-c/tests/clipboard.c" \
    -o "$build/clipboard-test"
"$build/clipboard-test" 2>&1 | tee "$results/clipboard-protocol.txt"

# Each assertion-based test uses a fresh Debug shadow build, including clipboard lifecycle.
run_qt_test() {
    local project="$1" binary="$2" style="${3:-plain}"
    local directory="$build/tests-$project-debug"
    mkdir -p "$directory"
    (
        cd "$directory"
        "$qmake_bin" "$root/tests/custom/$project.pro" CONFIG+=debug CONFIG-=release \
            "QMAKE_APPLE_DEVICE_ARCHS=$native_arch"
        make -j "$jobs"
        if [[ "$style" == qtest ]]; then
            "./$binary" -o "$results/$project.txt,txt"
            cat "$results/$project.txt"
        else
            "./$binary" 2>&1 | tee "$results/$project.txt"
        fi
    )
}
run_qt_test clipboard clipboard-state-test
run_qt_test hostfolders host-folders-test qtest
run_qt_test cursor cursor-test qtest
run_qt_test instances instances-test qtest
run_qt_test host-resolution host-resolution-test
if [[ "${1:-}" == --tests-only ]]; then
    exit 0
fi

mkdir -p "$build/app-build" "$build/distribution"
(
    cd "$build/app-build"
    "$qmake_bin" "$root/moonlight-qt.pro" 'QMAKE_APPLE_DEVICE_ARCHS=x86_64 arm64'
    make -j "$jobs" release
)
app="$build/app-build/app/Moonlight.app"
qt_bin_dir="$("$qmake_bin" -query QT_INSTALL_BINS)"
"$qt_bin_dir/macdeployqt" "$app" "-qmldir=$root/app/gui" -appstore-compliant
# An ad-hoc signature permits local testing; Apple notarization needs the owner's identity.
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"
archive="$build/distribution/Moonlight-custom-macos-universal.zip"
ditto -c -k --sequesterRsrc --keepParent "$app" "$archive"
(
    cd "$build/distribution"
    shasum -a 256 "$(basename "$archive")" > SHA256SUMS
    printf 'client_commit=%s\ncommon_commit=%s\nqt_version=%s\n' \
        "$(git -C "$root" rev-parse HEAD)" "$common_commit" \
        "$("$qmake_bin" -query QT_VERSION)" > build-info.txt
)
echo "Mac application: $archive"
