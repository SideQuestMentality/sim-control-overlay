# Building Sim Control Overlay for Windows x64

The release verification script builds both production binaries in a fresh directory.
It runs offline with the inputs below. It does not install anything or launch the
dashboard or OBS Studio. The output includes developer tests and is unsuitable for
distribution as a folder.

## Reference environment

- Windows x64, PowerShell 7, tar.exe and Visual Studio 2019 16.11 with the x64
  C++ tools (14.29.30133), Windows SDK 10.0.19041.0 and C++ CMake tools.
  The reference build uses the bundled CMake 3.20.21032501-MSVC_2.
- Download the [OBS Studio 33.0.3 source ZIP](https://github.com/obsproject/obs-studio/archive/refs/tags/33.0.3.zip).
  Leave it compressed.
- Use the 64-bit OBS Studio 33.0.3 runtime directory containing obs.dll.
  The reference runtime came from Steam. For a separate copy, see the
  [OBS 33.0.3 release](https://github.com/obsproject/obs-studio/releases/tag/33.0.3).
  The optional graphics check needs the full runtime and Direct3D 11.

The script compares both inputs with the SHA-256 values from the development
machine before extracting headers or generating an import library. These identify
the reference inputs. They are not publisher signatures. Repacked archives or
other OBS distributions may differ. Investigate a mismatch before updating pins.

## Build and check

From the source root, substitute your two input paths.

```powershell
./tools/build-release.ps1 -ObsSourceZip 'D:\SDK\obs-studio-33.0.3.zip' -ObsBin 'D:\OBS\bin\64bit' -Render
```

The script extracts libobs, generates obs.lib using MSVC dumpbin and lib,
configures both targets, checks their Windows version resources, and runs
CTest regression and replay. Omit `-Render` for a CPU-only test run. With
`-Render`, the [test runner](TESTING.md) also checks 306 rendering cases using
the isolated CVTestSource module. This is a background probe with simulated
inputs. It does not test physical hardware or the live OBS scene. Run only
one test suite at a time.

Each run creates a new `build/verify-*` directory. A successful run prints the
path to `verification.json`. This records dependency and binary hashes, version,
toolchain and checks. A revision ending in `+dirty` includes uncommitted work.
An exported source tree without Git metadata records `unavailable`.
Only `Release/SimControlOverlay.exe` and `Release/sim-control-overlay.dll` are
production binaries. Never install CVTestSource.dll.

To check reproducibility, run twice using the same source and toolchain.
Compare the two reports before any signing or packaging. No differences are expected.

```powershell
$a = Get-Content 'build/verify-FIRST/verification.json' -Raw | ConvertFrom-Json
$b = Get-Content 'build/verify-SECOND/verification.json' -Raw | ConvertFrom-Json
Compare-Object $a.files $b.files -Property name,sha256
```

## Package the installer and portable ZIP

Use a clean Git checkout for the verified build. Untracked files also cause
`+dirty`. Keep local drafts in place and build in a separate clean checkout
when needed. Pass the verified build directory and the path to Inno Setup
6.7.3's ISCC.exe to the packager. The reference compiler came from
[Tools.InnoSetup 6.7.3](https://www.nuget.org/packages/Tools.InnoSetup/6.7.3)
extracted under build, with package SHA-256
`F780898E402FF80612CC8D9FCB8C6E02932BD1CB4C900FFDAA31F9341CFB49F4`.
Check the compiler signature before use.

```powershell
$build = (Resolve-Path 'build/verify-REPLACE').Path
$iscc = 'build/inno673/tools/ISCC.exe'
$package = ./tools/package-release.ps1 -BuildDir $build -Iscc $iscc
Get-ChildItem "$package/dist"
```

The packager requires a clean checkout at the verified revision. It checks
the version and binary hashes, builds an unsigned installer and a portable
ZIP, and archives the same commit as a source ZIP. Only the portable ZIP
includes portable.ini. SHA256SUMS.txt covers all three downloads. Keep
the staging folder and local verification report private. Run the
[package checks](TESTING.md#phase-28-package-checks), extract the source
ZIP into an empty folder and repeat the build there with the same inputs.
Compare both binary hashes to the original report. The extracted tree
has no Git metadata, so its report will show an unavailable revision.

## Versioning

[VERSION](VERSION) is the sole version input. During alpha, use
`vMAJOR.MINOR.PATCH-alpha.N`. For example, `v0.1.0-alpha.1` produces the
Windows numeric version `0.1.0.1` and the complete tag in FileVersion and
ProductVersion. Both binaries carry the prerelease flag. The internal development
phase and the shared-memory protocol are versioned separately. Review the numeric
ordering before switching to beta or stable versions.
