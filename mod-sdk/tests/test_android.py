"""Android packaging, SDK provenance and real ELF checks. Set ANDROID_TEST_CC to an NDK clang."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import android_port_sdk
import check_mod_binary
import extract_android_host
import merge_mod_packages


class PortSdkTests(unittest.TestCase):
    def setUp(self):
        self.config = {"upstream": "a" * 40, "commit": "b" * 40, "run": "123", "sha256": "c" * 64}

    def test_pinned_sdk(self):
        self.assertEqual(android_port_sdk.resolve(json.dumps(self.config), "a" * 40),
                         {key: self.config[key] for key in ("commit", "run", "sha256")})

    def test_reject_mismatched_or_malformed_pins(self):
        for key, value in (("upstream", "d" * 40), ("commit", "main"), ("run", 123),
                           ("run", "123\nother=value"), ("sha256", "abcd")):
            with self.subTest(key=key), self.assertRaises(ValueError):
                android_port_sdk.resolve(json.dumps({**self.config, key: value}), "a" * 40)


class AndroidHostTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.library = bytearray(64)
        self.library[:6] = b"\x7fELF\x02\x01"
        struct.pack_into("<HH", self.library, 16, 3, 183)
        self.metadata = {"source_commit": "a" * 40, "abi": "arm64-v8a", "min_api": 24,
                         "sha256": hashlib.sha256(self.library).hexdigest()}

    def archive(self):
        p = self.root / "host.zip"
        with zipfile.ZipFile(p, "w") as z:
            z.writestr("android-host.json", json.dumps(self.metadata))
            z.writestr("libsoh.so", self.library)
            z.writestr("../escape", "must not extract")
        return p

    def test_exact_revision_and_named_file_only(self):
        extract_android_host.extract(self.archive(), "a" * 40, self.root / "out")
        self.assertEqual((self.root / "out/libsoh.so").read_bytes(), self.library)
        self.assertFalse((self.root / "escape").exists())

    def test_wrong_revision_hash_and_abi_rejected_before_writing(self):
        for key, value in [("source_commit", "b" * 40), ("sha256", "0" * 64), ("abi", "x86_64")]:
            with self.subTest(key=key):
                original = self.metadata[key]
                self.metadata[key] = value
                with self.assertRaises(ValueError):
                    extract_android_host.extract(self.archive(), "a" * 40, self.root / "bad")
                self.assertFalse((self.root / "bad").exists())
                self.metadata[key] = original

    def test_android_pack_and_merge_keep_desktop_and_assets(self):
        mod = self.root / "mod"
        (mod / "assets").mkdir(parents=True)
        (mod / "assets/icon").write_bytes(b"shared asset")
        (mod / "manifest.json").write_text('{"name":"probe"}')
        packages = []
        for platform in ["android_arm64", "linux_x64"]:
            binary = self.root / (platform + ".so")
            binary.write_bytes(platform.encode())
            package = self.root / (platform + ".o2r")
            subprocess.run([sys.executable, str(TOOLS / "pack_mod.py"), "--platform", platform,
                            "--mod-directory", str(mod), "--binary", str(binary), "--output", str(package)],
                           check=True, capture_output=True)
            packages.append(package)
        manifest, files = merge_mod_packages.merge(packages)
        self.assertEqual(set(manifest["binaries"]), {"android_arm64", "linux_x64"})
        self.assertEqual(files["icon"], b"shared asset")


@unittest.skipUnless(os.environ.get("ANDROID_TEST_CC"), "Set ANDROID_TEST_CC to an NDK clang")
class AndroidElfTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)

    def compile(self, source, alignment=16384):
        p = self.root / "mod.c"
        p.write_text(source)
        binary = self.root / "mod.so"
        subprocess.run([os.environ["ANDROID_TEST_CC"], "-shared", "-fPIC", "-nostdlib",
                        "-Wl,--allow-shlib-undefined", f"-Wl,-z,max-page-size={alignment}",
                        str(p), "-o", str(binary)], check=True, capture_output=True)
        return binary.read_bytes()

    def test_clean_library_and_wrong_machine(self):
        data = self.compile("void ModInit(void) {}")
        self.assertEqual(check_mod_binary.check_binary("android_arm64", data), [])
        wrong = bytearray(data)
        struct.pack_into("<H", wrong, 18, 62)
        self.assertTrue(check_mod_binary.check_binary("android_arm64", bytes(wrong)))

    def test_four_kib_alignment_is_rejected(self):
        data = self.compile("void ModInit(void) {}", 4096)
        self.assertIn("16 KiB", str(check_mod_binary.check_binary("android_arm64", data)))

    def test_undefined_notype_dangerous_import_is_rejected(self):
        data = self.compile('asm(".global system\\n.global ModInit\\nModInit:\\n bl system\\n ret\\n");')
        binary = check_mod_binary.parse_binary(data)
        self.assertTrue(any(s.name == "system" and s.shndx == 0 and int(s.type) == 0
                            for s in binary.dynamic_symbols))
        self.assertIn("imports system", check_mod_binary.check_binary("android_arm64", data))

    def test_unknown_library_is_rejected(self):
        data = self.compile("void ModInit(void) {}")
        binary = check_mod_binary.parse_binary(data)
        binary.add_library("libunexpected.so")
        with patch.object(check_mod_binary, "parse_binary", return_value=binary):
            self.assertIn("links libunexpected.so", check_mod_binary.check_binary("android_arm64", data))


if __name__ == "__main__":
    unittest.main()
