# Android native mod builds

Android packages use `binaries.android_arm64` in the same `.o2r` container as desktop builds. They require a matching Android Unbound host; this change does not make a desktop application or every desktop mod Android-compatible.

## Build locally

Use NDK 26.0.10792818, CMake 3.24+, Python and an initialized Unbound checkout. Obtain `libsoh.so` from the Android game build matching the source headers and ABI, then configure the normal SDK project with:

```sh
cmake -S mod-sdk -B build-android-mods \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DANDROID_STL=c++_shared \
  -DUNBOUND_ANDROID_HOST_LIBRARY=/path/to/matching/libsoh.so \
  -DUNBOUND_BUILD_TEMPLATES=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-android-mods --parallel
```

The SDK links against that host explicitly and uses 16 KiB load-segment alignment. C++ mods must use the game's compatible shared C++ runtime. Platform-specific source or unavailable dependencies may still need porting. Run `tools/check_mod_binary.py` on finished packages; it rejects non-AArch64/executable ELF payloads, incompatible load alignment, unexpected libraries and prohibited imports, including undefined NOTYPE symbols.

## Opt-in upstream signing

Desktop signing remains unchanged by default. The existing `sign-mod` workflow adds Android to its build matrix only when the repository variable `UNBOUND_ANDROID_MODS` is `true`. Scanning/building still have no signing secret, and Android packages join the existing merge/check/sign/catalog jobs. No additional publisher or signing key is introduced.

Before enabling, the maintainer must supply a host SDK built from the exact `unbound_ref` selected by the signing request. Publish a `*-Android-ModSdk.zip` release asset at that ref, or use the existing `sdk_run` input for a build run whose `unbound-mod-sdk-android` artifact contains that ZIP. Its root files are:

- `libsoh.so`: matching ARM64 Android game library.
- `android-host.json`: `source_commit` (full source Git SHA), `abi` (`arm64-v8a`), `min_api` (`24`), and `sha256` (the library hash).

The workflow verifies the revision, ABI and hash and copies only the named library; it does not execute SDK code. Missing or mismatched SDKs fail the Android build rather than silently signing an incompatible package. An Android failure never holds back the desktop release: the mods that did not build or were refused by the binary check are published without an Android binary, and the answer on their signing issue names them. Desktop submissions are unaffected while Android is disabled. Some mods will need Android-specific changes before enabling Android for all signing requests; an initial pilot should use compatible submissions.

This PR provides the mod-building/publishing path. Producing a matching Android application and its SDK artifact remains a prerequisite, not an existing output of the desktop `generate-builds` workflow. An upstream-supported Android host and maintainer activation are required for NEI-Store Android availability.

### Testing against a released Android port

For a Linkzenic Android build, maintainers can set the repository variable
`UNBOUND_ANDROID_PORT_SDK` to a JSON object. All four values are strings:

- `upstream` is the full upstream commit selected by the signing request.
- `commit` is the full source commit of the released Android host in `linkzenic/Unbound-Ports`.
- `run` is that repository's Actions run ID containing the `unbound-mod-sdk-android` artifact.
- `sha256` is the SHA-256 of the **inner SDK ZIP**, as printed by the SDK build.

Set this variable before enabling `UNBOUND_ANDROID_MODS`. The Android job checks
the requested upstream revision, downloads the pinned SDK, verifies its digest,
and checks the host manifest against the port headers used to compile the mod.
A mismatched revision or expired artifact fails the Android job. Clear the
variable to use the same-repository SDK flow again. The Android enable switch
applies to queued signing requests as usual, so coordinate the pilot with the queue.

### C++ exception unwinding on API 24

The pinned NDK 26 ARM64 static unwinder calls the generic `syscall` entry
point to probe two instructions at the current signal-return trampoline.
That import is forbidden by the mod binary validator even when it is
introduced by the toolchain. For the signing build, prepare the audited
runtime archive in `mod-sdk/ci/android` and add its directory to the
Android module link flags. The script checks the original archive hash
and changes only the runtime's reference. Its hidden helper uses the
API 23+ libc wrapper and accepts only an eight-byte read from the same
process with the expected syscall number and arguments. Mod-supplied
raw syscall imports still fail the existing binary validator.

The signing workflow prepares this archive before building Android mods.
The NDK revision and hash must be reviewed together when upgrading.
