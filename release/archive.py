"""Writes zips whose bytes depend only on the files in them."""

import pathlib
import zipfile


def write(output, entries):
    """`entries` maps a path in the zip to a file, or to its bytes."""
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zip:
        for name, source in sorted(entries.items()):
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.create_system = 3
            is_program = name in ("metadata-generator", "metadata-generator.exe")
            info.external_attr = (0o100755 if is_program else 0o100644) << 16
            data = source if isinstance(source, bytes) else pathlib.Path(source).read_bytes()
            zip.writestr(info, data, compresslevel=9)
