# Task 11 - ESP32 integration implementation record

## 1. Status, scope and authority

Tasks 1-10 are independently reviewed and published at `5812a67d498007a28f66a7efa9f79fb632875717`. Task 11A readiness review is complete. **Task 11B is locally implemented and compile-verified**, pending independent owner review and separate publication approval. **Official Task 11 is IN PROGRESS, not complete. Task 12 has not started.** No device execution is claimed.

The private PDF page 2 Task 11 requires allocation on an ESP and actual BLE/WiFi communication with the PC simulator. The final private class contract remains authoritative and unchanged. [HLD](HLD.md), [LLD](LLD.md), [allocation design](ALLOCATION_METHOD.md), [Task 2](OPTIMIZATION_PROBLEM.md), [contract record](CONTRACT_STATUS.md) and [testing strategy](TEST_STRATEGY.md) govern behavior. Older status statements in those historical reviews do not reverse subsequent owner approvals.

Owner-approved Task 11B choices: ESP32-S3; ESP32-S3-DevKitC-1-N8R8 reference board; ESP-IDF **v5.5.6**; Windows host; C++17; initially enabled exceptions; reuse the existing core. The compile target does not identify actual owned hardware. No Wi-Fi/TCP/BLE, transport envelope, remote endpoint, PC timing change, provisioning, firewall rule or flashing is implemented/authorized in this milestone.

Preserve A-01 through A-05, H-01 through H-04/Architecture A, D-01 through D-05/P-01 through P-08 and B policies. PC retains physics, virtual time, executable stop scheduling, original passengers/retries, journal, evaluation and CSV. The embedded core only owns allocation and permitted predictions. Full configuration/seed is supplied before Requests; future demand is neither embedded as a live scenario nor reconstructed from seed.

## 2. Verified installation and isolation

