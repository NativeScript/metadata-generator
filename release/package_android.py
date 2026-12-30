#!/usr/bin/env python3
"""Packages what reading C headers for Android needs besides the generator: the
NDK's headers, clang's own, and which headers make up each NDK library.

usage: package_android.py <NDK> <NDK with the clang of the pinned libclang>
                          <output zip>

Clang's headers use its builtins, so they have to be of libclang's version. The
NDK's may be newer.
"""

import collections
import pathlib
import sys

import archive

CLANG = "18"

root = pathlib.Path(__file__).resolve().parent.parent


def toolchain(ndk):
    return next((pathlib.Path(ndk) / "toolchains/llvm/prebuilt").iterdir())


def main():
    ndk, clang_ndk, output = sys.argv[1:]
    entries = {
        "ndk-libraries.json": root / "android/ndk-libraries.json",
        "NOTICE": pathlib.Path(ndk) / "NOTICE",
        "NOTICE.toolchain": pathlib.Path(clang_ndk) / "NOTICE.toolchain",
    }
    include = toolchain(ndk) / "sysroot/usr/include"
    for file in include.rglob("*"):
        name = file.relative_to(include)
        if file.is_file() and name.parts[0] not in ("c++", "riscv64-linux-android"):
            entries[f"sysroot/usr/include/{name.as_posix()}"] = file
    builtin = toolchain(clang_ndk) / "lib/clang" / CLANG / "include"
    for file in builtin.glob("*.h"):
        entries[f"clang/include/{file.name}"] = file

    # A few of Linux's netfilter headers differ only in case. macOS and Windows
    # would keep one of the two, so that no host has either.
    names = collections.Counter(name.lower() for name in entries)
    entries = {name: file for name, file in entries.items()
               if names[name.lower()] == 1}
    archive.write(output, entries)


main()
