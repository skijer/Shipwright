#!/usr/bin/env bash
set -euo pipefail
ndk="$1"
out="$2"
source_file="$3"
tools="$ndk/toolchains/llvm/prebuilt/linux-x86_64"
runtime="$tools/lib/clang/17/lib/linux/aarch64/libunwind.a"
expected=2e515c2e3c43232c6e723a7ae12c567771309f81fd46dc81dc19d72ac2bfd203
actual=$(sha256sum < "$runtime")
test "${actual%% *}" = "$expected"
mkdir -p "$out"
# Change only the known reference in the NDK runtime archive. A direct syscall
# import from a submitted mod still reaches libc and remains rejected.
"$tools/bin/llvm-objcopy" --redefine-sym syscall=unbound_unwind_read_sigreturn "$runtime" "$out/libunwind.a"
"$tools/bin/aarch64-linux-android24-clang" -D_GNU_SOURCE -fPIC -O2 -c "$source_file" -o "$out/read_sigreturn.o"
"$tools/bin/llvm-ar" rcs "$out/libunwind.a" "$out/read_sigreturn.o"
test "$("$tools/bin/llvm-nm" -A -u "$out/libunwind.a" | grep -c ' U unbound_unwind_read_sigreturn$')" -eq 1
if "$tools/bin/llvm-nm" -A -u "$out/libunwind.a" | grep -q ' U syscall$'; then
    exit 1
fi
