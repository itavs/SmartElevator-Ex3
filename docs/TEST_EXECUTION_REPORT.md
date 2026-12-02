# Task 9 - Host verification and test inventory

## 1. Session and scope

Session **T9-S01**, 2026-12-02, Asia/Jerusalem. Runtime/test source baseline: `1cce4d8fd76af8d2370a8badff806adb9c14e8bc`. Repository root/branch, fetch, local/remote equality, 0/0 ahead/behind and clean staging/worktree were verified before work. Tasks 1-8 were already reviewed and published. Task 9 changes documentation only; the documentation commit is identified by Git history rather than a self-referential SHA in this report.

This is actual existing-test evidence and an assertion-based inventory supporting [TEST_STRATEGY.md](TEST_STRATEGY.md), not a claim of complete code coverage or hardware/output implementation. The private two-page PDF was reread for Task 9, and the final local contract, required design/implementation documents, CMake registration, all test sources/helpers and relevant production boundaries were reviewed. The contract hash remains `A192DF9DD574933C2A4F8D391A2A308B2BF651C3B3C6C068A1ADCB9FA049B032`; the original is unchanged and ignored. No source/schema/lecture material is reproduced here.

## 2. Environment and reproduction commands

| Item | Actual selection |
|---|---|
| OS/compiler | Windows 11, MSYS2 UCRT64 GCC package 16.2.0-4, compiler 16.2.0, target x86_64-w64-mingw32; C++17 Debug, normal floating environment. |
| Build tools | CMake 4.3.1; Ninja 1.13.2, existing CLion-bundled executables selected explicitly below. |
| GUI | Existing UCRT64 Qt base 6.11.2-2, Qt runtime/Test 6.11.2, Qt 6 Widgets/QGraphicsView; no installation/upgrade. |
| JSON | Existing vendored parser in the PC decoder; not a new dependency in allocation_core. |
| Coverage/diagnostics | gcov 16.2 available; no coverage instrumentation or new sanitizer run. Line/branch/path coverage: **Not measured.** |
| Build directories | `build/task9-headless` and `build/task9-gui` were fresh directories for this session. GUI OFF/ON explicitly selected; BUILD_TESTING ON. |

From the repository root in PowerShell (PATH change is process-local):

```powershell
$cmake = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/cmake/win/x64/bin/cmake.exe'
$ctest = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/cmake/win/x64/bin/ctest.exe'
$ninja = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/ninja/win/x64/ninja.exe'
$qtPrefix = 'C:/msys64/ucrt64'
$env:PATH = "$qtPrefix/bin;$env:PATH"
& $cmake -S . -B build/task9-headless -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DSMART_ELEVATOR_BUILD_GUI=OFF "-DCMAKE_CXX_COMPILER=$qtPrefix/bin/g++.exe" "-DCMAKE_MAKE_PROGRAM=$ninja"
& $cmake --build build/task9-headless
& $ctest --test-dir build/task9-headless --output-on-failure
& $cmake -S . -B build/task9-gui -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DSMART_ELEVATOR_BUILD_GUI=ON "-DCMAKE_CXX_COMPILER=$qtPrefix/bin/g++.exe" "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_PREFIX_PATH=$qtPrefix"
& $cmake --build build/task9-gui
& $ctest --test-dir build/task9-gui --output-on-failure
./build/task9-headless/simulate.exe examples/simulation-config.example.json 20 30 70 both
./build/task9-headless/incremental_tests.exe examples/simulation-config.example.json
./build/task9-headless/incremental_tests.exe examples/simulation-config.example.json --portable
./build/task9-gui/qt_gui_tests.exe -platform offscreen -o build/task9-gui/task9-qt-detail.txt,txt
& $ctest --test-dir build/task9-headless --show-only=json-v1
& $ctest --test-dir build/task9-gui --show-only=json-v1
```

Inspect each native command's exit status and stop on failure before proceeding; the block is a reproducible command list, not a wrapper that automatically enforces every gate. On another kit, select its explicit compatible paths and use a new build directory. Headless CMake minimum is 3.20; optional GUI requires 3.22 or newer. The listed verified versions do not imply arbitrary-toolchain or ESP32 conformance.

## 3. Executed evidence register

