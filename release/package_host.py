#!/usr/bin/env python3
"""Packages the generator with the libclang its build downloaded.

usage: package_host.py <build folder> <output zip>
"""

import pathlib
import sys

import archive

root = pathlib.Path(__file__).resolve().parent.parent
build, output = map(pathlib.Path, sys.argv[1:])
[generator] = [file for folder in (build, build / "Release")
               for file in folder.glob("metadata-generator*") if file.suffix in ("", ".exe")]
[libclang] = [file for file in build.glob("libclang-*/**/libclang.*")
              if file.suffix in (".so", ".dylib", ".dll")]
archive.write(output, {
    generator.name: generator,
    f"libclang{libclang.suffix}": libclang,
    "LICENSE": root / "LICENSE",
    "LICENSE.libclang": root / "third_party/clang-c-18.1.1/LICENSE.TXT",
})
