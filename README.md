# metadata-generator

Reads the headers of C libraries and describes what they declare, so that the
[NativeScript](https://nativescript.org) runtimes can call them from JavaScript.
It runs in the build of an app, on macOS, Linux and Windows.

It writes binary metadata for a runtime and typings for TypeScript.
[docs/DESIGN.md](docs/DESIGN.md) has the design and the binary format.

## Usage

```sh
metadata-generator generate \
  --module android/sqlite3 \
  --library libsqlite3.so \
  --libclang <path to libclang.so, .dylib or .dll> \
  --target aarch64-linux-android35 \
  --header sqlite3.h \
  --output sqlite3.bin \
  --typings 'ns!android!sqlite3.d.ts' \
  --skipped skipped.txt \
  -- --sysroot=<sysroot> -resource-dir <clang's lib/clang/<version>> -I<folder>
```

`--skipped` lists what the library declares and a runtime cannot use, with the
reason. `metadata-generator describe sqlite3.bin` prints a metadata file.
`metadata-generator dump`, with the same options for what to read, prints what
the reader found.

Nothing is read by default. A library exports what its listed headers declare,
and not what they include. A header that only includes others needs `--export`
with a pattern for the files to export: `--export 'vulkan/*.h'`.

A record or enum that an exported declaration uses is always described, whichever
header it comes from.

Any libclang from 17 on works, Apple's included. The tests download 18.1.1.

## Releases

A release has everything the build of an app needs, so that nobody has to
install the NDK or a clang:

- `metadata-generator-<version>-<host>.zip`: the generator and the libclang it
  loads, for macOS, Linux and Windows on x64 and arm64.
- `metadata-generator-<version>-android.zip`: the NDK's C headers, clang's own,
  and `ndk-libraries.json`, which says which headers make up each NDK library
  and which target to read each ABI for.

To make one, push a tag such as `v1.0.0`. Every push to `main` that changes the
packaging builds and checks the archives without publishing them.
`android/check.py` reads all of the NDK with them. With `--ndk` it also lists
the functions of the NDK's `.so` files that `ndk-libraries.json` leaves out.

## Layout

- `include/metagen/`: the library.
  - `Reader.h` reads headers into the model of `Declarations.h`.
  - An `Extension` adds a language that appears in C headers, as Objective-C
    does. A `Selection` replaces the rules above for what is exported.
  - `Libclang.h` is the only way the code calls libclang. It is loaded at run
    time, or linked: an embedder with its own links `metagen_linked_libclang`
    and calls `Libclang::useLinked()`.
  - `Exports.h` decides what of it a runtime can use, and under which names.
    `Binary.h` and `Typings.h` write that.
- `include/metagen/binary/`: the binary format alone, as `metagen_format`. It
  needs only C++17 and no RTTI, for a generator with a model of its own, as
  iOS has. `-DMETAGEN_FORMAT_ONLY=ON` builds nothing else.
- `src/main.cpp`: the command.
- `android/`, `release/`: what goes into a release.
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
review the diff. `tests/typings/` uses the typings from TypeScript:
`npx -p typescript tsc -p tests/typings`.

To test another libclang, configure with `-DMETAGEN_LIBCLANG=<path>`.

## License

Apache-2.0. `third_party/` has its own license.
