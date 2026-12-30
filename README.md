# metadata-generator

Reads the headers of C libraries and describes what they declare, so that the
[NativeScript](https://nativescript.org) runtimes can call them from JavaScript.
It runs in the build of an app, on macOS, Linux and Windows.

It is new, and today it only prints what it read. The binary metadata and the
typings come next; [docs/DESIGN.md](docs/DESIGN.md) has the plan.

## Usage

```sh
metadata-generator dump \
  --libclang <path to libclang.so, .dylib or .dll> \
  --target aarch64-linux-android35 \
  --header sqlite3.h \
  -- --sysroot=<sysroot> -resource-dir <clang's lib/clang/<version>> -I<folder>
```

```
target aarch64-linux-android35
function sqlite3_close(*record sqlite3) -> int
constant SQLITE_ROW = 100
struct sqlite3 opaque
```

Nothing is read by default. A library exports what its listed headers declare,
and not what they include. A header that only includes others needs `--export`
with a pattern for the files to export: `--export 'vulkan/*.h'`.

A record or enum that an exported declaration uses is always described, whichever
header it comes from.

Any libclang from 17 on works, Apple's included. The tests download 18.1.1.

## Layout

- `include/metagen/`: the library.
  - `Reader.h` reads headers into the model of `Declarations.h`.
  - An `Extension` adds a language that appears in C headers, as Objective-C
    does. A `Selection` replaces the rules above for what is exported.
  - `Libclang.h` is the only way the code calls libclang. It is loaded at run
    time, or linked: an embedder with its own links `metagen_linked_libclang`
    and calls `Libclang::useLinked()`.
- `src/main.cpp`: the command.
- `third_party/clang-c-18.1.1/`: libclang's headers, unmodified.
- Formatting: clang-format 22.1.8, which CI enforces.

## Tests

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`tests/expected/` holds the output for `tests/headers/` on each target. It has to
be the same on every host and with every libclang. After a change that is meant
to alter it, run the tests once with `METAGEN_UPDATE=1` in the environment and
review the diff.

To test another libclang, configure with `-DMETAGEN_LIBCLANG=<path>`.

## License

Apache-2.0. `third_party/` has its own license.