Artifact paths are repository-relative local evidence locations under ignored build directories, not tracked/public links promised to exist in a clone. CTest also retains `Testing/Temporary/LastTest.log`. Build configuration and exact registered commands are recoverable from CMakeCache, build files and the saved inventory JSON. No generated log/binary/screenshot is committed.

| Evidence | Command / expected oracle | Actual result | Local artifact / reproducibility scope |
|---|---|---|---|
| EV-01 | Git/source/CMake/contract review: exact baseline and boundaries; compare all current registrations/assertions | PASS: clean synchronized main at baseline; no conflicting new requirement adopted; GUI option OFF is independent of Qt discovery | Git history, CMakeLists.txt and source/assertion references below; document review, not a software test. |
| EV-02 | Fresh headless configure/build, then CTest: all 15 registered entries succeed | PASS: configure/build exit 0, 15/15 tests, zero failures | `build/task9-headless/task9-ctest.txt`, `Testing/Temporary/LastTest.log`; exact rerun depends on same declared environment/input. |
| EV-03 | Fresh matching-kit GUI configure/build and all 16 entries; explicit Qt Test detailed run | PASS: 16/16; three functional Qt slots plus init/cleanup = five passes, no failures/skips | `build/task9-gui/task9-ctest.txt`, `task9-qt-detail.txt`, `Testing/Temporary/LastTest.log`; offscreen worker/control evidence, not a new manual visual session. |
| EV-04 | Public example, seed 73129/count 20/horizon 30 s/weight 70 kg/both; match original totals, destinations/exits/stops | PASS: ETD 1224.5798534073192 s; nearest 1451.8569231836666 s; each 20 destinations, 20 exits, 40 stops and no failed pickups | `build/task9-headless/example.txt`; actual CLI output, with independent literal fixture comparison and Windows numeric/Qt trace checks. |
| EV-05 | Existing incremental test default and --portable: expected profile, strict traces, discrete/audit checks | PASS: verified Windows profile enforces six numeric goldens and six discrete references; 13,184 assertions. Portable path retains all discrete/lifecycle/equivalence checks; 13,178 assertions | `build/task9-headless/trace-profile.txt`, `trace-portable.txt`; no fallback/epsilon widening. No new deliberately corrupted test executables were built here; existing configuration mutations ran under EV-02. |
| EV-06 | Documentation/static verification: sources, matrix/inventory coverage, links/anchors, tables/fences, whitespace, immutable official work order and safe Git diff | PASS at Task 9 closure; no runtime/test/schema edits or generated/private staged files | Strategy/report and reviewed Git diff; temporary validation artifacts ignored. This is document verification, not CTest. |
| EV-07 | CTest JSON inventory: exactly 15 headless names and one GUI-only addition | PASS: registration matches all rows below; no existing test added/removed/renamed | `build/task9-headless/task9-inventory.json`, `build/task9-gui/task9-inventory.json`; executable inventory, not code coverage. |

EV-H1 (historical, not reverified in T9-S01): Task 8C real Windows smoke/application/control screenshots and local deployed-folder launch, with matching local plugin/runtime module paths. Owner subsequently reviewed original running/paused/cancelled captures. No clean-machine installer or new native visual session is claimed.

