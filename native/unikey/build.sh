#!/bin/bash
# Builds TitanKeys' UniKey library, android/jniLibs/arm64-v8a/libunikey_tk.so,
# from the vendored ukengine/ sources (see SOURCES.md). Run it in WSL or in CI:
#   bash native/unikey/build.sh
# Needs cmake 3.18+ and an Android NDK. The NDK is $ANDROID_NDK if set, else
# $ANDROID_HOME/ndk/27.2.12479018 if present, else the newest $ANDROID_HOME/ndk/*.
# The NDK's libc++_shared.so is copied next to the library, so every native
# library in the app shares the runtime this one was built against (as the
# Rime library does: native/rime/build.sh).
set -euo pipefail
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
HERE="$REPO/native/unikey"
WORK="${TK_UNIKEY_WORK:-$HOME/build/tk-unikey}"

NDK="${ANDROID_NDK:-}"
if [ -z "$NDK" ] && [ -n "${ANDROID_HOME:-}" ]; then
  if [ -d "$ANDROID_HOME/ndk/27.2.12479018" ]; then
    NDK="$ANDROID_HOME/ndk/27.2.12479018"
  else
    NDK="$(ls -d "$ANDROID_HOME"/ndk/*/ 2>/dev/null | sort -V | tail -1 || true)"
    NDK="${NDK%/}"
  fi
fi
if [ -z "$NDK" ] || [ ! -f "$NDK/source.properties" ]; then
  echo "Android NDK not found. Set ANDROID_NDK or ANDROID_HOME (run bash tools/setup-native.sh)." >&2
  exit 1
fi

# The tree CMake builds: this folder as-is (ukengine/ is vendored, nothing fetched).
TREE="$WORK/tree"
rm -rf "$TREE"; mkdir -p "$TREE"
cp "$HERE/CMakeLists.txt" "$HERE/unikey_jni.cc" "$HERE/unikey_tool.cc" "$TREE/"
cp -r "$HERE/ukengine" "$TREE/ukengine"

cmake -S "$TREE" -B "$WORK/out-android" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-34 -DANDROID_STL=c++_shared > "$WORK/out-android.log" 2>&1 \
  || { tail -40 "$WORK/out-android.log"; exit 1; }
cmake --build "$WORK/out-android" -j"${JOBS:-8}" --target unikey_tk >> "$WORK/out-android.log" 2>&1 \
  || { grep -n "error" "$WORK/out-android.log" | head -30; exit 1; }

BIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
[ -x "$BIN/llvm-strip" ] || BIN="$(dirname "$(find "$NDK/toolchains/llvm/prebuilt" -name llvm-strip -type f | head -1)")"
OUT="$REPO/android/jniLibs/arm64-v8a"
mkdir -p "$OUT"
# Stripped in the Linux tree, then copied: llvm-strip can't set a file's mode on a Windows drive.
"$BIN/llvm-strip" --strip-unneeded --remove-section=.note.gnu.build-id -o "$WORK/libunikey_tk.so" "$WORK/out-android/libunikey_tk.so"
cat "$WORK/libunikey_tk.so" > "$OUT/libunikey_tk.so"
# The shared C++ runtime this library was built against, beside it (see header).
LIBCXX="$(find "$NDK/toolchains/llvm/prebuilt" -path '*sysroot/usr/lib/aarch64-linux-android/libc++_shared.so' | head -1)"
[ -n "$LIBCXX" ] && cat "$LIBCXX" > "$OUT/libc++_shared.so"
# Only Android's own libraries and the app's libc++_shared.so.
needed="$("$BIN/llvm-readelf" -d "$OUT/libunikey_tk.so" | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p' | sort | tr '\n' ' ')"
case "$needed" in
  "libc.so libdl.so liblog.so libm.so libc++_shared.so "|"libc++_shared.so libc.so libdl.so libm.so "|"libc++_shared.so libc.so libdl.so liblog.so libm.so ") ;;
  *) echo "unexpected libraries: $needed" >&2; exit 1;;
esac
# Every loaded segment on 16 KB pages. (Read into a variable: grep -q in a pipe can cut readelf off, which pipefail fails.)
loads="$("$BIN/llvm-readelf" -lW "$OUT/libunikey_tk.so" | grep " LOAD ")"
[ -n "$loads" ] && ! grep -qv "0x4000$" <<< "$loads" || { echo "not 16 KB pages" >&2; exit 1; }

# The PC tool, for tests/unikey/run.sh to rebuild the same way.
cmake -S "$TREE" -B "$WORK/out-host" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="${CC:-cc}" -DCMAKE_CXX_COMPILER="${CXX:-c++}" > "$WORK/out-host.log" 2>&1 \
  || { tail -40 "$WORK/out-host.log"; exit 1; }
cmake --build "$WORK/out-host" -j"${JOBS:-8}" --target unikey_tool >> "$WORK/out-host.log" 2>&1 \
  || { grep -n "error" "$WORK/out-host.log" | head -30; exit 1; }

cd "$REPO"
sha256sum native/unikey/CMakeLists.txt native/unikey/unikey_jni.cc native/unikey/unikey_tool.cc android/jniLibs/arm64-v8a/libunikey_tk.so > native/unikey/library.sha256
echo "built android/jniLibs/arm64-v8a/libunikey_tk.so ($(stat -c%s android/jniLibs/arm64-v8a/libunikey_tk.so) bytes)"
