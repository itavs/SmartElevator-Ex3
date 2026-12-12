# Live simulation GUI - Task 8C

## Scope and authority

For remote allocation, select **Remote ETD (loopback, live 1x)** for a local peer or **Remote ETD (ESP32 LAN, live 1x)** for the provisioned board. LAN mode requires the PC's private IPv4 address and the board's configured port. Start the GUI session before restarting the board. Physical LAN mode offers the optional [live trace and local report](ESP32_LIVE_TRACE.md). Both selections use the same remote endpoint and display setup, response, synchronization and failure states. The default selection remains **Compare both**. See the [physical demonstration and troubleshooting instructions](REMOTE_EXECUTION.md#physical-esp32-demonstration).

The Windows application implements the approved Qt 6 Widgets/QGraphicsView direction. The PC engine owns physical state/time; the PC scheduler owns executable stops; the portable allocator chooses a car. GUI objects render owned snapshots and send control intentions only. It is live incremental execution, not a precomputed replay. [Task 8 evidence](TASK8_IMPLEMENTATION_PLAN.md) records the checks and remaining limits; [HLD](HLD.md), [LLD](LLD.md), [Task 5](ALLOCATION_METHOD.md) and the final local contract retain their authority.

Task 8 is complete, independently reviewed and published at `1cce4d8fd76af8d2370a8badff806adb9c14e8bc`. Task 9 subsequently received separate authorization; see [TEST_STRATEGY.md](TEST_STRATEGY.md) and the current [test execution report](TEST_EXECUTION_REPORT.md). C-02/C-03 remain unresolved [Task 10 dependencies](CONTRACT_STATUS.md); the activity display and internal journal do not fulfill the external output requirement.

## Verified Windows kit and provenance

| Component | Verified selection |
|---|---|
| Compiler | `C:/msys64/ucrt64/bin/g++.exe`, MSYS2 UCRT64 GCC package 16.2.0-4; compiler reports 16.2.0, target `x86_64-w64-mingw32`. |
| ABI/runtime | x86_64 MinGW/UCRT64; shared libstdc++, libgcc SEH and libwinpthread from the same prefix. No MSVC/MINGW64/CLANG64 binary mixing. |
| Qt | `mingw-w64-ucrt-x86_64-qt6-base` 6.11.2-2, prefix `C:/msys64/ucrt64`; Widgets, Qt Test, tools and Windows platform plugin. Package build metadata records GCC 16.2.0-3 UCRT64, compatible with the existing 16.2.0-4 kit. |
| CMake | 4.3.1, under `C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/cmake/win/x64/bin`. |
| Ninja | 1.13.2, under `C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/ninja/win/x64`. |
| Qt CMake configuration | `C:/msys64/ucrt64/lib/cmake/Qt6/Qt6Config.cmake`. |
| Platform plugin | `C:/msys64/ucrt64/share/qt6/plugins/platforms/qwindows.dll`. |
| Deployment tools | `windeployqt.exe` / `windeployqt6.exe` in the same UCRT64 bin directory. Qt Creator was not found in the audit and is not required. |

Source: the established [MSYS2 UCRT64 Qt base package](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-qt6-base) and its [package/build source](https://packages.msys2.org/base/mingw-w64-qt6-base). Versions above come from the inspected signed package and installed database, not an assertion about the current latest website version.

Under the owner's conditional setup authorization, the transaction was inspected with `pacman -Si` and `pacman -Sp --needed`, downloaded/verified using `pacman -Sw --needed --noconfirm`, and installed with `pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-qt6-base`. The existing compiler and packages were not upgraded or removed. The transaction added only Qt base and these 14 dependencies (all with the `mingw-w64-ucrt-x86_64-` prefix):

| Added dependency | Version |
|---|---|
| brotli | 1.2.0-1 |
| dbus | 1.16.2-4 |
| double-conversion | 3.4.0-1 |
| freetype | 2.14.3-1 |
| glib2 | 2.90.0-1 |
| graphite2 | 1.3.15-1 |
| harfbuzz | 14.5.0-1 |
| icu | 78.3-4 |
| libjpeg-turbo | 3.2.0-1 |
| libpng | 1.6.58-1 |
| md4c | 0.6.0-1 |
| python-packaging | 26.3-1 |
| vulkan-headers | 1~1.4.357.0-1 |
| vulkan-loader | 1~1.4.357.0-1 |

The transaction downloaded approximately 51.78 MiB and added 301.97 MiB. No administrator elevation, broad upgrade, global PATH change or additional GUI framework was used. These are executed setup records, not instructions to reinstall or upgrade a working kit.

Qt libraries are linked dynamically through imported CMake targets. The package's license texts and third-party notices are retained under `C:/msys64/ucrt64/share/licenses/qt6-base/`, including `LGPL-3.0-only.txt` and `Qt-GPL-exception-1.0.txt`. Dependency packages retain their own notices. This repository does not vendor Qt/toolchain binaries or supply a redistributable installer; a future distributed package must include the applicable licensing materials and satisfy its distribution obligations. The local launch check does not certify redistribution compliance.

## Build and launch

Run from the repository root in PowerShell. These commands explicitly select the verified kit and change PATH for this shell process only:

```powershell
$cmake = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/cmake/win/x64/bin/cmake.exe'
$ctest = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/cmake/win/x64/bin/ctest.exe'
$ninja = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/ninja/win/x64/ninja.exe'
$qtPrefix = 'C:/msys64/ucrt64'
$env:PATH = "$qtPrefix/bin;$env:PATH"
& $cmake -S . -B build/qt-gui -G Ninja -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_CXX_COMPILER=$qtPrefix/bin/g++.exe" "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_PREFIX_PATH=$qtPrefix" -DSMART_ELEVATOR_BUILD_GUI=ON
& $cmake --build build/qt-gui
& $ctest --test-dir build/qt-gui --output-on-failure
./build/qt-gui/elevator_gui.exe
```

GUI builds need CMake >= 3.22; the tested version is above. `SMART_ELEVATOR_BUILD_GUI=OFF` remains the default, retaining headless CMake >= 3.20 and no Qt discovery/linking. Use a separate build directory when changing compiler or Qt kit. The optional application is `elevator_gui`; Qt Test is built only with GUI ON and BUILD_TESTING ON. CTest prepends the Qt bin directory to the Qt test's PATH and uses the offscreen platform. That automated check does not replace the real Windows launch.

CMake copies the existing public JSON example to the GUI build's `examples/` directory. The window initially selects the example under the current working directory, or falls back to `examples/` beside the executable. Browse or enter another valid configuration path. A missing platform plugin/DLL is a runtime setup failure, not a simulation result; use matching runtime files, never an arbitrary DLL from another kit.

## Inputs and controls

The initial demonstration uses the public configuration, automatic generation, 20 passengers, a 30-second horizon, 70 kg per passenger and comparison mode. Count and horizon configure the generator. Passenger weight applies to either demand source.

To replay a saved cohort, select **Import requests from CSV** in scenario settings, browse to the file and check the validated count for the selected building. Try the [public request list](../examples/requests.example.csv) with [its building](../examples/simulation-config.example.json). The request IDs, release times and floors come from the file. A validation error prevents starting that scenario. Select **Generate requests automatically** to return to the generator.

Import works with ETD, nearest-source, comparison, remote loopback and ESP32 LAN. Comparison gives both local simulators the same cohort. In a remote mode, start the listener and then connect the peer as usual. Only released requests reach the allocator. The physical trace report can contain imported identifiers and trip data; keep private scenarios and their reports local. [Input validation](REQUEST_GENERATOR.md#external-request-csv-input)

The validated count refers to a snapshot of the CSV and the selected building configuration. If either file is edited on disk, browse to the CSV again to reload. Changing the selected file, configuration or allocation mode triggers a new check before the run can start.

| Control | Meaning |
|---|---|
| Configuration | Load the final-contract SimulationConfig through the existing validated PC decoder. The full configuration/seed reaches each allocator before Requests. |
| Original requests | Explicit count, 0-5,000 for this GUI. |
| Horizon | Explicit decimal seconds parsed with the Task 7 exact millisecond convention. Existing generator domain rules apply. |
| Each passenger | Explicit fixed run weight, 0.01-1,000,000 kg with two decimal places; excessive physical weight yields an incomplete/infeasible result rather than a fabricated completion. |
| Allocation | Queue-aware ETD, nearest eligible source, or independent side-by-side runs of both. |
| Start | Prepare fresh worker-owned sessions and begin live execution; no completed trace is precomputed for animation. |
| Pause | Stop further causal steps and freeze the presentation cursor. The physical clock remains at the last committed boundary. |
| Single step | Pause, then commit one complete coordinator action per selected nonterminal policy. A fact includes journal, registry and necessary follow-up work; a release includes allocation, accepted plan and refresh. Equal-time facts can leave the displayed time unchanged. |
| Resume | Continue the same sessions without replaying completed facts. |
| Playback | 0.25x, 1x, 4x, 20x or 200x target wall-clock pacing. It never scales physical durations, changes random draws or reorders facts. Work may lag the target under load. |
| Stop | Cancel at the last committed boundary. Preserve current evidence and incomplete passengers; no invented exit or destination event. |
| Reset | Discard the displayed run, cancel old sessions and start a fresh generation of state when requested. Late frames from the old generation cannot overwrite it. |

Open **Scenario settings** to edit the JSON path, passenger count, horizon or weight before starting. During a run the scenario is locked. Local playback changes take effect immediately. Both remote modes display a locked **1x** and restore the previous local speed when selected back. Stop retains the current results. Reset, selecting a different allocation mode, or starting a new run clears the displayed session.

For a physical demonstration, choose **Remote ETD (ESP32 LAN, live 1x)**, enter the PC's private IPv4 address and the provisioned port, then select **Start listening** before restarting the provisioned board. Wait for configuration and initial observations. The latest remote decision appears after the PC receives a validated reply. The mode label identifies the selected connection path. Physical peer identity requires independent evidence. A connection or session failure appears in the status area; the run stays in remote mode.

## Reading the display

Each policy has a building view and four KPI cards. Compare both shows independent buildings side by side. Selecting one policy or a remote endpoint gives its building the entire width. Each car shows its direction or service phase, reported floor, onboard count, mass, entry reservation and the first three scheduled stops with the total queue length. Hover over a shaft for its configured service floors. The last assigned car has an outline, a circle at the pickup floor and a diamond at the destination. The decision below the shafts names the Request, car and both floors. The markers remain visible after completion as a record of the last assignment.

Car position and door opening follow the existing motion segment and service-phase bounds. The presentation cursor can lie between two committed facts. The virtual-time and score cards use the committed clock. Open doorways show up to four onboard silhouettes; the numeric occupancy gives the exact count. Boarding, destination completion and physical exit retain their separate journal entries.

The scene uses at most 32 sampled floor labels, fewer when needed for readability. It does not allocate per possible floor. Drag to pan and Ctrl+wheel to zoom (bounded range); resize rebuilds the overview without touching simulation. More than two cars are supported, with horizontal navigation for wide fleets. Long service-floor descriptions are abbreviated with a tooltip. Extremely large floor ranges compress nearby floors: this is an overview, not a detailed million-floor explorer.

Passengers shows completed destinations over original passengers. Hover over the value for released and pending originals, failed attempts and pending retries. The remaining cards show actual stops, committed virtual time and the original-call-to-destination sum. A value labeled **partial** covers only completed destinations. A full total requires evidence for the entire original cohort. Physical exit can still be pending after the measured destination event.

Comparison runs share originals, configuration, explicit weight, private original-passenger draws and approved physical policies, but own separate mutable state. The displayed `nearest - ETD` difference appears only when both full objectives exist. It is one scenario under append-only pair scheduling, not proof ETD always wins or achieves a global optimum. The allocator's predicted queues remain distinct from the PC executable schedule.

The activity journal displays the latest 64 evidence records for the selected policy, newest first. Switch journals in comparison mode to follow either clock independently. A floor appears for a physical event. The latest assignment is read from the full run journal and stays available after its row leaves the recent view. The external CSV format is unchanged.

## Worker safety and deterministic results

One Qt worker thread serializes both independent sessions. A 16 ms timer requests up to 64 complete actions per policy per tick; the GUI polls a mutex-protected two-slot latest-frame mailbox approximately every 30 ms. Owned immutable snapshots, generation/serial guards and immutable terminal results prevent borrowed mutable views and unbounded pending frame signals. Rendering can coalesce frames; it cannot drop physical facts. Pause, controls, resize, minimizing or a slow GUI do not become the physical clock.

Closing the window requests thread interruption, stops/cancels work, then quits and joins the worker. No detached worker survives the window. Shutdown is tested while active and paused, after cancellation, completion and an input error. Preparation and an individual bounded action are not forcibly interrupted mid-mutation; no hard real-time shutdown guarantee is claimed.

Native Windows Qt threads can start with a different floating-point environment from the C++ CRT main thread. Worker initialization explicitly matches the captured caller environment. A strict regression test exposed and verified the correction of a last-bit objective discrepancy; no scoring formula changed. Cross-toolchain/ESP32 bit identity remains unverified.

## Executed verification and local deployment

On the verified kit, clean Debug builds passed 15/15 headless and 16/16 GUI CTest entries. A separate clean headless build with `-D_GLIBCXX_DEBUG -D_GLIBCXX_ASSERTIONS` passed 15/15; it was not linked to Qt's different container ABI. Incremental tests made 6,211 assertions; snapshot tests made 1,126. Qt Test has three functional slots plus init/cleanup, all passing. Full-trace comparisons cover both policies through actual worker execution with pause/step/resume, speed change, resize, minimize and a 200 ms blocked GUI event loop. Additional checks cover invalid input, empty/infeasible cohorts, repeated reset, cancellation, active/paused closure and eight cars over a sparse/negative million-floor overview. These are routine Task 8 verification, not the Task 9 testing-strategy deliverable.

The pre-refactor 8B example and the incremental/full/GUI results agree exactly on event/lifecycle traces and totals:

| Policy | Original destinations / physical exits | Actual stops | Total original-call-to-destination (s) |
|---|---|---|---|
| ETD | 20 / 20 | 40 | 1224.5798534073192 |
| Nearest source | 20 / 20 | 40 | 1451.8569231836666 |

The independent-review follow-up makes the numeric fingerprint gate toolchain-aware; see the [test-portability and x87 evidence](TASK8_IMPLEMENTATION_PLAN.md#independent-review-follow-up-trace-portability-and-x87-diagnostic). Windows numeric goldens remain strict on the verified kit. Every platform retains discrete baseline references, direct lifecycle/evaluation audits and exact full-versus-incremental trace comparisons within its own build. Updated counts are 13,184 assertions on the Windows numeric profile and 13,178 on the portable profile. Windows headless 15/15, GUI-enabled 16/16 and actual local WSL Linux GCC 15.2 headless 15/15 pass. Separate 8B/8C exports produce byte-identical complete traces within each tested toolchain. Cross-runtime bit identity of sampled private latent values is not promised; no timing tolerance was widened. Forced x87 excess-precision chronology remains an unresolved, pre-existing diagnostic limitation; it is not the approved Windows build or a supported workaround. The follow-up changes no GUI/runtime code and does not claim another manual desktop/sanitizer/ESP32 test.

Actual Windows interaction separately verified start, pause, single-step, resume, speed changes, reset, repeated runs, an invalid horizon, cancellation with pending originals, final comparison and closing while active. Original screenshots were saved locally in ignored `build/screenshots/`: `gui-running.png`, `gui-paused.png`, `gui-cancelled.png` and `gui-comparison.png`. They are actual application captures, not mockups; they are not public repository assets.

For a local deployment experiment, the executable/example were copied into ignored `build/gui-deployed/`, followed by:

```powershell
C:/msys64/ucrt64/bin/windeployqt6.exe --release --compiler-runtime --no-translations --dir build/gui-deployed build/gui-deployed/elevator_gui.exe
```

On this MSYS2 kit, windeployqt alone did not copy the complete compiler/non-Qt dependency closure. PE imports were inspected recursively with the kit's objdump; missing non-system DLLs were copied only from the same UCRT64 prefix, including compiler runtime, ICU and other Qt dependencies. No unresolved non-system imports remained. With process PATH containing only Windows system directories, the deployed window actually launched and completed the same two-policy comparison. Module inspection confirmed application-local Qt, ICU, compiler runtime and `platforms/qwindows.dll`.

windeployqt reported absent translation catalog metadata (English UI; translations disabled) and missing optional DXC DLLs. The Widgets view does not require those Direct3D 12 features for the observed launch. Default deployment also includes optional Qt plugins/dependencies that the application itself does not use. The folder is an ignored local experiment, not a committed/signed installer or a clean-machine compatibility test. No global plugin environment or system DLL path was modified.

## Remaining limitations

- Supported GUI count/fleet/input and existing physical numeric/evidence budgets are explicit admission limits, not external schema restrictions. A failed/incomplete run cannot supply a misleading complete-cohort objective.
- Snapshot/evaluation projection scans retained records. Frame/graphics counts are bounded, but no constant-time, fixed-heap, FPS or soak-test guarantee is claimed. Actual exhausted-heap injection was not performed.
- No Task 8C ASan/UBSan run is claimed: the existing MinGW kit lacks the required sanitizer runtimes. No additional diagnostic toolchain was installed.
- Actual Windows verification used the local screen/kit. Alternative compilers, high-DPI/multiple-monitor layouts, clean-machine deployment and redistribution packaging remain unverified.
- Append-only scheduling intentionally limits ride sharing; no physical or allocation policy was changed to improve the visual comparison.
- The [CLI CSV exporter](OUTPUT_CSV.md) explicitly rejects unrepresentable runs. The optional [physical trace window](ESP32_LIVE_TRACE.md) produces a separate diagnostic report.
