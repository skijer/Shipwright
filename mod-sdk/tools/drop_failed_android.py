"""Drop the Android packages that cannot be signed, so an Android failure never holds back the desktop release."""
import argparse
import json
from pathlib import Path

import check_mod_binary
import merge_mod_packages

ANDROID_FOLDER = "mods-android_arm64"
NOT_BUILT = "not_built"
REFUSED = "refused"


def is_signable(android_package, desktop_packages):
    try:
        problems = check_mod_binary.check_package(android_package)
        merge_mod_packages.merge([*desktop_packages, android_package])
    except Exception as error:  # Whatever a broken Android package raises, the desktop ones must still be published.
        problems = [f"{android_package.name}: {error}"]
    for problem in problems:
        print(f"::warning::Android: {problem}")
    return not problems


def drop_failed(platform_packages):
    """Deletes the refused Android packages and returns why each mod has no Android binary."""
    android = platform_packages / ANDROID_FOLDER
    desktop = {}
    for package in sorted(platform_packages.glob("*/*.o2r")):
        if package.parent != android:
            desktop.setdefault(package.name, []).append(package)
    failures = {}
    for name, packages in desktop.items():
        android_package = android / name
        if not android_package.is_file():
            failures[android_package.stem] = NOT_BUILT
        elif not is_signable(android_package, packages):
            android_package.unlink()
            failures[android_package.stem] = REFUSED
    return failures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform_packages", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    failures = drop_failed(args.platform_packages)
    args.output.write_text(json.dumps(failures, indent=2) + "\n", encoding="utf-8")
    print(f"{len(failures)} mod(s) without an Android binary")


if __name__ == "__main__":
    main()
