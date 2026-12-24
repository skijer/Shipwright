"""Exercise C++ exception linking without turning off the raw syscall check."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_mod_binary import check_binary


@unittest.skipUnless(os.environ.get("ANDROID_TEST_UNWIND"), "Requires the prepared ARM64 unwind archive")
class AndroidUnwindTests(unittest.TestCase):
    def build(self, directory, source, suffix, compiler):
        path = Path(directory) / f"probe.{suffix}"
        path.write_text(source)
        library = Path(directory) / "probe.so"
        cc = Path(os.environ["ANDROID_TEST_CC"])
        subprocess.run([str(cc.with_name(compiler)), "-shared", "-fPIC", "-O2",
                        "-Wl,-z,max-page-size=16384", "-L" + os.environ["ANDROID_TEST_UNWIND"],
                        str(path), "-o", str(library)], check=True)
        return library.read_bytes()

    def test_cpp_exception_binary(self):
        with tempfile.TemporaryDirectory() as directory:
            binary = self.build(directory, """
#include <stdexcept>
extern "C" void raise_error() { throw std::runtime_error("expected"); }
extern "C" int handle_error(void (*callback)()) {
    try { callback(); } catch (const std::runtime_error&) { return 1; }
    return 0;
}
""", "cpp", "aarch64-linux-android24-clang++")
            self.assertEqual(check_binary("android_arm64", binary), [])
            self.assertIn(b"process_vm_readv\x00", binary)

    def test_direct_syscall_still_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            binary = self.build(directory, """
#include <unistd.h>
#include <sys/syscall.h>
long denied(void) { return syscall(SYS_getpid); }
""", "c", "aarch64-linux-android24-clang")
            self.assertIn("imports syscall", check_binary("android_arm64", binary))


if __name__ == "__main__":
    unittest.main()
