# QuickJS check

`check.sh` builds the Android QuickJS runtime of `quickjs/` for x86_64 and checks it on an x86_64 Android emulator, optionally against the old engine.

## Run

Start an x86_64 emulator (or set `ANDROID_SERIAL` when several devices are attached), then:

```bash
ANDROID_HOME=<Android SDK> tool/quickjs_check/check.sh [--old <libfastdev_quickjs_runtime.so>] [--sdk <sdk.js>] [module.js ...]
```

- The SDK needs the NDK and CMake versions that `quickjs/build.gradle` pins; `ANDROID_NDK_HOME` overrides the NDK. The script also needs `python3` (or `python`).
- `--old <libfastdev_quickjs_runtime.so>`: run every check on another x86_64 build of the runtime too. The harness calls only the bridge functions, so any build of the library works. For QuickJS 2021-03-27, take `jni/x86_64/libfastdev_quickjs_runtime.so` from the `com.github.fast-development.android-js-runtimes:fastdev-jsruntimes-quickjs:0.3.6` AAR on JitPack.
- `module.js ...`: module bundles to compile. With `--sdk`, each module also runs after the SDK bundle, with stubs for `console` and the timers.

## Output

- `== library`: the QuickJS version string, the alignment of the LOAD segments (`0x4000` is 16 KB, `0x10000` 64 KB) and the `DLLEXPORT` functions of `quickjs_runtime.cpp` that the library does not export.
- `== <engine> engine`, one line per check:
  - `tag <expression>`: the tag `jsValueGetTag` returns for a string value. The bridge reports every string as `JS_TAG_STRING`, so every line must print `-7`; QuickJS 2026-06-04 keeps the long concatenations as ropes.
  - `promise <expression>`: what `jsIsPromise` returns: `1` for a promise, pending, fulfilled or rejected, and `0` for any other value, a thenable included.
  - `corpus`: the scripts of `gen_corpus.py`, each a generator with a `yield` nested in an expression, inside and outside try/catch/finally, and how many fail to compile. QuickJS 2021-03-27 fails on 1086 of 3960; a fixed engine fails on none.
  - `script js/nested_await.js`: TypeScript's ES2016 `__awaiter` with nested awaits in try/finally; a fixed engine prints `result = 3,3,true,5,6,p,fin`. QuickJS 2021-03-27 prints `InternalError: unconsistent stack size`.
  - `compile js/<module>`: `ok`, or the compile error.
  - `script js/load-<module>`: `result = loaded` when the SDK bundle and the module run without an exception.
