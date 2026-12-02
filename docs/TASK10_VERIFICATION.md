# Task 10 - Export verification evidence

## Session and scope

2026-12-02, Windows 11, Asia/Jerusalem. Published parent/source baseline: `91448fce378ce8178659790733b80d1475161f80`; Task 10 local changes are identified by the subsequent commit history. Root, branch main, clean staging/worktree and equality with origin/main were checked and fetch succeeded before implementation. No push is authorized.

The [owner-approved project interpretation](OUTPUT_CSV.md) is implemented separately from simulation: accept completely truthful representable runs, explicitly reject unsupported outcomes. This is not a lecturer-authored contract extension. The final private contract hash remains `A192DF9DD574933C2A4F8D391A2A308B2BF651C3B3C6C068A1ADCB9FA049B032`. Original PDF/contract/lecture material stays private and ignored. No allocation-core, physical engine, coordinator, registry, generator, GUI, original tests or approved A/H/D/P/B policy was changed.

## Actual environment and reproduction

Existing matching Windows MSYS2 UCRT64 GCC 16.2.0-4/compiler 16.2.0, Qt base 6.11.2-2/runtime 6.11.2, CLion-bundled CMake 4.3.1/Ninja 1.13.2; C++17 Debug. No dependency installation or upgrade. Fresh build directories were `build/task10-headless` and `build/task10-gui`. PowerShell commands from repository root:

```powershell
$cmake = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/cmake/win/x64/bin/cmake.exe'
$ctest = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/cmake/win/x64/bin/ctest.exe'
$ninja = 'C:/Program Files/JetBrains/CLion 2026.2.4.1/bin/ninja/win/x64/ninja.exe'
$env:PATH = "C:/msys64/ucrt64/bin;$env:PATH"
& $cmake -S . -B build/task10-headless -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DSMART_ELEVATOR_BUILD_GUI=OFF -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe "-DCMAKE_MAKE_PROGRAM=$ninja"
& $cmake --build build/task10-headless
& $ctest --test-dir build/task10-headless --output-on-failure
& $cmake -S . -B build/task10-gui -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DSMART_ELEVATOR_BUILD_GUI=ON -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe "-DCMAKE_MAKE_PROGRAM=$ninja"
& $cmake --build build/task10-gui
& $ctest --test-dir build/task10-gui --output-on-failure
./build/task10-headless/output_csv_tests.exe build/task10-headless
./build/task10-headless/simulate.exe examples/simulation-config.example.json 20 30 70 both
./build/task10-headless/incremental_tests.exe examples/simulation-config.example.json --portable
```

Inspect each exit code; stop on any failure. Each build retains ignored `Testing/Temporary/LastTest.log`. Independent source review can reproduce these commands against the committed tree. No generated logs, executables, temporary CSV or screenshots are committed. The [Task 9 report](TEST_EXECUTION_REPORT.md) remains the unchanged historical T9-S01 record, not the current test inventory.

## Executed checks and oracles

| Check | Actual result / bounded claim |
|---|---|
| Fresh headless build and CTest | PASS, 17/17: all original 15 registrations plus output_csv_tests and output_cli_tests. |
| Fresh Qt-enabled build and CTest | PASS, 18/18: all original 16 registrations plus the two output entries. Offscreen Qt Test, not a new native visual session. |
| output_csv_tests | PASS, 216 assertions: analytic single trip, multiple originals/cars, three rows each, exact header/IDs/floors/door times, stable ordering/equal-time rank, empty cohort, repeatability and CSV UTF-8/quote/comma/CR/LF round trip. |
| Rejected outcomes | PASS: actual failed pickup/retry fixture, infeasible weight, cutoff before service and after destination/before exit, cancellation before/after actual pickup, unresolved Response and inconsistent complete-cohort score. No successful CSV for these cases. |
| Evidence integrity | PASS: wrong stop floor/door floor/elevator, missing actual stop/creation/journal, duplicated pickup and extra uncovered visit are rejected using edited copies of real engine evidence, not invented success rows. |
| I/O | PASS: real complete publication; existing file byte-preserved; missing parent/directory target rejected; no final file on ineligible run; temporary staging cleanup after success/publication failure; forced stream short-write failure and exception mode plus flush failure through the shared writer. |
| output_cli_tests | PASS: two independent 20-passenger ETD exports are byte-identical, 61 records including exact header; existing file preserved even when another policy is requested; infeasible export returns 2 with diagnostic/no final file; ambiguous both-policy destination rejected. |
| Existing physical demonstration | PASS unchanged: ETD total 1224.5798534073192 s, end 144.50008138429274; nearest total 1451.8569231836666 s, end 185.39134102574442. Each has 20 destinations, 20 exits, 40 stops and zero failed pickups. These are regression observations, not universal performance requirements. |
| Existing portable incremental path | PASS, 13,178 assertions; six discrete references, lifecycle/evaluation audits and strict same-build full/incremental equivalence. Default Windows numeric reference checks also run under CTest. |
| Additional example/schema checks | Both policies exported to separate ignored destinations, each with 60 data rows. Direct checks against the extracted flat OutputCsvRow definition passed for exact header/property order, required fields, integer/numeric constraints, minimum time and enum values. The Python jsonschema package was unavailable (ModuleNotFoundError); nothing was installed and no general Draft 2020-12 validation pass is claimed. |
| Documentation and preservation checks | PASS: local links/anchors, 35 Markdown tables, balanced fences, final newlines/whitespace and publication scan across all 16 changed/new files; original 12 official task descriptions/order, physical/allocation/GUI/model/policy sources and private contract unchanged. |

The single-trip expected CSV is independently literal-checked in the test (source-door 1 s, destination 7 s, physical exit 8 s, final closure 9 s):

```csv
request_id,time_s,src,dst,elevator_id,event,floor
"R",0,0,2,"A",ASSIGN,0
"R",1,0,2,"A",PICKUP,0
"R",7,0,2,"A",DROPOFF,2
```

Fixtures are test assumptions, not universal contract defaults. The cancellation test asserts that pickup was respectively absent/present before checking rejection. The actual retry fixture preserves more attempts than original passengers and is rejected, without erasing its internal result. The mutation tests check detection, not malicious-journal authentication or exhaustive fault coverage.

## Coverage alignment and limitations

SC-O1/O2 now have executed successful-format/timestamp checks. SC-O3/O6 are PARTIAL for the broader external-coverage problem: accepted runs have complete stop/row reconciliation, and unsupported runs are rejected. SC-O4/O5 verify explicit rejection under the owner-approved scope, not representation of failed/incomplete outcomes. The updated strategy matrix has 19 VERIFIED, nine PARTIAL and four PLANNED scoped families; no numerical line/branch/path percentage is claimed: **Not measured.**

No actual disk-full, close-failure, power-loss, exhausted-heap, cleanup-permission or concurrent cross-process publication stress campaign was run. The shared write/flush error path is fault-injected with a failing stream; real invalid/existing-target publication and cleanup are tested. Atomic no-replace hard-link publication is verified on this host filesystem, not every filesystem/network share. No Windows installer/high-DPI or new WSL/sanitizer session is claimed. The prior forced-x87 chronology limitation, clean-machine deployment and hardware/resource/timing gaps remain documented.

Task 10 is ready for independent review at its local implementation/verification gate under the approved restrictive policy. Wider C-02/C-03 failure representation is not solved, and internal evidence alone is not external output coverage. Tasks 11/12 have not started. Publication requires separate approval; no additional external schema, event, metadata or alternate output is introduced.
