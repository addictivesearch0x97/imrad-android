#!/bin/sh
# Symbolizes an Android crash report for libimrad.so.
#
# The APK ships a stripped library; the unstripped copy with symbols stays in
# the build tree and in the CI artifacts.
#
# Usage:
#   ./symbolize-crash.sh <offset> [build-dir]
#   ./symbolize-crash.sh 0x2e26b4                     # from a tombstone line
#   ./symbolize-crash.sh /path/to/libimrad.so 2e26b4   # explicit library
#
# Addresses in the report are relative to the load offset that the APK shows
# ("offset 0x4000"), i.e. the value printed after the .so path.

set -e

if [ -f "$1" ]; then
    SO="$1"
    ADDR="$2"
else
    ADDR="$1"
    BUILD_DIR="${2:-app/build}"
    SO=$(find "$BUILD_DIR" -name "libimrad.so" -path "*arm64-v8a*" \
        ! -path "*merged_native_libs*" | head -1)
fi

if [ -z "$SO" ] || [ ! -f "$SO" ]; then
    echo "libimrad.so with symbols not found; build with:"
    echo "  ./gradlew :app:externalNativeBuildDebug"
    exit 1
fi

case "$ADDR" in
    0x*) ;;
    *) ADDR="0x$ADDR" ;;
esac

echo "library: $SO"
if command -v llvm-symbolizer >/dev/null 2>&1; then
    llvm-symbolizer --obj="$SO" "$ADDR"
elif command -v addr2line >/dev/null 2>&1; then
    addr2line -Cfipe "$SO" "$ADDR"
else
    echo "install llvm (llvm-symbolizer) or binutils (addr2line)"
    exit 1
fi
