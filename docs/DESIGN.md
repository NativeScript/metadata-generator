# C libraries in `ns:native`

How the NativeScript runtimes get C libraries, and what this repository does for
them.

Status, 2026-12-30: steps 1 and 2 of the [order of work](#order-of-work) are
built here. iOS uses the binary writer in a pull request of its own. Steps 3
and 4 are built, and in review in NativeScript/android#2212 and
NativeScript/android#2213. The rest is a plan, backed by
throwaway prototypes; what they showed, and what they did not, is in
[Evidence](#evidence).

Baseline: NativeScript/android 9.2.0 (`9be27f906`), NativeScript/ios
`origin/main` `9139538d`, which includes the 39% smaller metadata format
(ios#661).

## Summary

- **Android gets C libraries** through `ns:native/android/<library>`. No C
  globals.
- **One C reader for every platform**, in this repository. It is written against
  libclang's C API.
  Android, Linux and Windows run it on a stock libclang; iOS links it with
  Apple's clang.
- **Languages plug in at two levels.** Objective-C appears inside C headers, so
  it extends the C reader. Java and C# never do, so each keeps its own reader.
- **One C metadata format**, starting from the one iOS has since ios#661, plus
  a header and struct layouts.
- **Libraries are opt-in, except on iOS.** On Android and every other platform an
  app gets only the libraries it or a plugin declares, the system's own (the
  NDK's) included. iOS keeps exposing the whole SDK by default.
- **C metadata is generated in every app's build**, as on iOS and as Android's
  Java metadata already is. Plugins ship headers and libraries, never metadata.
- **Java metadata does not change.**

## What exists today

| | Reads with | C | Objective-C | Notes |
|---|---|---|---|---|
| iOS generator | clang's C++ API, statically linked, Apple's fork (17.0.6) | yes | yes | macOS only; no unions in practice, no struct layouts |
| NativeScript/runtimes generator | libclang | yes | yes, with workarounds | records layouts and unions; no name index or modules |
| Android generator | bytecode, on the JVM | no | no | one file set for all ABIs |

On Android every name of an `ns:native/shared/<library>` namespace is absent
([contract](https://github.com/NativeScript/android/blob/main/docs/ns-builtin-modules.md#nsnative)),
`ns:interop` exports none of the native-memory members iOS has, and the runtime
does not link libffi.

## The repository

It holds:

- the C reader and its extension points;
- the declaration model and C naming rules;
- the binary writer and the typings writer for C;
- the test headers every platform must pass.

It does not hold the Java reader (Android repository), a C# reader (Windows
runtime) or the Objective-C extension (iOS repository). They need different
toolchains and release on different schedules.

It is separate from `runtime-common` because it is a build tool with a binary
per host, while `runtime-common` is source compiled into the runtimes. The code
that *reads* the binary format at run time belongs in `runtime-common`.

### Extension points

The reader handles all of C and calls an extension in three places:

```cpp
class Extension {
  // A type C does not have: NSString*, a block, a selector.
  virtual bool type(Reader&, CXType, Type& result);
  // A declaration C does not have: @interface, @protocol.
  virtual bool declaration(Reader&, CXCursor);
  // More facts about a C declaration: ownership, module, availability.
  virtual void annotate(Reader&, CXCursor, std::vector<std::string>& facts);
};
```

The Objective-C extension is linked against the same clang as the reader, so it
can go from a cursor to clang's own AST and use everything the iOS generator
uses today. Both work on one parse.

| Plug-in | Kind | Why |
|---|---|---|
| Objective-C | reader extension | its declarations and types appear in C headers and C signatures |
| C++ | reader extension, if ever wanted | the same |
| Java, Kotlin | own reader | input is bytecode |
| C#, WinRT | own reader | input is compiled .NET/WinRT metadata; C# types never appear in a C header |

### Which clang

| Host | Reader runs on |
|---|---|
| Android, Linux, Windows | a pinned upstream libclang, loaded at run time |
| iOS | libclang from `ios-llvm`, Apple's fork, linked statically |

The NDK's own libclang is not an option. Most app developers do not have it, and
not every NDK has a usable libclang: r29 does for macOS, Linux and Windows, but
r28 has none for Windows, and r27's Linux package has only a musl build.

iOS needs two changes. `ios-llvm` turns libclang off today
(`CLANG_TOOL_LIBCLANG_BUILD=Off`) and has to ship it with the few internal
headers the extension includes. The generator must also replace the ten
`LLVMInitialize{AArch64,X86}*` functions libclang calls at startup with empty
ones: without that it links LLVM's code generators, which doubles the binary
(28 MB to 58 MB, stripped). With it, today's whole generator plus libclang is
31.8 MB. A size check in CI keeps it there.

The internal headers are not a stable API, so an LLVM upgrade can break the
Objective-C extension. That risk stays in the iOS repository.

## Generated in the app's build

The app's Gradle build runs the generator over the headers of every C library
the app and its plugins declare, once per ABI, and writes the metadata and
typings. It is the model iOS uses, and the one Android uses for jars and AARs.

Because the generator and the runtime come from the same package, the format is
never read by another version. It can change in any release, as it did in
ios#436 and ios#661, and plugin authors have nothing to generate or republish.

The build does not need the NDK (3.1 GB installed). It downloads two archives of
a release of this repository:

| | Compressed |
|---|---:|
| the generator and libclang, for the host | 26 MB |
| the NDK's C headers, clang's own and the list of NDK libraries | 3.7 MB |

Gradle downloads and caches them, and checks them against pinned hashes, only
when the app or a plugin declares a C library. Other apps get nothing. Pinning
them also means every developer and CI machine generates the same metadata. The
NDK's headers are redistributed with their notices.

The headers are r29's. Clang's own have to match libclang, as they use its
builtins, so they are those of r27d, whose clang is also 18. r27d alone would
not do: its `surface_control.h` is not valid C.

The time is negligible: reading Vulkan, GLES and zlib for four ABIs takes 0.2 s
in total. The task's inputs are the headers and the manifests, so it is skipped
when they have not changed.

A library whose author ships no headers cannot be used, as on iOS.

## The binary format

Use the iOS format as of ios#661 rather than a new one. Before that change it was
about twice the size of the one in NativeScript/runtimes. Now the gap is
smaller, and it buys a name index, modules and availability:

| Headers | iOS before #661 | iOS now | NativeScript/runtimes |
|---|---:|---:|---:|
| sqlite3 | 20,050 | 18,200 | 16,052 |
| GLES 3.2 | 17,400 | 15,212 | 10,869 |
| Vulkan | 675,964 | 417,077 | 328,033 |
| zlib | 4,614 | 4,060 | 2,657 |
| full iOS 26.2 SDK | 9,583,412 | 5,852,273 | 4,598,792 |

Bytes, uncompressed. The two do not store the same things: runtimes records
struct layouts and unions, iOS does not.

A name is looked up in the mapped file through its hash table, when it is first
read. The runtimes format has no index, so its runtime walks the whole file and
defines a global for each declaration at startup.

Two additions, for all platforms:

1. **A header.** A mismatch is an error when the file is opened, not a wrong read
   later.
2. **Record layouts.** A record stores one only when it differs from the default
   that a runtime computes from the types of the fields. In the iOS 26.2 SDK
   that is 275 of 1,770 records: 219 packed ones, 47 with bitfields and 9 with
   a larger alignment. They add 3.3 KB. Without them the iOS runtime reads those
   at the wrong offsets, `NSDecimal` among them.

### Header

Twelve bytes, in the byte order of the target, before the first table:

| Offset | Size | |
|---:|---:|---|
| 0 | 4 | `NSMD` |
| 4 | 2 | version, 1 |
| 6 | 1 | size of a pointer |
| 7 | 1 | size of `long` |
| 8 | 1 | alignment of a `long long` field |
| 9 | 1 | alignment of a `double` field |
| 10 | 2 | 0 |

A runtime refuses a file whose version is not its own, or whose sizes are not
those of its process. The two alignments are there for 32-bit x86, which is the
only target that uses 4 for them.

### Layouts

The default is what C does when no attribute says otherwise:

- a field is at the next multiple of its alignment, or at 0 in a union;
- the alignment of the record is the largest of its fields', and at least 1;
- the size is rounded up to the alignment;
- a flexible array has size 0 and the alignment of its element;
- a vector's size is rounded up to a power of two, and its alignment is its size
  up to 16.

| Fields (size, alignment) | | Size | Alignment | Offsets |
|---|---|---:|---:|---|
| none | struct | 0 | 1 | |
| (1, 1) (8, 8) (2, 2) | struct | 24 | 8 | 0, 8, 16 |
| (1, 1) (8, 4) (2, 2) | struct | 16 | 4 | 0, 4, 12 |
| (1, 1) (8, 8) (12, 4) | union | 16 | 8 | 0, 0, 0 |
| (4, 4) (0, 8) | struct | 8 | 8 | 0, 8 |

A record with another layout has the flag `1 << 3`, and these variable-length
integers after its other fields: the size, the alignment, and for each field
`offset in bits << 1 | is a bitfield`, followed by the width of a bitfield. An
unnamed record inside a type has a byte instead of the flag: 1 when a layout
follows, 0 when not.

This is one more format change for iOS, right after ios#661. Its apps regenerate
on every build, so nothing outside the repository has to follow. In return both
runtimes read C through the same code.

### Files on Android

One file per library and ABI, next to the Java metadata:

```
assets/metadata/treeNodeStream.dat …        Java, one set, unchanged
assets/metadata/native/<abi>/<library>.bin  C
```

- **Per ABI**, because layouts, `long` and `size_t` differ, and headers have
  `#ifdef`s on the target. Java metadata does not differ, so merging the two
  would store it once per ABI: 2.7 MB each time for the test app.
- **Per library**, because the namespace names the library. The runtime maps a
  file the first time its namespace is read, an app pays only for what it
  uses, and nothing has to be merged.
- **Self-contained.** A struct declared by another library's header is copied
  into the file. Two records with the same name and the same layout are
  interchangeable when passed to a function.

Android App Bundles do not split assets by ABI, so an app ships the C metadata
of every ABI it builds for. Vulkan, the largest NDK library measured, is
417 KB per ABI, 121 KB compressed.

On iOS, C and Objective-C stay in one file.

## The JavaScript surface

```js
const { namespace } = require("ns:native");
const sqlite = namespace("ns:native/android/sqlite3");
const log = namespace("ns:native/android/liblog");
```

- A library belongs to its platform: `ns:native/android/<library>`, as a clang
  module is `ns:native/ios/<module>`. Whoever declares it chooses the name, and
  an NDK library's is `lib<name>`. The name is not that of the `.so`, so an app
  can have several SQLites, each with a name and a `.so` of its own. The `.so`
  names have to differ: an APK holds one file of each name per ABI.
- `ns:native/shared/<library>` is the same namespace under the name every
  platform has, as it already is on iOS. A plugin that names its library alike on
  each platform is imported by one specifier. It never finds a JVM package, and
  it promises the name only: the functions are those of each platform's headers.
- The metadata records the platform's name, such as `android/sqlite3`.
- The existing contract applies unchanged: lazy, read-only, one object per
  namespace and realm. A function the metadata lists but the device lacks reads
  as `undefined`.
- One name has one meaning. Identical declarations count as one, as when two
  plugins ask for `liblog`. The build fails when two libraries share a name, or
  a library and a JVM package do.
- No globals, so typings exist only in the module form. They are those of the
  `android` specifier. `shared` ones have no types yet: it should be the plugin
  or the developer who says what is shared, not a comparison of two platforms'
  typings, and how they say it is open.
- `ns:interop` gains the members iOS exports: `Pointer`, `Reference`,
  `FunctionReference`, `sizeof`, `alloc`, `free`, `handleof`,
  `stringFromCString` and `types`. iOS is the specification.

### Declaring a library

Outside iOS nothing is exposed until it is declared: not the NDK, and not the
headers a plugin happens to ship. The generator has no mode that reads
everything; without a header to read it fails. iOS, which exposes the whole SDK,
gives the reader its own `Selection` instead.

The declaration is a manifest, `native-libraries.json`, in a plugin's
`platforms/android/` or in an app's `App_Resources/Android/`:

```json
{
  "libraries": {
    "sqlite3": {
      "library": "libsqlite3.so",
      "headers": ["sqlite3.h"]
    }
  }
}
```

The key is the name in `ns:native`.

A library exports what its listed headers declare, not what they include. For a
header that only includes others, such as `vulkan/vulkan.h`, `"exports":
["vulkan/*.h"]` names the files that count as the library's.

Headers are looked up in the folder `include` next to the manifest, then among
the NDK's. `"defines": ["SQLITE_HAS_CODEC"]` is for headers that hide functions
behind a macro, as several of the NDK's do.

An NDK library is declared too, but by name alone: `android/ndk-libraries.json`
has its headers and its `.so`, in the format of the manifest. It leaves out
functions that take a `JNIEnv`.

A library can list C files instead of naming a `.so`: `"sources":
["sources/mylib.c"]`. The app's build compiles them with the NDK's clang, a
plugin's as well as the app's own, and gives them the same `defines` as the
reader, so that a struct has one layout on both sides. The CLI's AAR build could
do it for plugins, so that an app that uses one needs no NDK; its Gradle template
compiles no C today. C++ is left out: the C++ runtime would come along, once per
library or as a file that others ship too.

A prefab package carries headers and one `.so` per ABI, so the manifest could
name one instead. It is not built yet. Such a package may have its `.so` files
only for CMake to find (Google's curl and OpenSSL do), and then the build has to
put them in the APK too, with those they depend on and the C++ runtime.

Rules the reader applies:

- **API level.** Parse at the newest API and record when each function was
  introduced. Parsing at the app's `minSdk` loses functions: AAudio has none at
  API 21 or 24, 43 at 26 and 67 at 35.
- **Macros.** Number and string `#define`s become constants, evaluated by clang
  in a second parse. Neither existing generator emits them, and they are most
  of the constants in C libraries: 484 of sqlite's 500 evaluate, and 1,007 of
  the 1,008 in GLES. They are new names on iOS, so there they are opt-in.
- **Names.** A tag is called what the typedef right after it calls it: `Foo` for
  `typedef struct _Foo {} Foo;`. C can give a struct and a function the same
  name; the struct is then `statStruct`, as on iOS.
- **What cannot be described** is left out, and the generator says why: `long
  double` where it is not a `double`, `va_list`, vectors, `_Complex`. A pointer
  to one of those is kept, as a pointer to anything.
- **Strings.** Plain `char*` is a string whatever the sign of `char`. It is
  unsigned on ARM Android, and both existing generators miss it there.
- **Not in the first version:** variadic functions, and `static inline`
  functions, which need compiled code (iOS generates an address table for them,
  ios#659).

## The runtime

A plain C++ call core in `runtime-common`, on libffi, with no JNI or
Objective-C in it. NativeScript/runtimes has C calls too, but in Objective-C++
files, so they are a reference rather than something to share. Android needs a
libffi build first, which `libffi-buildscripts` makes.

Requirements:

- **Lookups take no lock and copy nothing.** They run while the thread holds the
  isolate.
- **Symbols resolve on first read**, with `dlopen` by soname and `dlsym`.
- **It must work in the canary wrapper lifetime** from the start. A `Pointer` owns
  nothing unless it came from `alloc`, a struct passed by value is copied, and
  a struct read through a pointer keeps that memory's owner reachable.
- **A JS function passed as a callback** stays alive as long as its
  `FunctionReference`, or for the length of the call when passed directly. C
  gives no signal that a library is done with a callback, so this needs clear
  documentation.
- **Callbacks from other threads** are the hardest part. One that returns
  `void` is posted to the thread that created it. One that returns a value would
  block a thread the library owns, so it is refused at first. A callback into a
  worker that is closing is logged and dropped, never thrown: an exception
  there kills the process.

### Call plans

libffi works out where each argument goes on every call. A plan does that once
per signature: a list of what to convert and which register it goes in. One
precompiled call then loads every argument register, and the C function reads
only those it expects.

- **The plan comes from the signature, never from the arguments.** Each call still
  checks every value. One that is not the simple case goes through the general
  converter, so results and errors do not change, and C is called only once all
  of them have converted.
- **libffi stays** for what does not fit: arguments on the stack, structs until
  plans know them, and the 32-bit ABIs.
- **No generated code**, so it works on iOS devices. The part that places registers
  and calls is separate from C metadata, in `runtime-common`: iOS can put its
  own converters in front of it before step 5, for `objc_msgSend` too. Variadic
  methods and the x86_64 `objc_msgSend` variants stay on libffi there, and
  Apple's arm64 wants 8- and 16-bit arguments widened by the caller.
- **Generating machine code per signature** was considered and left out: it would
  save about 3 ns more a call, for an assembler per ABI that iOS devices could
  not run.

## Keeping platforms from drifting

1. There is one C reader. No platform has its own.
2. CI runs the test headers on macOS, Linux and Windows, and with several
   versions of clang, and compares a text dump of the declarations in a fixed
   order. Any difference fails.
3. The iOS repository runs the same test headers with the Objective-C extension
   on. The C declarations must match.
4. The test headers include the cases that go wrong: packed and aligned structs,
   bitfields, anonymous unions, function pointers, `long`, 64-bit enum values,
   opaque types.

## Order of work

| | Step | Done when |
|---|---|---|
| 1 | Repository: reader, model, text dump, test headers (built) | identical output on macOS, Linux and real Windows |
| 2 | Move the iOS binary writer in, with a header and layouts; typedef names and typings for C (built) | the full iOS SDK decodes to the same declarations as before |
| 3 | Android: libffi, call core, scalars, strings, pointers, and functions C calls (built) | sqlite3 works in the test app, in both wrapper lifetimes |
| 4 | Structs and unions, by value and in callbacks (built) | the test headers can be called, not just read, on every ABI |
| 5 | iOS reads C with the shared reader and an Objective-C extension | no declaration of the full SDK differs |
| 6 | Gradle task, manifests, typings (built, but for prefab packages) | an app uses a plugin's C library and an NDK one on a machine without the NDK |
| 6b | C files in the manifest, compiled by the app's build (built); by the CLI's AAR build, later | a plugin with only C and headers works in an app |
| 7 | [Call plans](#call-plans) on Android, then for iOS's C and Objective-C calls | the shared cases give the same results and errors on both paths, and calls are measured on a phone before and after |
| 8 | V8 fast calls for simple signatures, opt-in per function, if step 7 leaves a need | measured against step 7 |

The iOS generator shares the binary writer from step 2 on. Its typings writer
stays its own until step 5: it works on the iOS generator's model, and most of
it is Objective-C. The one here writes the same shapes for C.

Step 5 does not block the Android steps and can move, but rule 1 above does not
hold until it is done.

## Evidence

Except where it says otherwise, this is about prototypes from 2026-12-29 that are
not in this repository.

**One reader, several clangs.** The same extractor read sqlite3, GLES, Vulkan,
zlib and a header of awkward structs for `aarch64-linux-android35`. The output
was byte-identical with NDK r28 (clang 19), NDK r29 (clang 21) and Xcode's
Apple clang 17 on macOS, and with upstream clang 18 on Linux x64 and as a
Windows x64 executable. The three on macOS also agreed for 32-bit ARM.

- Windows was Wine, not Windows. Each run there logged one error, a helper
  header given by a Unix path. This repository's CI covers real Windows, with
  the test headers.

**The Objective-C extension.** Built from Apple's libclang sources against the
current `ios-llvm` bundle. For C headers the output matched the Android build.
For Foundation, UIKit, CoreGraphics and CoreFoundation it found all 1,568
functions and 721 classes that the iOS generator finds, and left no type
unread, against 843 declarations with unread types without the extension.

- Only names were compared there, not signatures.
- It also returned 46 functions and 4 classes the iOS generator leaves out. The
  few checked were unavailable on iOS or variadic; the filters were not ported.

**Without the NDK.** With only libclang and the two sets of headers copied out of
NDK r29, the output for sqlite3, GLES, Vulkan and zlib was byte-identical to a
full NDK's, for arm64 and 32-bit ARM. This was on macOS.

**This repository's reader** gives the same output for its test headers with
clang 17 (NDK r26), 18.1.1, 19 (NDK r28), 21 (NDK r29) and Xcode 26.3's Apple
clang. For sqlite3, zlib, GLES 3.2, Vulkan, AAudio, camera, media, log and six
libc headers, 1,918 functions in all, clang 18.1.1 and 21 agree for arm64 and
32-bit ARM, and no type is left unsupported. That took about 0.1 s per ABI.

**The move of the iOS writer.** For the iOS 26.2 SDK, 61,556 declarations in 206
modules, the iOS generator wrote the same bytes with the writer from here as with
its own. With the header the file is the same after its first 12 bytes. With
layouts, what it decodes to differs only by the 275 layouts.

**The shared generator against the iOS one.** Both read the same SDK headers for
`arm64-apple-ios26.2`: 26 modules, of which sixteen have only C, among them
Accelerate, libxml2, ICU, SQLite3 and CommonCrypto. What the files decode to was
compared declaration by declaration, except for the flag that marks what app
extensions can use, which only iOS has. In the C modules 10,441 of 10,852 are the
same. The others have a known reason:

- a parameter declared as an array is a pointer here, as C passes it;
- a pointer to a typedef of a function type (`typedef int f(int); void g(f *);`)
  is a function pointer here, and a pointer to one on iOS;
- `asm` names are kept here and dropped on iOS;
- iOS adds a suffix to six names that nothing here collides with, such as
  `swap_uuid_commandFunction`;
- the availability of an unnamed enum reaches its constants only here;
- unions, and functions that use one, are only here;
- blocks, Objective-C types and enums that a header declares only for
  Objective-C are only there;
- a header read alone does not see types that another module declares.

In the other ten the differences are the same, plus Core Foundation's types,
which are Objective-C objects on iOS and pointers here. One is not explained:
libxml2's `uconv_t` keeps its tag's name,
`_uconv_t`, on iOS.

**The NDK.** Eleven libraries, Vulkan and all of `android/*.h` among them, for the
four ABIs: every file decodes, and TypeScript accepts all the typings.

**Calling C on Android (step 3).** SQLite 3.55.0, from its own metadata, opens
databases in memory and in a file, binds and reads every type, reports errors and
calls SQL functions written in JS, in both wrapper lifetimes, on an arm64
emulator. 29 cases of the call core
pass there too, on an x86_64 emulator in CI, and for armeabi-v7a and x86 with
Android's V8 and libffi under emulation.

The optimized arm64 library grew by 131 KB, from 25.0 MB. No NDK library was
called, and call speed was not measured.

**Structs and unions (step 4).** 39 shapes go into functions and callbacks and
come back, in registers and after those run out, on all four Android ABIs. The
layouts the runtime reads are the ones clang computes. SQLite reads a virtual
table written in JS, whose `sqlite3_module` is a struct of functions. Reading a
type also reads the structs it points to: all 1,614 functions and structs of
Vulkan take 2 ms together on a Mac, and the slowest alone 76 µs.

**Call plans.** Nanoseconds a call from optimized JS, the median of seven runs of a
million, with a prototype on an arm64 Mac:

| | step 3 | plan | C++ written for the signature |
|---|---|---|---|
| `int f(int)` | 27 | 11 | 7.5 |
| `double f(handle)` | 31 | 17.5 | 14 |
| `int f("hello world")` | 33 | 23 | 19 to 22 |

An empty callback takes 3 to 4, and `ffi_call` alone 10.5. The prototype handled
four types and had no general converter to fall back to. Nothing was measured on
a phone or for Objective-C.

**Not tested at all:** the Gradle task.

To repeat the size comparison: build both generators, give the iOS one a module
map for each NDK library and `-whitelist-modules-file`, and give both
`-target aarch64-linux-android35 --sysroot=<ndk sysroot>`. The iOS one needs
its own `lib/clang/17` as `-resource-dir`.

## Open questions

- **Variadic functions.** They are left out, on both platforms. Calling them needs
  a way to give the types of the extra arguments.
