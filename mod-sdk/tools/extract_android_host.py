"""Read only the named host library from a trusted Android SDK archive; verify its exact source revision."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import zipfile


def extract(archive, expected_commit, output):
    if not re.fullmatch(r"[0-9a-f]{40}", expected_commit):
        raise ValueError("expected commit must be a full Git SHA")
    with zipfile.ZipFile(archive) as z:
        if z.namelist().count("android-host.json") != 1 or z.namelist().count("libsoh.so") != 1:
            raise ValueError("SDK must contain one android-host.json and one libsoh.so")
        metadata = json.loads(z.read("android-host.json"))
        if metadata.get("source_commit") != expected_commit:
            raise ValueError("Android host was built from a different Unbound commit")
        if metadata.get("abi") != "arm64-v8a" or metadata.get("min_api") != 24:
            raise ValueError("Android host must target arm64-v8a / API 24")
        library = z.read("libsoh.so")
    if (len(library) < 64 or library[:6] != b"\x7fELF\x02\x01" or
            struct.unpack_from("<HH", library, 16) != (3, 183)):
        raise ValueError("Android host must be an ELF64 AArch64 shared library")
    if hashlib.sha256(library).hexdigest() != metadata.get("sha256"):
        raise ValueError("Android host hash mismatch")
    output.mkdir(parents=True, exist_ok=True)
    # Never extract arbitrary archive paths or execute code from an SDK.
    (output / "libsoh.so").write_bytes(library)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("--expected-commit", required=True)
    p.add_argument("--output", type=Path, required=True)
    a = p.parse_args()
    try:
        extract(a.archive, a.expected_commit, a.output)
    except (ValueError, KeyError, zipfile.BadZipFile) as e:
        p.exit(1, f"{e}\n")


if __name__ == "__main__":
    main()