The exact official [v5.5.6 release](https://github.com/espressif/esp-idf/releases/tag/v5.5.6) was verified before installation. SDK Git commit: `880a203ae603d08a94d06aa01e0d6761958e5e9e`. The official source was cloned with its pinned submodules. The selected release's own tools manifest and core Python constraints were used; no substitute IDF version was selected.

Paths below expand under the current Windows user profile; no personal absolute paths are published:

| Item | Actual installed selection / path relative to USERPROFILE |
|---|---|
| SDK | `esp/esp-idf-v5.5.6`; `idf.py --version` reports ESP-IDF v5.5.6. |
| Isolated tools root | `esp/tools-v5.5.6`, set through process-local IDF_TOOLS_PATH. |
| Target C++ compiler | `esp/tools-v5.5.6/tools/xtensa-esp-elf/esp-14.2.0_20260121/xtensa-esp-elf/bin/xtensa-esp32s3-elf-g++.exe`; GCC 14.2.0. |
| Python | SDK-managed `esp/tools-v5.5.6/python_env/idf5.5_py3.12_env/Scripts/python.exe`; Python 3.12.16. Existing Codex-bundled Python 3.12.16 bootstrapped this environment. |
| SDK build tools | CMake 3.30.2, Ninja 1.12.1, from the isolated SDK manifest. |
| Other selected-target manifest tools | Xtensa GDB 17.1_20260402, RISC-V GCC esp-14.2.0_20260121, ULP binutils 2.38_20240113, OpenOCD v0.12.0-esp32-20260831, idf-exe 1.0.3, ccache 4.12.1, dfu-util 0.11, ROM ELFs 20260528. These are SDK tools; no drivers or unrelated IDE packages were installed. |
| Host PC kit, preserved | UCRT64 GCC 16.2.0-4/compiler 16.2.0, Qt base 6.11.2-2, CLion CMake 4.3.1/Ninja 1.13.2. Existing system Python 3.14.5 remains installed and unchanged. |

Installation commands were inspected before use. The supported official install utilities downloaded selected-target tools and created a venv with core requirements/constraints. No administrator elevation, global PATH modification, system Python replacement, GCC replacement, driver installation or unrelated upgrade occurred. SDK/tools/venv stay outside the repository. A normal pip download cache is not part of the public source tree.

Installation outline, for an approved fresh destination and an existing compatible Python 3.12 executable supplied as `$bootstrapPython`:

```powershell
$espRoot = Join-Path $env:USERPROFILE 'esp'
$env:IDF_PATH = Join-Path $espRoot 'esp-idf-v5.5.6'
$env:IDF_TOOLS_PATH = Join-Path $espRoot 'tools-v5.5.6'
git clone --branch v5.5.6 --depth 1 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git "$env:IDF_PATH"
& $bootstrapPython "$env:IDF_PATH/tools/idf_tools.py" --non-interactive install --targets=esp32s3
& $bootstrapPython "$env:IDF_PATH/tools/idf_tools.py" --non-interactive install-python-env --features=core
```

Do not overwrite an existing installation or copy the SDK into the project. Use consistent native Windows path spelling: initial installation with slash-separated IDF_PATH followed by activation's backslash normalization produced separate SDK lookup identities and a false missing-tool error. Re-running the official selected-target install with normalized paths reused installed tools and corrected registration; no extra target or SDK patch was needed.

## 3. Source structure and exact portable dependency inventory

| Source or header | Role / dependencies |
|---|---|
| [src/domain.cpp](../src/domain.cpp), [domain.hpp](../include/smartelevator/domain.hpp) | Floor/value operations; fixed-width integers, strings, vector, optional, variant and algorithms; out_of_range exception. |
| [values.cpp](../src/allocation_core/values.cpp), [allocation_values.hpp](../include/smartelevator/allocation_values.hpp) | Validation, exact Request bridge, travel and expected service mathematics; set, cmath and numeric limits. |
| [engine.cpp](../src/allocation_core/engine.cpp), [allocation_engine.hpp](../include/smartelevator/allocation_engine.hpp) | The real ETD/nearest allocator; map, vector, strings, optional, variant, new/bad_alloc and standard math. |
| [esp32/CMakeLists.txt](../esp32/CMakeLists.txt) | Separate IDF project, exact SDK/target gates; no IDF discovery in host configuration. |
| [allocation component](../esp32/components/allocation_core/CMakeLists.txt) | References the three existing .cpp files by path, without copies or an alternate algorithm. |
| [main.cpp](../esp32/main/main.cpp), [main component](../esp32/main/CMakeLists.txt) | app_main with SDK logging and future runtime diagnostic APIs; platform dependencies remain here. |
| [allocation_fixture.hpp](../esp32/main/allocation_fixture.hpp) | Small typed diagnostic and logical admission profile, shared with host reference tests; no SDK dependency. |
| [sdkconfig.defaults](../esp32/sdkconfig.defaults) | Reviewed exception/stack/flash defaults; generated sdkconfig/build files are ignored. |
| [embedded_fixture_tests.cpp](../tests/embedded_fixture_tests.cpp) | New host CTest entry using the same fixture and actual allocation_core. |

These are the minimum three project implementation units for the embedded core, plus one platform main. The public classes retain exact contract meanings; no external field is introduced. string_view appears in PC decoder APIs but is not required by these minimal core units. No RTTI, threads, file I/O, Windows APIs, Qt, sockets, ESP-IDF or FreeRTOS API is referenced by the shared core itself. The SDK naturally supplies C++ runtime/FreeRTOS and platform startup dependencies to the firmware.

The source audit found no necessary shared-core correction. All preexisting files under src/include/tests remain unchanged; the root CMake change adds one host reference test, not an ESP-IDF dependency. LocalAllocationAdapter and PC execution are unchanged. JSON decoding and its potentially large temporary trees are outside this typed-fixture milestone.

## 4. C++ configuration and actual build checks

Both application components force C++17 with a final `-std=c++17` option, in addition to CMake standard properties. An initial build correctly failed the main static_assert because IDF appended `-std=gnu++2b` after the property-generated flag. Explicit per-component trailing flags corrected that build integration issue without modifying portable sources.

Final compile_commands inspection verified all four project C++ units end with effective C++17 and have `-fexceptions`. Main additionally compiles checks for `__cplusplus == 201703L`, IEEE binary64 double, enabled exceptions and disabled RTTI. IDF's own runtime components retain their SDK-managed compilation settings.

Verified generated configuration: ESP32-S3; C++ exceptions enabled; 1,024-byte exception emergency pool; 8,192-byte main-task stack; 8 MB flash. RTTI is disabled. There is no esp_psram dependency, so the diagnostic uses internal RAM and makes no PSRAM availability claim. An unnecessary explicit SPIRAM default initially emitted an unknown-symbol warning for the absent component and was removed before the final build.

Existing try/catch/bad_alloc and domain out_of_range semantics are preserved. Enabling exceptions adds runtime/static costs; it does not make all OOM paths recoverable. Error messages and container operations can themselves allocate. app_main has an outer diagnostic exception boundary, not a guarantee of survival from every resource failure. No custom allocator or noexcept rewrite is introduced.

## 5. Diagnostic fixture and host reference cases

Primary fixture: floors 0..100; seed 73129; two elevators A/B with otherwise identical parameters (speed/acceleration 1, doors 1, service mean 1/std 0/min 0, capacity 5 persons/500 kg); initial floors A=0, B=5. Supply one synthetic permitted empty-queue observation for each car, with occupancy unknown, then Request Fixture1 at time 0 from 0 to 2. Real ETD returns A with matching request_id; identical replay must return A without growing the one-entry history. Response is checked, not substituted.

This fixture has a clear predicted advantage for A (nominal 7 versus 13). Its constants are diagnostic assumptions, not universal contract defaults. It is not a passenger generator or real physical-stop trace. P-02 caller guarantees remain binding for future integration; synthetic observations do not establish actual post-plan capture on hardware.

Additional host references (not claimed executed on the ESP): busy A at 4 with queue [10] versus idle B at 0, Request 5 to 0, gives ETD B and nearest A; identical cars at 0 give A by ID tie-break; making B's speed 1+1e-10 for a 0-to-100 trip gives B on the verified host. The close-score case remains a target numerical-conformance risk; no epsilon tie or tolerance is introduced. A bounded-history case fills 64 entries, explicitly rejects the next new ID and replays the original choice without eviction.

No bitwise host/target numerical equality or on-device choice is demonstrated by linking. Integer Floor remains int64; target size_t is smaller than host size_t, so aggregate admission must remain conservative. double math-library/rounding and close-score choices require actual target checks later.

## 6. Resource profile and evidence categories

Internal diagnostic CoreLimits: four elevators, 64 aggregate queue entries, 64 retained history entries, 8,192 accounted text bytes and 128 explicit floor-list entries. Ranges are not expanded into one entry per floor. These are finite project admission choices, not schema changes, supported operational maxima or a proven heap ceiling. No truncation, history eviction or fallback is allowed; resource errors remain explicit. No network/message buffers are selected here.

Account for owned configuration, metadata/IDs, map nodes and strings, raw queues, history, transient copies, return/error objects, main stack, SDK heap/runtime and exception machinery. CoreLimits text accounting does not include allocator metadata, STL capacities or every temporary peak. The diagnostic does not rely on N8R8 PSRAM; enabling/qualifying PSRAM later requires separate work.

| Evidence category | Actual result / limitation |
|---|---|
| Target compile-time type information | Offline GDB reading ELF debug types, without connecting a target: AllocationEngine 352 bytes; SimulationConfig 264; ElevatorState 88; OnlineRequest 48; Response 48. These exclude dynamic pointees/container nodes and are not runtime heap usage. |
| Static linker report | Total image 207,489 bytes; padded application binary 207,600 bytes (0x32af0). 1 MiB factory partition leaves 840,976 bytes (about 80%). Bootloader 20,464 bytes (0x4ff0). |
| DIRAM static mapping | 54,667 used of the linker's 341,760-byte region; .text 40,915, .data 11,488, .bss 2,264. Remaining mapping space is not a measured runtime free heap. |
| Other static sections | Flash code 99,134; flash data 39,536 including .eh_frame 3,536. Dedicated IRAM region 16,384 used; RTC slow 32 and RTC fast 24. Region usage is a linker layout, not a board exhaustion diagnosis. |
| Runtime free/minimum/largest heap | NOT VERIFIED: logging APIs are compiled, no physical run occurred. |
| Stack high-water / runtime PSRAM / allocation latency | NOT VERIFIED. Configured stack and reference board memory are not measurements. |

## 7. Executed verification and reproducibility

Windows session: 2026-12-02, Asia/Jerusalem. Runtime/shared-source parent is published Task 10 SHA above; Task 11B changes are identified by the local commit history, avoiding a self-referential commit ID here. Build-time app metadata may report the parent SHA with a dirty suffix because source was built before committing. All artifacts remain ignored; the reviewed Git tree provides reproducible source rather than committed binaries.

The exact activation/target/build/size commands are in [esp32/README.md](../esp32/README.md). Both `idf.py set-target esp32s3` and final `idf.py build` completed successfully using v5.5.6. Actual ELF/application/bootloader/partition artifacts were produced. A first relative -B invocation resolved outside the intended project build directory; the final verified build uses an absolute path under project build/task11b-esp32. No source requirement or system setting was changed to fix path resolution. Automatic approval review rejected recursive cleanup of that first session-created temporary build; it remains outside the repository and is not part of the review archive or final verified build.

Final IDF size/build logs are local ignored `build/task11b-esp32/final-build.txt`, `final-size.txt`, and SDK-generated log files. compile_commands.json, config/sdkconfig.h, project_description.json, ELF and map provide actual compile/link evidence. Inspection verified the four expected project .cpp units and absence of PC/Qt/GUI/generator/journal/CSV sources; linked components exclude esp_wifi, lwip and bt. SDK startup/crypto libraries and ROM linker symbols do not constitute implemented wireless communication.

| Check actually run | Result |
|---|---|
| Fresh GUI-OFF build in build/task11b-headless | PASS with the preserved GCC 16.2 host kit; no SDK or Qt dependency introduced into PC targets. |
| Full headless CTest | PASS 18/18: original 17 plus embedded_fixture_tests. |
| Fresh matching-kit GUI build in build/task11b-gui | PASS using existing Qt 6.11.2. |
| Full GUI-enabled CTest | PASS 19/19: original 18 plus embedded_fixture_tests; offscreen Qt checks, not a new native visual session. |
| New host diagnostic/reference/profile tests | PASS 222 assertions; actual shared fixture plus unambiguous/near/tie/baseline and retained-history admission checks. |
| Existing output CSV tests | PASS 216 assertions; external format and rejection policy unchanged. |
| Existing incremental portable path | PASS 13,178 assertions; exact same-build traces and lifecycle audits preserved. Default Windows references also passed under CTest. |
| Existing physical demonstration | PASS unchanged: ETD total 1224.5798534073192/end 144.50008138429274; nearest total 1451.8569231836666/end 185.39134102574442. Each has 20 original destinations/exits, 40 stops, no failed pickup. |

To reproduce host checks, use the existing root CMake workflow with fresh build directories, GUI OFF/ON and BUILD_TESTING ON, then ctest --test-dir for each directory. Do not activate IDF for host builds; use the original UCRT64 compiler, CMake/Ninja and matching Qt kit. No existing test was removed or renamed. Numerical line/branch/path coverage is Not measured. No new ASan/UBSan, native GUI, hardware or wireless test is claimed.

## 8. Hardware and downstream milestones

Read-only serial enumeration again found only COM3/COM4 Bluetooth links, not ESP32 USB. No physical chip/board was positively identified. No serial opening/monitoring, flashing, reset, erase, Wi-Fi provisioning or hardware execution occurred. USB drivers and actual board resources cannot be certified from this compile target. The future test must identify the real chip, flash/PSRAM variant and connection before use.

| Milestone | Scope, required inputs and exit gate | Status / stopping point |
|---|---|---|
| 11A | Read-only hardware/tool/core/transport/timing readiness proposal | Reviewed. Proposed networking/timing details are not implemented by 11B approval. |
| 11B | Isolated exact SDK, C++17/exception build of unchanged real core, small diagnostic and host regression | Locally compile-verified; independent review/push approval next. Stop before flashing/networking. |
| 11C | Approved framing/session/readiness/resource policy; implement PC and ESP transport boundaries | NOT STARTED. Loopback tests alone will not establish real wireless evidence. |
| 11D | Approved latency/virtual-time/equal-time/cancel policy; endpoint abstraction and coordinator/GUI integration | NOT STARTED. Preserve local path, one pending decision, P-02 fresh complete ordered single-delivery observations and final allocations; no local fallback. |
| 11E | Actual identified board/link, authorized flash/provisioning, resource/numeric/failure and real PC-to-ESP evidence | NOT STARTED. Required for official Task 11 completion. |

Remaining approval gates: actual board access; firmware deployment; Wi-Fi/TCP implementation and private credentials; remote envelopes/session/error observability; initialization readiness; P-02 ordering/capture barriers; disconnect/duplicate/late-response rules; response latency and virtual-time mapping; retained decision handling; target heap/stack/PSRAM measurements; close-score numerical verification; actual wireless demonstration. The selected SDK does not settle any of them.

Task 10 remains complete within its restricted successful-run export scope. C-02/C-03 failure/incomplete representation limits remain; no added external events, columns, metadata or alternate output file. The x87/clean-machine deployment and unverified hardware limitations remain. Official Task 11 stays IN PROGRESS and Task 12 stays NOT STARTED.

## 9. Local review/publication gate

Only new firmware/test/build-integration files and minimal README/roadmap status alignment belong to this milestone. SDK/tools/venv, sdkconfig, binaries, build products, logs and private sources are excluded. One coherent local commit is authorized; no push. The independent reviewer should build the firmware with the exact SDK and rerun host tests, then distinguish those results from missing device execution. A Git source archive includes tracked source only and is the review package; it does not include installed tools or hardware evidence.
