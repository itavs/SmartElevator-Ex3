# Task 11 - ESP32 integration implementation record

## 1. Status, scope and authority

Tasks 1-10 and the Task 11D loopback integration are published. Task 11 is complete within the official assignment scope. See the [owner-approved closure record](TASK11E_CLOSURE.md). Sections 2-11 preserve the evidence available at each earlier milestone. The owner has since confirmed physical ESP32-S3 allocation over Wi-Fi with both full simulator front ends. See the [nominal physical results and follow-up checks](#physical-validation) and the [demonstration procedure](REMOTE_EXECUTION.md#physical-esp32-demonstration). Task 12 has not started.

The private PDF page 2 Task 11 requires allocation on an ESP and actual BLE/WiFi communication with the PC simulator. The final private class contract remains authoritative and unchanged. [HLD](HLD.md), [LLD](LLD.md), [allocation design](ALLOCATION_METHOD.md), [Task 2](OPTIMIZATION_PROBLEM.md), [contract record](CONTRACT_STATUS.md) and [testing strategy](TEST_STRATEGY.md) govern behavior. Older status statements in those historical reviews do not reverse subsequent owner approvals.

Owner-approved Task 11B choices: ESP32-S3; ESP32-S3-DevKitC-1-N8R8 reference board; ESP-IDF **v5.5.6**; Windows host; C++17; initially enabled exceptions; reuse the existing core. The compile target does not identify actual owned hardware. Task 11B did not implement communication. Subsequent owner authorization for Task 11C covers Wi-Fi/TCP envelopes and independent PC/ESP communication boundaries, verification and local commits only. No push, simulator/timing/GUI/CSV integration, provisioning, firewall change or flashing is authorized.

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
| 11B | Isolated exact SDK, C++17/exception build of unchanged real core, small diagnostic and host regression | Independently reviewed and published at a3f1df5. No device execution. |
| 11C | Approved framing/session/readiness/resource policy; PC/ESP transport | Independently reviewed and published at 3b5209a. Host loopback and firmware compilation, no physical wireless evidence. |
| 11D | Owner-approved measured-delay policy; asynchronous endpoint, actual coordinator/GUI integration and P-02 capture | Locally implemented/tested; independent review next. No push or hardware demonstration. |
| 11E | Actual identified board/link, resource, numeric and failure checks, and real PC-to-ESP evidence | Nominal physical CLI and GUI runs confirmed. See [Physical validation](#physical-validation) for remaining coverage. |

Historical gates identified at 11C closure included transport review and Task 11D integration; section 11 records their subsequent status. Remaining hardware gates are actual board identification/access, separately authorized deployment/private credentials, on-device retained-decision/failure behavior, target heap/stack/PSRAM/latency and close-score numerical measurements, and actual wireless demonstration. Protocol readiness, sequence, batch barriers and simulator integration are host-tested, not device-verified.

Task 10 remains complete within its restricted successful-run export scope. C-02/C-03 failure/incomplete representation limits remain; no added external events, columns, metadata or alternate output file. The x87/clean-machine deployment and unverified hardware limitations remain. Official Task 11 stays IN PROGRESS and Task 12 stays NOT STARTED.

## 9. Local review/publication gate

Only Task 11C communication, firmware/test/build integration and relevant documentation changes belong to the current milestone. SDK/tools/venv, sdkconfig, binaries, build products, logs and private sources are excluded. Coherent local commits are authorized; no push. Independent review should build with the exact SDK, rerun host tests and distinguish those results from absent device execution. A committed Git source archive excludes local private sources and generated artifacts.

## 10. Task 11C implementation and actual verification

Session: 2026-12-02, Asia/Jerusalem. Baseline main/origin/main was a3f1df50adec54cdc0b90e1ce5f71c3989d68210, clean, 0/0 after fetch. No SDK/tool/dependency installation, hardware connection, serial opening, flashing, provisioning, firewall change or external-network test occurred. Task 11C changes do not alter the portable allocation algorithm, simulator, scheduler, coordinator/session, GUI, journal, evaluation, retry conventions or CSV exporter. D-01..D-05, P-01..P-08 and the external contract remain unchanged.

### 10.1 Source boundaries

| Files / target | Responsibility |
|---|---|
| include/smartelevator/transport.hpp; src/transport/frame.cpp, codec.cpp | Bounded frames and strict internal envelopes; owned exact class values; existing config decoder reuse. |
| src/transport/session.cpp, allocator_host.cpp | Shared real allocator peer, readiness and observation barriers, final replay, terminal failure. |
| include/smartelevator/tcp_transport.hpp; src/transport/tcp.cpp, client.cpp | Windows/POSIX/lwIP socket ownership/deadlines; PC protocol boundary without decision logic. |
| tools/allocation_transport_server.cpp, allocation_transport_peer.cpp | Standalone controlled PC listener and real-core host peer; neither controls simulator virtual time. |
| tests/transport_tests.cpp; root CMakeLists.txt | New focused CTest entry and independent transport targets, existing warning settings. |
| esp32/components/allocation_transport/CMakeLists.txt | Compiles shared transport plus unchanged config.cpp/core dependencies; no forked parser/algorithm. |
| esp32/main/communication_host.hpp, communication_host.cpp, Kconfig.projbuild | Wi-Fi station and one TCP session; empty private configuration fails closed. |
| esp32/main/main.cpp, main/CMakeLists.txt, CMakeLists.txt, sdkconfig.defaults | Communication entry, optional retained 11B diagnostic, C++17 and fitting reference partition. |

Full carrier schemas, state machine, sequence/replay rules, bounds, memory accounting and host commands are in [TRANSPORT_PROTOCOL.md](TRANSPORT_PROTOCOL.md). Build/configuration commands are in [esp32/README.md](../esp32/README.md). Raw original SimulationConfig text, including seed, is sent inside payload_json; no round trip through a binary64 seed occurs. Parsed real quantities use the existing binary64 domain; nonzero time/load underflow is explicitly rejected. No new class field or external message type is added.

### 10.2 Host evidence actually executed

The existing GCC 16.2.0/UCRT64, CMake 4.3.1, Ninja 1.13.2 and matching Qt 6.11.2 kit were reused without IDF activation in host processes. Incremental builds in build/task11b-headless and build/task11b-gui compile all new targets; no fresh-clean build or new sanitizer run is claimed.

| Check | Actual result |
|---|---|
| transport_tests | PASS 1251 assertions, including all 30 authorized transport categories. |
| Real socket integration | Loopback ephemeral ports; actual peer AllocationEngine, multiple decisions, exact replay and fresh identical batches. Scripted malformed peers are negative tests only. |
| Separate-process server and peer | PASS two real decisions using examples/simulation-config.example.json: Transport1/Transport2 -> Cedar. Explicitly synthetic observations, no physical execution. |
| Full headless CTest | PASS 19/19: preserved 18 plus transport_tests. |
| Full GUI-enabled CTest | PASS 20/20: preserved 19 plus transport_tests; Qt offscreen regression, no new native visual session. |
| embedded_fixture_tests | PASS 222 assertions; unchanged typed diagnostic/reference/profile tests. |
| output_csv_tests | PASS 216 assertions; unchanged external format and restricted export policy. |
| incremental_tests example --portable | PASS 13178 assertions; unchanged same-build trace/lifecycle checks. The default Windows reference profile also passes CTest. |
| Physical demonstration, 20 originals | Unchanged ETD total 1224.5798534073192, end 144.50008138429274; nearest total 1451.8569231836666, end 185.39134102574442. Both 20 completions/exits, 40 stops, zero failed pickup. |

The transport matrix includes bytewise/fragmented/coalesced frames, invalid lengths/UTF-8/JSON, unsupported versions/types/session/sequence, missing config/observations, actual readiness, all-member batch application, old-frame suppression before observe, fresh identical observations, exact ID/seed/integral lexemes, negative/sparse/range floors, optional metadata/unknown occupancy, Request/Response correlation, exact/conflicting replay, retained final choice, changed eligible replay rejection, malformed replies, pending disconnect, second-pending rejection, receive deadline, resource admission and repeated shutdown. An oversized configuration never receives CONFIG_READY. Failed/incomplete batches do not certify readiness. Tests exercise the real core, not only mocks.

One test-helper template deduction error was corrected before the first successful transport run. Subsequent review added explicit nonzero real-underflow rejection and a regression for it. An initial manual portable-test command omitted the required -- prefix and was rejected; the correctly invoked command produced the result above. No baseline test or production simulation code was weakened/changed.

Local ignored evidence includes build/task11c-headless-ctest.log, task11c-gui-ctest.log, task11c-gui-final-build.log and firmware logs below. Test counts are assertion/CTest results, not line/branch coverage. No new target runtime, ASan/UBSan, x87 or clean-machine deployment claim is made.

### 10.3 Firmware compile/link and static evidence

Reused exact SDK v5.5.6 / commit 880a203ae603d08a94d06aa01e0d6761958e5e9e; Xtensa ESP GCC 14.2.0, esp-14.2.0_20260121; SDK Python 3.12.16, CMake 3.30.2 and Ninja 1.12.1. Fresh build/task11c-esp32 was created without deleting earlier builds. Initial build linked successfully but correctly failed the old 1MiB partition size gate. Defaults now select the SDK's single-app-large 1500KiB partition. A new ignored sdkconfig-large applies the defaults without deleting the first configuration; final build and size checks pass.

| Offline check | Actual result / limit |
|---|---|
| Project compile units | 11 C++ units: 3 unchanged core, 5 shared transport, 1 unchanged config decoder, main and communication_host. Every effective last standard flag is -std=c++17, with -fexceptions; RTTI disabled. |
| Final image | Linker image 1296733 bytes; padded .bin 1296848 (0x13c9d0). Factory partition 1536000 (0x177000), free 239152 bytes (about 16%). Bootloader 20464 bytes. |
| Static mapping | DIRAM 115575/341760, including .data 20220 and .bss 20376. Flash code 947122, flash data 237996. These are linker sections, not runtime free heap. |
| Linked application symbols | Actual AllocationEngine.allocate, AllocatorSession.handle, runCommunicationHost and decodeConfig present. Unused loadConfig file-loader discarded. No PC simulator/coordinator/scheduler/journal/Qt/output symbols. |
| Linked SDK dependencies | Wi-Fi, lwIP, netif/events, NVS, SDK C++/FreeRTOS/runtime and their SDK dependencies, including a transitive esp_psram archive. CONFIG_SPIRAM remains disabled; no PSRAM use is enabled or measured. No bt component. |
| Private configuration | Generated SSID/password/PC address empty; default app is communication, not fixture. No real credentials or network attempt. |
| Warnings | SDK C headers/macros use include_next, flexible/zero-size arrays and designated initializers, producing extension warnings under C++17/pedantic. No standard relaxation or warning suppression was added. No project-source warning or final link/partition error remains. |
| Hardware measurements | NOT VERIFIED: runtime heap/stack, PSRAM, socket/Wi-Fi peaks, physical latency, target numeric choices or wireless operation. |

Final ignored artifacts: build/task11c-esp32/compile_commands.json, config/sdkconfig.h, project_description.json, ELF/map/bin/partition files; build/task11c-build-confirmed.log and task11c-size-confirmed.log. Compile flags, configuration and defined ELF symbols were checked programmatically; no target connection was used. app metadata may contain the precommit parent with dirty suffix because builds precede the source commit.

### 10.4 Remaining boundary and review gate

Task 11C is locally ready for independent source review, not publication or official Task 11 completion. No physical run occurred. The protocol proves ordered synthetic batch admission; Task 11D must establish actual accepted-plan snapshot capture, simulator endpoint dispatch and an approved timing/equal-time/pause/cancel policy. Task 11E must identify/deploy to a board and verify real Wi-Fi, resource use, failure behavior and numerical conformance. No automatic reconnect, replacement decision or local fallback is introduced.

The preceding paragraph is the historical 11C stopping point. Task 11C was subsequently reviewed/published at 3b5209a and the owner separately authorized the Task 11D work below; no physical approval is inferred.

Application session IDs do not authenticate peers; this plaintext protocol is for a trusted isolated private LAN only, with loopback as the tested/default host bind. Credentials remain untracked and future provisioning requires approval. C-02/C-03 retain the Task 10 incomplete/failure representation limitations; internal logs do not solve them. x87 and clean-machine/filesystem/deployment limits remain unchanged. At the historical 11C stopping point, Task 11D/11E and Task 12 had not started; the current 11D scope and stopping point are recorded below.

## 11. Task 11D - real PC simulation with remote ETD

Session: 2026-12-03, Asia/Jerusalem. Baseline main/origin/main 3b5209a204bf3494d67d6c93e537f696fba45c85 was clean and 0/0 after fetch. The owner authorized implementation/tests/documentation/local review commits, no push or hardware work. [REMOTE_EXECUTION.md](REMOTE_EXECUTION.md) is the detailed owner-approved timing/lifecycle implementation record and CLI/GUI guide. Historical 11B/11C stopping statements above do not revoke that later authorization.

### 11.1 Implementation boundaries

| Boundary | Changes / preserved authority |
|---|---|
| Endpoint abstraction | allocation_endpoint.hpp adds owned commands/sampled completions and LocalEndpoint wrapping the unchanged LocalAllocationAdapter API. |
| Remote adapter | remote_allocation.hpp/cpp adds one I/O worker, bounded single-slot mailboxes, monotonic completion publication/watermarks and one loopback connection. No allocation business logic duplicated. |
| Interruptible sockets | tcp_transport.hpp/tcp.cpp propagate optional cancellation tokens through moves/accept; select slices at 20ms without extending absolute deadlines or changing envelopes. |
| Serialized RunSession | Explicit prepareRemote from exact raw config; async setup/pre-request/response/post-plan/close states, live measured waits, bounded released queue, shared physical-fact helper and original retry identity/opportunity rules. Local traces/API remain unchanged. |
| Maintenance | Fresh complete batches after two otherwise idle monotonic seconds keep the existing five-second peer deadline usable during long rides/pauses. Active maintenance counts as live synchronization; effective paused maintenance freezes physical time and is reported separately. No replay/new message/recovery. |
| Internal evidence / CSV | New internal remote_response_received provenance avoids fabricated ESP compute time; successful remote receipt stage supported only for remote RunResult. External CSV columns/events/timestamps and restricted success/rejection policy unchanged. |
| Presentation / controls | Owned GuiSnapshot remote phase/port/timing/pause fields; explicit remote ETD choice, no remote nearest/comparison, disabled speed, snapshot-based status, safe pending pause/step/resume/cancel/reset/close. Pure paused maintenance does not increment action sequence. |
| Headless | New opt-in simulate_remote ordinary generator/real RunSession/export entry; existing simulate and synthetic Task 11C tools unchanged. |

No portable core, physics engine, scheduler, generator, private contract, A/H/D/P/B decision document or mathematical objective was modified. The PC alone owns physical/evidence/evaluation state. The same remote shared engine is used in real process tests; no future originals/private passenger data cross its interface.

### 11.2 Executed host checks

Existing Windows UCRT64 GCC 16.2.0, CMake 4.3.1/Ninja 1.13.2, C++17 and Qt 6.11.2 kit were reused. No dependency installation. Incremental builds of both complete configurations were run; no fresh-clean build or new sanitizer claim.

| Actual check | Result / scope |
|---|---|
| Full headless CTest | PASS 22/22: all prior 19 plus endpoint_tests, remote_run_tests, remote_loopback_tests. |
| Full GUI-enabled CTest | PASS 24/24: all prior 20 plus those three and qt_remote_tests. |
| Deterministic remote tests | PASS 208 assertions with injected monotonic clock/completions and actual allocation core; zero/short/long delay, physics/doors/service and releases during waits, equal-time ordering, delayed owner callback, setup exclusion, live/paused observation synchronization, cohort/cutoff/domain/failure/finality/export controls. |
| Endpoint tests | PASS real TCP configure/readiness/full observation/request/close and cancellation of a long blocked accept. Poll iterations vary with scheduling; no stable assertion-count claim. |
| Real two-process integration | PASS real shared peer and actual physics with two completed passengers; unavailable peer, disconnect after computation, malformed reply, remote application ERROR and post-plan observation ACK timeout all fail truthfully, without fallback or misleading CSV. |
| New headless CLI / ordinary example | PASS separate simulate_remote and allocation_transport_peer, generated one original at horizon 0, real physical completion and 174-byte truthful three-row CSV. One observed measured total was 12.831716673861617 s; not a repeatability/algorithm-performance oracle. |
| Qt remote tests | PASS startup, visible remote phase, pause pending, effective pause beyond five-second network idle interval, causal step/resume, GUI heartbeat responsiveness, cancel/reset, blocked network close. Targeted final test repeated three consecutive passes after the step-race correction. |
| Existing protocol / embedded / output | PASS unchanged 1251 transport, 222 embedded-reference and 216 CSV assertions. |
| Existing portable incremental | PASS unchanged 13178 assertions; default Windows references also pass CTest. |
| Local 20-original demonstration | Unchanged ETD total 1224.5798534073192/end 144.50008138429274; nearest total 1451.8569231836666/end 185.39134102574442; 20 destination completions/exits, 40 stops and no failed pickup per policy. |

The deterministic oracle covers actual accepted-plan queues (all cars, complete remaining order/duplicates), mandatory ACK before another Request, original-cohort retention and original clocks, no future third release, receipt versus external creation-time ASSIGN, no invented allocation_computed event, invalid plan after a received assignment, protocol/observation failures, cancellation/late response, no complete failed score, clock regression/domain admission and the paused-maintenance/step interaction. Existing actual pickup-failure/retry primitive tests remain; append-only ordinary runs do not establish universal retry liveness.

Two integration defects were found and corrected before closure: a real ordinary ride outlasted the unchanged peer idle timeout, motivating genuine fresh-observation maintenance; a long-pause Qt test intermittently treated a maintenance sequence update as completion of a requested step. Pure paused maintenance now preserves the action sequence, GUI gates stale pre-step snapshots, and the test waits for an effective non-pending pause. Diagnostic Qt reporting was added without relaxing assertions/timeouts. The final targeted three-repeat run passes. A source-edit encoding error in existing GUI labels was restored against the committed UTF-8 baseline; unchanged labels were rechecked in the diff. Earlier failing development runs are not counted as passing checks.

Ignored local logs include build/task11d-verified-headless-build.log, task11d-verified-headless-tests.log, task11d-verified-gui-build.log, task11d-verified-gui-tests.log, Qt diagnostic/repeat logs and build/task11b-gui/qt_remote_result.txt. Actual CTest/Qt/assertion results are not line/branch coverage, TSAN/ASan/UBSan or silicon verification. Qt checks are offscreen; no new native visual/deployment claim is made.

### 11.3 Firmware rebuild

Shared socket code changed, so the existing isolated ESP-IDF v5.5.6 was rebuilt for ESP32-S3 using the same GCC 14.2.0 toolchain. All 11 application C++ units still end in effective -std=c++17 with exceptions; RTTI remains disabled. Actual core/codec/session/Wi-Fi/TCP symbols are linked; PC RunSession/physics/scheduler/Qt/output implementations are absent. No PSRAM use is enabled. Configuration remains empty of real Wi-Fi credentials.

Final rebuilt .bin: **1297152 bytes (0x13cb00)** in the unchanged **1536000-byte (0x177000)** application partition, **238848 bytes free**. Linker image 1297041 bytes; DIRAM mapping 115575/341760, not runtime heap. Build and partition checks pass. Existing SDK pedantic extension/variadic logging macro warnings remain; no language setting or warning policy was weakened. Artifacts/logs stay ignored in build/task11c-esp32 and build/task11d-firmware*. No flash, serial monitoring, provisioning or wireless execution occurred.

### 11.4 Review and remaining gates

Task 11D is locally implemented/tested for independent review, not published and not official Task 11 completion. Local review commits are identified by Git history; no push is authorized. Original private PDF/contract/lecture notes, credentials, SDKs, environments and generated artifacts are excluded from the source archive. A/H/D/P/B conventions and the external schema remain unchanged.

At the 11D stopping point, board deployment and wireless execution were pending. The subsequent physical results and remaining hardware checks are recorded below. Session IDs provide correlation only. The C-02/C-03 export limits and x87, clean-machine, filesystem and deployment limitations remain.

## Physical validation

The [official Task 11 requirement](ROADMAP.md#task-11---esp32-implementation-and-blewifi-integration) calls for a source-and-destination request from the PC simulation to the wireless ESP allocator. The project used Wi-Fi/TCP. In the full CLI and GUI runs the physical ESP32-S3 selected the elevator, while the PC scheduled and simulated the ride.

| Physical run | Result | Evidence reviewed |
|---|---|---|
| Diagnostic on ESP32-S3 revision 0.2 | The flash tool verified all three written regions. The running ESP-IDF v5.5.6 application reported C++17, allocated `Fixture1` to A, passed its exact replay check and returned from `app_main`. | Private flash and UART logs checked directly. |
| Controlled Wi-Fi/TCP server | The board joined Wi-Fi and obtained a private IPv4 address. `Transport1` and `Transport2` both selected Cedar. The board reported `Session closed normally`. | Owner-confirmed physical run. |
| Full remote CLI simulation | 1 of 1 passengers completed. Virtual end time was approximately 15.324 s. | Owner-confirmed physical run. |
| Full GUI simulation, Remote ETD (ESP32 LAN, live 1x) | Cedar served 1 of 1 passengers, from floor −1 to floor 4. The GUI reported `Completed`, virtual end **15.364 s** and original call-to-destination time **13.096 s**. | Owner-confirmed physical run. |

The diagnostic UART reported 381,972 bytes of free internal heap, a minimum of 380,964 bytes, a largest free block of 319,488 bytes and a main-task stack high-water mark of 5,188 bytes. These readings apply to the diagnostic firmware. The private Wi-Fi preparation record identifies a pre-provisioning build. The transport, CLI and GUI results above come from the owner's report. Matching raw captures for those runs were unavailable in the reviewed evidence directory.

The two simulator end times belong to separate runs. Both use virtual simulation time. The GUI call-to-destination value measures passenger service from the original call. Neither quantity measures wireless round-trip time or ESP computation time.

### Offline regression evidence

The saved regression reports record 22/22 headless and 24/24 Qt-enabled CTest entries passing. They cover host protocol admission, disconnects and simulator/GUI termination with a software peer. The physical tests above establish the nominal board path. They do not extend host-only failure coverage to the board.

### Project checks identified after the nominal demonstration

The nominal end-to-end demonstration addressed the assignment's wireless allocation requirement. The owner subsequently authorized the following closure checks. The [Task 11E closure review](TASK11E_CLOSURE.md) records the physical results, host controls and remaining limits.

- Interrupt a physical Wi-Fi session with an allocation pending. Record the terminal state, any retained decision, and how the PC represents incomplete service without a local replacement.
- Compare board and PC choices for controlled ties and near-equal scores under identical observations. Verify retained decisions and explicit rejection at the admitted history limit on the physical board.
- Measure minimum free internal heap, largest free block and stack headroom in the communication firmware under representative load. PSRAM was disabled in the reviewed profile. Qualifying an enabled PSRAM profile is outside these results.
- Measure PC-observed request/response round trips over repeated wireless requests. A claim about allocator execution time also needs a separate device-side measurement.

These checks are project verification goals. The owner approved formal closure within the official assignment scope on 2026-12-11.
