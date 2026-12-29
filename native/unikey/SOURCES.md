# TitanKeys' UniKey: where ukengine comes from

`ukengine/` is UniKey's Vietnamese input engine (the `x-unikey` core, as
https://www.unikey.org/source.html describes it), taken from the
`ohajzz/ibus-unikey-enhanced` mirror of `vn-input/ibus-unikey`'s extracted
`ukengine/` folder (master, retrieved 2026-12-29). `ukengine.sha256` pins every
vendored file byte for byte. Upstream's own CMakeLists builds the same eleven
`.cpp` files into a static library; `../CMakeLists.txt` here does the same and
links TitanKeys' JNI layer (`../unikey_jni.cc`) into `libunikey_tk.so`, the way
`../rime/` links Rime's. `../unikey_tool.cc` is that layer without JNI, for
`tests/unikey/run.sh`.

Licences, in short: the engine core (`ukengine.{h,cpp}`, `inputproc.*`,
`mactab.*`) is LGPL-2.0-or-later; the charset converter (`charset.*`,
`unikey.*`, `data.*`, `convert.cpp`, `byteio.*`, `pattern.*`, `usrkeymap.*`,
`vnconv.h`, `vnlexi.h`, `keycons.h`) is GPL-2.0-or-later. Both are compatible
with TitanKeys' GPL-3.0. `ukengine/LICENSE` (LGPL-2.0) ships with the sources,
the copyright and licence notices in each file are kept, and Settings >
Licences lists the engine. Nothing built here talks to a network.

Three minimal patches, all marked in place and no wider:

- `charset.cpp`: `<search.h>` is included only on Windows (POSIX and Android
  declare `bsearch` in `<stdlib.h>`, already included), and `<memory.h>`
  becomes `<string.h>`.
- `unikey.cpp`: `<memory.h>` becomes `<string.h>`.
- `ukengine.h` / `ukengine.cpp`: `restoreKeyStrokes` takes an optional
  `bool requireMark = true` parameter; `processWordEnd` passes `false` so
  English words whose Telex mark was already undone (e.g. `office` -> `ofice`,
  `pass` -> `pas`, `coffee` -> `cofee`) still restore their full keystrokes
  when `autoNonVnRestore` and `lastWordIsNonVn()` are both true.

Everything else is byte-identical to the mirror above (`ukengine.sha256`
covers the two patched files too, so a re-vendor shows the diff).

Behaviour configured in `unikey_jni.cc`'s `setupOnce()` matches UniKey on
Windows: Telex only, UTF-8 output, free marking on, traditional tone style
(`hoà` is written `hòa`), spell-check on, macros off, and auto-restore of the
raw keystrokes for a finished word that is not Vietnamese. `vi_modern_tone`
switches the tone style in the engine. VNI and VIQR stay unwired, as the
Vietnamese input method is Telex-only.

Build it with `bash native/unikey/build.sh` (see its header); the APK workflow
runs it before packaging, so `android/jniLibs/arm64-v8a/libunikey_tk.so` in a
build here is always fresh from these sources. Where the library is absent,
Vietnamese types with plain-Kotlin `TelexComposer` instead.
