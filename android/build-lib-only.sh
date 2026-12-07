#!/bin/sh
# Builds only libimrad.so (no APK), for replacing the library inside an
# already installed APK.
#
#   ./build-lib-only.sh                # arm64-v8a (phones)
#   ./build-lib-only.sh arm64-v8a x86_64
#
# Output:
#   app/build/imrad-libs/<abi>/libimrad.so
#
# Requires: JDK 17, Android SDK (platforms;android-36, build-tools;35.0.0,
# cmake;3.22.1) and the NDK (AGP downloads it automatically).
set -e

cd "$(dirname "$0")"

if [ $# -gt 0 ]; then
    ABIS="$1"
    shift
else
    ABIS="${IMRAD_ABI:-arm64-v8a}"
fi
for extra in "$@"; do ABIS="$ABIS,$extra"; done

if [ ! -d "../3rdparty/imgui/imgui.cpp" ]; then
    echo "initialising submodules..."
    git -C .. submodule update --init
fi

echo "building libimrad.so for: $ABIS"
./gradlew --no-daemon :app:externalNativeBuildDebug -PimradAbi="$ABIS"

OUT="app/build/imrad-libs"
rm -rf "$OUT"
mkdir -p "$OUT"

# CMake puts the built objects under app/.cxx; pick the unstripped .so (the one
# with a symbol table) for each ABI.
for abi in $(echo "$ABIS" | tr ',' ' '); do
    SO=$(find app/.cxx app/build -name "libimrad.so" -path "*/$abi/*" 2>/dev/null \
         | xargs -r ls -S 2>/dev/null | head -1)
    if [ -z "$SO" ]; then
        echo "ERROR: no libimrad.so found for $abi"
        exit 1
    fi
    mkdir -p "$OUT/$abi"
    cp "$SO" "$OUT/$abi/libimrad.so"
    echo "  $abi -> $OUT/$abi/libimrad.so"
done

echo
echo "note: this is the unstripped library (it keeps its symbol table so a"
echo "      tombstone can be symbolized). For the copy that goes into an APK:"
echo "      \$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip \\"
echo "          --strip-unneeded libimrad.so"
echo
echo "done. Verify the page alignment (must be 0x4000 = 16 KB):"
for abi in $(echo "$ABIS" | tr ',' ' '); do
    echo "  readelf -lW $OUT/$abi/libimrad.so | grep LOAD"
done