EV-H2 (historical, not reverified in T9-S01): actual local Ubuntu WSL GCC 15.2 / CMake 4.2.3 15/15 and exact same-toolchain 8B/8C export comparisons; four deliberate negative-control regressions rejected; forced-x87 defect reproduced in both versions. Owner-side GCC 14.2/Linux sanitizer review is separate supplied evidence. Neither is relabeled as Task 9 local execution. See the [Task 8 numerical follow-up](TASK8_IMPLEMENTATION_PLAN.md#independent-review-follow-up-trace-portability-and-x87-diagnostic).

## 4. Complete current CTest/assertion inventory

H = clean headless run, G = clean GUI-enabled run in T9-S01. PASS denotes executed assertions for their fixtures, not exhaustive requirement satisfaction. The first 15 tests are registered in both builds; qt_gui_tests is GUI-only. Test support helpers are [simulation_test_support.hpp](../tests/simulation_test_support.hpp), [simulation_trace.hpp](../tests/simulation_trace.hpp) and [trace_regression.hpp](../tests/trace_regression.hpp); they are not separate CTest registrations.

| Exact CTest name | Source / fixture | Actual assertions and main scope | Coverage limit | Task 9 execution |
|---|---|---|---|---|
| snapshot_tests | [snapshot_tests.cpp](../tests/snapshot_tests.cpp), one car/two equal-time originals and huge floor range | Owned old copies, original/released counts, phase/reservation exposure, bounded labels/stops/recent records, interpolation endpoints/current position, authoritative evaluation, monotonic sequence, 1,000 latest-slot publications, stale serial/generation rejection | Bounds are not measured heap ceiling or thread-race proof | H PASS / G PASS |
| incremental_tests | [incremental_tests.cpp](../tests/incremental_tests.cpp), six fixtures and helpers above | Original Windows numeric profile plus discrete references, direct chronology/lifecycle/evaluation audits; full/batched 1/7/64 exact traces; pause/step controls; terminal/result-once, cancel-before-release/during-exit and owned inputs | Profile-specific numbers; finite fixtures/hash collision limits; not forced-x87 support | H PASS / G PASS; default/portable separately PASS |
| simulation_run_tests | [simulation_run_tests.cpp](../tests/simulation_run_tests.cpp), analytic and 30 generated-seed fixtures | Single-trip 7/8/9 s and two-trip 24.5 s; equal-time release, empty/quiescent/infeasible, retained pending response under evidence/plan failure, retry opportunity/identity/collision, original clocks/cohort, cutoff and error domains, future suffix, identical repeated traces/private draws and stop counts | Generated family is 30 seeds, not all scenarios; source review complements P-02 integration claims | H PASS / G PASS |
| physical_demo | [simulate.cpp](../tools/simulate.cpp), public example 20/30/70/both | Successful actual physical CLI execution and printed outcomes/metrics; EV-04 checks literal expected values separately | CTest itself primarily checks process success; not an independent mathematical reference | H PASS / G PASS |
| simulation_cli_reproducibility | [simulation_cli_test.cmake](../tests/simulation_cli_test.cmake) | Two processes produce identical console text and both 20/20 exits/40 stops; invalid weight exits 2; infeasible run exits 1, prints INCOMPLETE and no full total | Captured console digest is reported, not pinned universally across runtimes; no external output.csv assertion | H PASS / G PASS |
| physical_simulation_tests | [physical_simulation_tests.cpp](../tests/physical_simulation_tests.cpp) | Empty stationary initial state, travel/positions, sparse/negative/descending observations, door/boarding/exit/reservation, zero-duration progression, actual/repeated stops, active-leg append, rejected-plan atomicity/revision, person/weight stress, exit-first equal-time rule | Overlapping stress plan directly exercises engine capability and does not replace approved append-pair scheduling | H PASS / G PASS |
| simulation_values_tests | [simulation_values_tests.cpp](../tests/simulation_values_tests.cpp) | Run-setting/time errors, stable original latent/seed association and independent numeric reference, clamp/std=0, immutable registry assignment/lifecycle, duplicate physical evidence rejection, actual observation cutoffs/ASSIGN receipt, incomplete-audit suppression and journal cap | Synthetic evidence unit fixture; no remote latency, exhausted-heap or general distribution-fit test | H PASS / G PASS |
| allocation_integration_tests | [allocation_integration_tests.cpp](../tests/allocation_integration_tests.cpp) | Actual local initialization/readiness, one pending adapter response/poll/replay/conflict, fresh-report gates, canonical one-row source exposure/immutable cohort, empty/exhausted/regressed release, future-suffix/seed fixtures and whole-cohort invalid/resource rejection | Queue observations are synthetic; cannot alone certify physical scheduler acceptance/P-02 capture origin | H PASS / G PASS |
| allocation_harness | [allocation_harness.cpp](../tools/allocation_harness.cpp), generated pair and controlled queue fixture | Config/generator/source/adapter linkage, individual release, fixed replay/conflict, refreshed state and ETD B versus nearest A | Explicitly NONPHYSICAL: no stop, pickup, accepted physical plan or actual completion evidence | H PASS / G PASS |
| allocation_tests | [allocation_tests.cpp](../tests/allocation_tests.cpp) | Initialization/refresh/fault gates; queue-aware and destination/speed choices; exact/near ties; capacity-risk/unknown dimensions; shadow absorption on fresh equal-time reports; repeated/shared/disappeared stops retain history; replay/conflict; typed numeric/resource/unsupported failures without fallback/orphan shadow | Named deterministic fixtures, not performance/global-optimum proof; stale-regression checks do not exhaust valid-delay scenarios | H PASS / G PASS |
| allocation_values_tests | [allocation_values_tests.cpp](../tests/allocation_values_tests.cpp) | Result/void alternatives, zero/triangular/trapezoidal threshold travel, clamped-normal expectations, invalid/nonfinite/overflow costs, generated-time bridge boundary, UTF-8/order helpers | Formula tolerance 1e-12 is local; no proof of ESP32 math/library parity | H PASS / G PASS |
| config_tests | [config_tests.cpp](../tests/config_tests.cpp), mutations of public example | Required/closed/type/enum/optional/duplicate-key checks; range/list/subset/initial/lobby/boarding relations; exact huge/integral seed lexemes; invalid text/resource/file cases | No general Draft 2020-12 engine or IANA database conformance; implementation admits an explicit finite domain | H PASS / G PASS |
| generator_tests | [generator_tests.cpp](../tests/generator_tests.cpp) | Exact six-row golden; same/different tested seeds, sparse-service validity, 0/1/1,000 originals, equal-time IDs, horizon/count bounds, huge ranges, malformed rows/UTF-8, escaped quoted ID, failed stream and locale independence | Fixed demand protocol, not statistical realism or a guarantee every seed pair differs | H PASS / G PASS |
| generator_boundary | [generator_boundary.cpp](../tests/generator_boundary.cpp) | Minimal typed sparse-floor generator executable returns two rows with no PC JSON/Qt linkage | Narrow generator boundary smoke; does not itself prove allocation_core or ESP32 behavior | H PASS / G PASS |
| cli_reproducibility | [cli_test.cmake](../tests/cli_test.cmake), 200 originals/1.003 s | Separate CLI outputs byte-identical, overwrite refusal leaves prior hash, invalid demand creates no file, zero cohort exact header | requests.csv only; no arbitrary CSV importer, output.csv writer or every-stop coverage | H PASS / G PASS |
| qt_gui_tests | [qt_gui_tests.cpp](../tests/qt_gui_tests.cpp), three functional slots | controlsAndComparison: pause/step/speed/resize/minimize/200 ms stall and exact full traces/totals, reset/empty/infeasible/missing path. cancellationResetAndShutdown: cancel, repeated reset, 5,000-original active close and paused close. manyElevatorsAndHugeFloorRange: eight cars, -2..1,000,000, bounded labels | Offscreen; no new native appearance/FPS/clean-machine test. Large-range fixture has zero demand. Qt init/cleanup also pass but are not independent functional scenarios | H NOT APPLICABLE (GUI OFF) / G PASS |

All 16 registrations have been inspected against actual source assertions and executed where applicable. The 15 common entries run twice in the two build configurations; this is not 31 independent behaviors or numerical coverage. No line, branch or path percentage was measured. Future SC-O/SC-H/SC-R scenarios are not registered tests and are not counted as passing.

## 5. Current results, deviations and gaps

The example totals equal the original published reference exactly in this verified environment. Full/incremental/Qt traces are checked within the same compiled environment, and both policies retain identical original passenger/private inputs. No simulation/GUI policy was changed to obtain those values. The portable test path is also executed on Windows here; no new Linux run is implied by that flag.

No current supported-mode CTest failure occurred. Known unresolved gaps remain: C-02/C-03 external output compatibility; unimplemented remote/ESP32 readiness, transport and resources; forced-x87 chronology; actual OOM/race/soak/FPS checks; generic valid-delayed observation ranking and cancellation-at-a-specific-motion-phase assertions; new native/high-DPI/clean-machine installer observation; third-party/embedded numeric interoperability. The strategy catalogs their planned or blocked verification without changing existing conventions.

Historical evidence supports prior Task 8 completion/publication; it does not turn these gaps into successes. Runtime/test sources and external contract remain unchanged for Task 9. Existing generated logs, original screenshots and private sources stay outside Git. Owner independent strategy review and authorization to publish the documentation are the next gates; Tasks 10-12 have not begun.
