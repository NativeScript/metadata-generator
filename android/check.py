#!/usr/bin/env python3
"""Reads every library of ndk-libraries.json for every ABI with the released
archives. With an NDK, prints which functions of its .so files this leaves out.
"""

import argparse
import json
import pathlib
import re
import subprocess
import sys


def run(*command):
    return subprocess.run([str(part) for part in command], capture_output=True,
                          text=True, encoding="utf-8")


def read(host, android, name, library, target, output):
    generator = next(host.glob("metadata-generator*"))
    command = [generator, "generate", "--module", f"android/{name}", "--system",
               "--library", library["library"], "--libclang", next(host.glob("libclang.*")),
               "--target", target, "--output", output,
               "--typings", output.with_suffix(".d.ts"),
               "--skipped", output.with_suffix(".skipped")]
    for header in library["headers"]:
        command += ["--header", header]
    for pattern in library.get("exports", []):
        command += ["--export", pattern]
    command += ["--", f"--sysroot={android / 'sysroot'}", "-resource-dir", android / "clang",
                f"-I{pathlib.Path(__file__).resolve().parent / 'check'}"]
    command += [f"-D{define}" for define in library.get("defines", [])]
    return run(*command)


def left_out(host, ndk, library, target, output):
    text = run(next(host.glob("metadata-generator*")), "describe", output).stdout
    skipped = output.with_suffix(".skipped").read_text(encoding="utf-8").splitlines()
    known = set(re.findall(r"\w+", text)) | {line.split(":")[0] for line in skipped}
    prebuilt = next((ndk / "toolchains/llvm/prebuilt").iterdir())
    triple, api = re.fullmatch(r"(.*\D)(\d+)", target).groups()
    symbols = run(prebuilt / "bin/llvm-nm", "-D", "--defined-only",
                  prebuilt / "sysroot/usr/lib" / triple / api / library["library"])
    symbols.check_returncode()
    exported = {line.split()[-1].split("@")[0] for line in symbols.stdout.splitlines()}
    return sorted(exported - known), len(exported)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=pathlib.Path, help="the unpacked archive of this host")
    parser.add_argument("android", type=pathlib.Path, help="the unpacked Android archive")
    parser.add_argument("--output", type=pathlib.Path, required=True,
                        help="the folder to write the metadata and typings to")
    parser.add_argument("--ndk", type=pathlib.Path)
    options = parser.parse_args()
    host, android, ndk = options.host, options.android, options.ndk
    options.output.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((android / "ndk-libraries.json").read_text(encoding="utf-8"))
    failed = False
    libraries = manifest["libraries"] | {
        # Not in the NDK: clang's own headers have to match libclang.
        "vectors": {"library": "none", "headers": ["vectors.h"], "defines": []},
    }
    for name, library in libraries.items():
        for abi, target in manifest["targets"].items():
            output = options.output / f"{name}-{abi}.bin"
            result = read(host, android, name, library, target, output)
            if result.returncode != 0:
                failed = True
                print(f"{name} {abi}: {result.stderr[:1500]}")
            elif ndk is not None and abi == "arm64-v8a" and name != "vectors":
                missing, count = left_out(host, ndk, library, target, output)
                print(f"{name}: leaves out {len(missing)} of {count}: {' '.join(missing)}")
    print("failed" if failed else "every library can be read")
    sys.exit(failed)


main()
