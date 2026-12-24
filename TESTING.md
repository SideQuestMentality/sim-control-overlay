# Sim Control Overlay regression testing

These historical results describe earlier development builds. Verify the exact release separately.

## Phase 2.9 package refresh

On 2026-12-23 two clean Windows x64 Release builds of `v0.1.0-alpha.1`
produced identical dashboard and plugin hashes with MSVC
14.29.30133 and Windows SDK 10.0.19041.0. Both passed all 48 background
regression cases, trace replay and 306 isolated OBS 33.0.3 rendering checks.
The dashboard includes the Appearance fix. The plugin hash
matches the Phase 2.8 build.

The regression suite draws both transparency controls into memory and
checks their fill, handle, percentages and independent values. A separate
off-screen check modeled repainting only the old and new native handle
rectangles. That left stale pixels before the fix. After the fix, all
1,762 simulated moves across the six Appearance sliders matched a full
repaint, including 414 transparency moves. The check included small steps,
reversals and jumps between endpoints.

Inno Setup 6.7.3 built the unsigned installer. The
[isolated package suite](#phase-28-package-checks) passed for the refreshed payload, including
source discovery, install, simulated upgrade and rollback, removal,
reinstall and profile preservation. The ZIP and redirected test installation
both contained the approved Quick Start, About and Notices. All three files
matched the clean checkout byte for byte.

The owner's earlier live checks apply to the Phase 2.8 packages. The new
build still needs a visual check at normal display scaling. In Appearance,
drag each transparency slider slowly and then quickly from end to end.
Check for a clean circle and continuous fill in both directions, then
choose **Cancel** to leave the profile unchanged. The production installer,
physical controllers and live OBS scenes were outside this background run.

## Phase 2.8 package checks

On 2026-12-22 the owner reported no issues after completing the manual
checklist for the unsigned Windows x64 Release packages for `v0.1.0-alpha.1`.
The owner tested portable setup,
dashboard-only and full installation, same-version reinstall, removal,
profile persistence and existing OBS scenes. The checklist included demo
and physical inputs, combined and separate panels, transparency, tray
operation, restart and recording playback. Exact live OBS and Windows
versions and controller models were not recorded for this run.

The isolated package suite also passed against the pinned OBS 33.0.3
runtime. Its upgrade and rollback fixtures use inert files. A real
cross-version upgrade and a clean-machine rehearsal remain open.

After [packaging](BUILD.md#package-the-installer-and-portable-zip), use the
same PowerShell session, Visual Studio CMake and pinned OBS runtime.

```powershell
$obs = 'D:\OBS\bin\64bit'
cmake -S tests/packaging -B build/package-probe -G 'Visual Studio 16 2019' -A x64 "-DVerifiedBuild=$build"
cmake --build build/package-probe --config Release
./tests/packaging/run.ps1 -PackageDir $package -Iscc $iscc -Probe build/package-probe/Release/discovery.exe -ObsBin $obs
```

The runner verifies three checksums, the source ZIP inventory against the
release commit, the portable files and the empty plugin data directory.
It compares the license and guides in dashboard-only and full installations.
It compiles separate silent, unprivileged installers with redirected install,
plugin and shortcut destinations. These fixtures omit launch, startup
registry cleanup and Windows uninstall registration. They never execute
the production installer or dashboard. Logs stay under build/installer-test-*.

Checks cover dashboard-only and full installs, an upgrade and rollback using
distinct inert prior files, locked and replaced DLLs, partial updates,
removal and reinstall. Sentinel files exercise legacy and portable profile
preservation. LocalAppData behavior is covered separately by the storage
suite. The discovery probe uses OBS 33.0.3 to scan the isolated directories,
load the real plugin and verify the registered source name and ID. No input
is sent to OBS.

Before distributing, test the actual installer in a disposable Windows x64
environment with a standard account and separate administrator credentials.
Check elevation, original-user launch, Start menu, startup entry ownership,
Windows uninstall registration and clean removal. Repeat with real earlier
files and temporary profiles, including an existing OBS scene, then verify
motion, split views and transparency in OBS. Test custom OBS locations
separately. Back up old plugins outside discovery folders before any swap.

## Phase 2.7C.2B.2 assignment interface

The background suite in `tests/setup.inl` exercises the editor directly with
temporary INIs and in-memory controllers. It checks panel hit regions, detection
lockout and cancellation, selection conflicts, save and cancel behavior, Quick
Setup review, stale menu selections, unplugged devices and the readings used by
the live output. No desktop input is generated. Native menu interaction, real
USB hardware and live OBS preview require separate verification.

## Phase 2.7C.2B.1 controller detection

Quick Setup and the single-panel detector use the same
decoded HID reports. Detection compares axis movement with the position at
the start of listening (about one-sixth of logical travel). If a control has
no reading yet, the first valid sample establishes its baseline. Release
and press a held button again, or move a POV to a new direction.

The background tests in `tests/detection.inl` cover simulated triggers, twist,
throttle, pedals, auxiliary axes, independent sliders, both hat ranges, drift,
reserved and invalid channels, cancellation and switching detection targets.
They also check session labels, ambiguous paths, reconnects, opposite-panel
conflicts and profile preservation until Save. Session numbers identify a
connection only. Saved profiles continue to use the original device paths.

Panel-specific detection and the device list are exercised through the test
harness. The dashboard exposes the sequential wizard through Quick Setup. These tests
do not verify physical HID descriptors, USB behavior or the live dashboard.

## Phase 2.7 feature freeze

The earlier feature freeze passed 47 simulated cases and 306 isolated OBS
render checks. Both physical VKB Gladiator NXTs reported X, Y and twist
travel, simultaneous movement and button activity. A 100-second HID read
captured 2,814 left and 2,608 right reports. The background Raw Input listener
saw no movement in that test. See the [rendering comparison](#local-rendering-comparison).
Regression cases cover first-launch demo access, preserving a draft through
Quick Setup, confirming a move or swap, stale connections during confirmation,
right-only operation and distinguishing unassigned panels from lost devices.

## Phase 2.7C.2A independent assignments

The background suite uses synthetic controllers and temporary INIs. It exercises
the sequential wizard, staged per-panel changes, cancellation, swaps, duplicate
and ambiguous paths, reconnects, profile switching and failed writes. Installed
and portable tests reload left-only, right-only, dual and explicitly cleared
assignments. The existing DevicePaths field stores the two paths separated by
`|`. A lone `|` is a saved choice, while a missing key still starts Setup.

## Phase 2.7C.1 profile storage

The background regression suite uses temporary directories for both the
executable and installed settings paths. It checks fresh setup, restart,
byte-preserving migration, selected profile restoration, calibration and
mappings, installed file conflicts, deletion, failed-copy retry, missing
active profiles, portable mode, read-only warnings and preview isolation.
It does not migrate real profiles or exercise the live Windows user folder.
See [BUILD.md](BUILD.md) for the isolated release checks.

## Phase 2.6 peripheral testing

Regression checks cover delay precedence, explicit Instant, short taps, mixed
selection, modifiers and portable profiles with and without the optional CVP4
timing extension. Desktop mode exercises search, sorting, selection, bulk saves
and reloads on temporary profiles. For a live OBS check, duplicate a profile,
set Both sticks to 500 ms, then override two left buttons to 2000 ms. Hold
and release both sides together, compare expiry, then restore Use default
on the two rows. Check pulse and toggle actions retain their own behavior.

## Scope

The consumer program uses the descriptor-backed device collection in
`input.hpp`. Each Raw Input handle has independent channels, calibration,
mapping state and report membership. Data indices distinguish repeated
usages. A channel retains its collection, usage page, usage, bit width,
logical range, current value and, for axes, normalized position.
`Monitor::applyReport` processes decoded HID data in both builds. Windows
supplies those entries through HidP_GetData in production. The simulator
supplies deterministic data and timestamps offline. It never creates a
Windows controller, injects game input or publishes to the live OBS channel.

The dashboard and OBS v7 projection support two independently selectable
panels. Each carries up to six axes, a POV, action labels and a view ID.
Existing stick calibration and action settings remain in their 2.2 format.
Throttle displays use the assigned device's raw normalized axes. They do
not apply stick curves. Local profile copies and portable exports include
saved views, data-index overrides and axis inversion. Joystick-only exports
remain CVP1. Imports accept both CVP1 and files with the CVP2 layout extension. An optional CVP3 suffix records
name visibility and background transparency. Hardware names stay local.

## Build and run on x64 Windows

Use CMake 3.20+ with MSVC, the Windows SDK and PowerShell, from this directory.
The normal build leaves CV_TEST_TOOLS off. Use a separate developer build.

```powershell
cmake -S . -B build/phase26 -A x64 -DCV_TEST_TOOLS=ON
cmake --build build/phase26 --config Release
ctest --test-dir build/phase26 -C Release --output-on-failure
./tests/run.ps1
```

The optional desktop run needs a signed-in desktop and the notification
area. It briefly opens test windows, uses temporary profiles and tests
the actual Windows tray callback, pause, both output layouts, four themes,
dialogs, mapping saves, duplication, renaming, deleting a disposable profile
and switching back. It leaves Windows startup preferences alone.
The OBS check also needs the same libobs headers and import library as
the native plugin. With the headers and import library in the example locations, use the following additional steps.

```powershell
cmake -S . -B build/phase26 -DCV_TEST_TOOLS=ON "-DOBS_HEADERS=$pwd/build/obs-studio-33.0.3/libobs" "-DOBS_IMPORT_LIBRARY=$pwd/build/obs.lib"
cmake --build build/phase26 --config Release
./tests/run.ps1 -Desktop -ObsBin 'D:\OBS\bin\64bit'
```

The graphics probe runs its own test module on a dedicated shared-memory
channel. Never install CVTestSource.dll in OBS. Run one test suite at a
time. The probe checks combined and split layouts at three scales, alpha,
Orbital axes, mini-stick clamping and row placement. A failing test returns
a nonzero exit code. See reports/compatibility.json, reports/peripherals.csv
and, when requested, reports/render.log. Use -ReportDir for another directory.
The CSV records five throttle and two pedal P1 fixtures separately from physical
validation. The renderer checks 306 cases, including 45 throttle and 72 pedal cases.
The 36 assignment cases cover left-only, right-only, empty and disconnected
output across combined and separate views at three scales.
Use the same test commands after any change to HUD, bridge or mappings.
A matching family or marketing name alone is insufficient.

## Simulator

```powershell
$sim = './build/phase26/Release/CVSimulator.exe'
$pair = @('devices/vkb-left.cvdevice','devices/vkb-right.cvdevice')
& $sim replay tests/reference.trace @pair
& $sim generate build/example.trace @pair
& $sim replay build/example.trace @pair | Set-Content build/example.csv
& $sim capture "$env:LOCALAPPDATA/SimControlOverlay/ControlVisualizer.ini" build/new-capture
```

For a named or portable profile, supply its actual INI path instead.
Capture reads the two assigned VKB capabilities. It requires both to be
present with unique assignments. It omits paths and serials. Choose unused
output filenames. Capture does not record movements. Compare generated
definitions before updating the checked-in pair.

### Device definition v1

UTF-8 text with decimal integers and a quoted product string. The header
is `CVDEVICE 1 "product" VID PID topPage topUsage inputReportBytes`.
Subsequent rows each describe one channel, in this order.

```text
kind reportId dataIndex linkCollection usagePage usage bitWidth logicalMin logicalMax
```

Kinds are axis, button, hat and reserved. Indices are unique within
one device. Use 1–32 bits, increasing logical ranges and at most 4096
channels. Buttons have one bit and range 0–1. Hat directions use Generic
Desktop usage 57. Page 0 usage 0 values stay reserved. Unnamed VKB
channels 6 and 7 are deliberately excluded from generated movements.

### Trace format

Each line contains milliseconds, zero-based device slot, report ID and
zero or more space-separated dataIndex=value pairs. Slot order follows
the device arguments. Times are nondecreasing, up to 24 hours. Each
line is one report. Omitted buttons on that report are released. Omitted
values and other report IDs retain their prior state. A hat value one
above its maximum models neutral when the bit field permits it. Blank
lines and lines starting with # are ignored. Replay produces CSV rows
with raw and normalized channel values. The synthetic sweep exercises
all attached devices at matching timestamps. Use tests/reference.trace
as a starting point for hand-authored scenarios.

## Evidence and limits

Windows identified VKBsim Gladiator NXT L (231D:0201) and R (231D:0200).
Each exposes a 64-byte report, six named axes, two reserved values,
one hat and 128 button slots. Simulation exercises each advertised slot.
This does not mean 128 physical switches are installed. The reference
files do not attest to an EVO trim or firmware revision. The multi-report
fixture is synthetic and tests more than six axes, two hats, duplicate
usages and signed values. It is not a hardware profile.

Before marking a new model hardware-verified, check its actual report
descriptor and movements, live game-focus delivery, hot-plug behavior,
calibration, overlays and any firmware-specific modes. Automated tests
do not exercise the Windows sign-in process, USB transport or games.
See the [earlier resource measurements](#earlier-resource-measurements).

## P1 throttle simulations

These five .cvdevice files use artificial IDs (0, 0), report numbers,
16-bit axis ranges and button data indices for testing. They are logical
fixtures, not USB descriptors. Six example action buttons are included
for each except the TWCS, which has fourteen. Test each with generate and
replay using its definition in place of the pair above. Automatic sweeps
check independent end stops, assignment, inversion, disconnected state,
simulated movement and OBS transport. Physical control order, polarity,
detents, switches, optional add-ons and firmware remain unverified.

- [X56](https://www.logitechg.com/en-us/shop/p/x56-space-flight-vr-simulator-controller.945-000058) uses twin throttles and mini-stick X/Y in x56.cvdevice.
- [TWCS](https://eshop.thrustmaster.com/en_us/twcs-throttle.html) uses a throttle, mini-stick, rudder, antenna and hat in twcs.cvdevice.
- [Bravo](https://flyhoneycomb.com/products/bravo-throttle-quadrant) uses six configurable levers in bravo.cvdevice.
- [Boeing](https://ts.thrustmaster.com/download/accessories/Manuals/TCA_Quadrant_Boeing/TCA_Quadrant_Boeing_Edition_user_manual.pdf#page=12) uses three levers in boeing.cvdevice.
- [Airbus](https://eshop.thrustmaster.com/en_us/tca-quadrant-airbus-edition.html) uses two engine levers in airbus.cvdevice.

CVPreview.exe is an isolated developer dashboard. Run from a dedicated
directory with its own INI. The production dashboard is SimControlOverlay.exe.


## P1 pedal simulations

The [Thrustmaster TFRP manual](https://ts.thrustmaster.com/download/accessories/Manuals/TFRP/TFRP_User_Manual.pdf#page=4)
and [Logitech Pro Flight description](https://www.logitechg.com/en-us/shop/p/flight-simulator-rudder-pedals.945-000024)
inform the three-control layouts. The fixtures use artificial USB IDs, report
indices and ranges to test different channel orders and signed values.
They do not represent captured hardware descriptors. For each model the
runner checks 45 rudder and brake combinations, inversion, remapping, name
transport, disconnection and an independent VKB. The OBS probe adds
both generic views and tests backgrounds at 100% and 40% transparency
and visible device names across combined and split views.

```powershell
$sim = './build/phase26/Release/CVSimulator.exe'
$pair = @('devices/tfrp.cvdevice','devices/logitech-pedals.cvdevice')
& $sim generate build/pedals.trace @pair
& $sim replay build/pedals.trace @pair | Set-Content build/pedals.csv
```

A 10-second isolated preview of both animated pedal panels measured
0.068% CPU and 52.06 MiB working set for the dashboard. This excludes OBS.
A physical test is still required to confirm device enumeration, actual
axis order, direction, travel, simultaneous braking and reconnection.

## Local rendering comparison

On a Ryzen 7 9800X3D, an isolated helper rendered moving synthetic inputs
with 128 button slots per controller to a 960×680 software Direct2D bitmap.
Each value is the median of three Release runs with 60 warm-up frames and
1,200 measured frames per run. CPU time sums process threads.

| Workload | Median ms/frame | 95th percentile ms/frame | CPU ms/frame | Peak working set MiB |
| --- | ---: | ---: | ---: | ---: |
| Dual, baseline | 0.473 | 0.635 | 1.302 | 27.50 |
| Dual, Phase 2.7 candidate | 0.471 | 0.623 | 1.302 | 27.78 |
| Left only, baseline | 0.365 | 0.495 | 0.755 | 26.74 |
| Left only, Phase 2.7 candidate | 0.313 | 0.432 | 0.586 | 26.41 |

Dual timings were similar. The single-controller Phase 2.7 candidate skips the
unused panel where the baseline drew a disconnected indicator. These local
measurements do not establish game performance, GPU load or input latency.

## Earlier resource measurements

Compared the expanded-layout build with Phase 2.2 on the same Windows PC,
16 logical processors, two assigned VKBs, Default profile and the same
running OBS process. For each build the dashboard was open for 10 seconds
of hardware idle and 10 seconds of F3 Demo. F3 was switched off afterward.

| Process and workload | CPU before | CPU after | Working set before / after (MiB) | Private bytes before / after (MiB) |
|---|---:|---:|---:|---:|
| Dashboard idle | 0.000% | 0.000% | 52.16 / 51.06 | 61.16 / 60.88 |
| Dashboard Demo | 0.127% | 0.166% | 52.81 / 51.02 | 61.16 / 60.60 |
| Whole OBS idle scene | 0.682% | 0.574% | 206.45 / 170.55 | 223.45 / 225.18 |
| Whole OBS with Demo | 1.054% | 0.810% | 209.15 / 170.98 | 225.13 / 225.48 |

CPU is the change in process CPU time divided by elapsed time and logical
processor count. Memory is a snapshot at the end of each interval. Idle
0.000% means no measurable CPU time in that sample. One short run per
condition cannot establish a statistically significant change. The older
dashboard had been running longer. OBS figures include the entire scene
and process. No OBS plugin code changed. Demo exercises rendering and IPC.
It does not simulate HID report parsing or benchmark physical input latency,
GPU time, streaming or game frame times.

The dashboard remained below 1% CPU in Demo. Its active working set exceeded
the proposed 50 MiB target by 1.02 MiB. Minimize to release the dashboard
render target and continue publishing to OBS.
