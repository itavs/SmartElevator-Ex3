# Final verification record

Windows host, GCC 16.2.0, C++17, Ninja, CMake and Qt 6 Widgets. The tests use the public example JSON unless a fixture supplies its own scenario. No dependencies were installed and no board image was written. [Findings and submission scope](FINAL_PROJECT_AUDIT.md)

## Reproduce the host checks

Use a fresh checkout and the matching compiler and Qt kit on PATH. From its root, run the following in PowerShell. For the optional LAN software tests, set `SMART_ELEVATOR_TEST_PRIVATE_IPV4` to an assigned IPv4 address on a **host-only** adapter before running CTest. The audit used the VirtualBox host-only adapter for these tests. Physical tests used the separately provisioned private WLAN.

```powershell
cmake -S . -B build/audit-head -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++
cmake --build build/audit-head
ctest --test-dir build/audit-head --output-on-failure
cmake -S . -B build/audit-qt -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++ -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 -DSMART_ELEVATOR_BUILD_GUI=ON
cmake --build build/audit-qt
ctest --test-dir build/audit-qt --output-on-failure
.\build\audit-qt\elevator_gui.exe
```

The corrected candidate passed **23/23 headless and 26/26 Qt-enabled CTest entries**. The latter includes the headless suite. Coverage includes exact seeded request generation, JSON decoding, decision tie/replay/history handling, simulation event order and original clocks, restricted CSV publication, transport and endpoint errors, all five GUI allocation selections, trace reports and desktop report-link dispatch. Qt tests use an offscreen platform and controlled peers. They cannot establish Wi-Fi performance or human-perceived visual quality.

Both full builds and suites also passed in new directories from a clean local clone of `328990e2aedf5d859a99e80dcd6fffc9e43fe9c9`. The GUI, trace and remote Qt groups reported 8, 5 and 14 passed respectively, including Qt setup/cleanup cases, with zero skips. For the supplemental UNO experiment, `python experiments/arduino-uno/tests/test_reference.py` passed six host tests, including 17,424 decisions compared with an independent exact-arithmetic oracle. No new UNO hardware observation was made.

An intermediate Qt run had one failure. The invalid-address regression expected Restart to be enabled immediately, while the report was still draining/saving. The test now waits for the report, then checks Restart. A contiguous synthetic trace missing its scored legs is tested as incomplete. A released request without device execution at cancellation is listed separately. Other checks cover delayed footer arrival, report opening, reset, shutdown, no-replace publication and early remote rejection.

## Paired simulation comparisons

Use `simulate.exe examples/simulation-config.example.json COUNT HORIZON WEIGHT both`. The example seed, configuration, generated cohort, weight and scheduler are identical within each pair. The table gives summed original call-to-destination seconds, rounded after the run.

| Originals | Generation horizon (s) | Weight (kg) | Completed ETD / nearest | ETD total (s) | Nearest total (s) |
|---:|---:|---:|---|---:|---:|
| 20 | 0 | 70 | 20 / 20 | 1,477.188 | 1,986.431 |
| 20 | 30 | 70 | 20 / 20 | 1,224.580 | 1,451.857 |
| 20 | 300 | 70 | 20 / 20 | 278.069 | 366.754 |
| 35 | 3 | 70 | 35 / 35 | 4,650.552 | 5,459.350 |
| 3 | 2 | 4,000 | 0 / 0 | Incomplete | Incomplete |

The four completed pairs favored ETD at the observed seed. The last pair was physically infeasible and has no complete-cohort objective. Cross-machine reproducibility, optimality and superiority on other demand distributions do not follow from these results.

## Firmware and physical verification

From an isolated ESP-IDF v5.5.6 environment, `idf.py -C esp32 -B ABSOLUTE_BUILD_PATH -DIDF_TARGET=esp32s3 -DSDKCONFIG=ABSOLUTE_NEW_CONFIG build size` built the communication firmware from a fresh checkout using public defaults. The application binary measured **1,304,736 bytes** in a **1,536,000-byte** app partition. This empty-credential build is compile evidence. Physical tests used the already provisioned board. [Board preparation](../esp32/README.md) · [Trace fixture and GUI driver commands](ESP32_LIVE_TRACE.md#repeat-the-checks)

| Evidence | Observed result |
|---|---|
| Physical controlled fixture, trace enabled | Eight analytical choices, one exact replay and one conflicting-ID rejection. All 24 candidate scores matched the oracle. All 128 records arrived with zero device drops. |
| Same physical fixture, timing and resources | Median PC RTT **33.360 ms** over nine successful replies. Median elapsed allocation call **1,326 µs** over ten instrumented calls. Minimum observed main/sender stack headroom **4,464 / 3,648 bytes**. Minimum internal heap **214,668 bytes**. |
| Physical nominal CLI, existing executable | 8/8 completed and exited, virtual end **63.834 s**, objective **241.872 passenger-seconds**, 24 CSV data rows. The device closed the session normally. |
| Existing physical interactive GUI evidence rechecked | 8/8 complete, **190** ordered HTML/JSONL evidence rows, zero sequence gaps, zero device drops and zero PC omissions. The original GUI report recorded 1,614 µs median instrumented call time and 35.406 ms median PC RTT across eight decisions. |
| Fresh physical GUI validation of the corrected host | The Windows lab driver operated the actual Qt window offscreen against the board. The automatic report recorded **8/8 completed**, **190** device records, **63.890 virtual seconds** and an objective of **242.259 passenger-seconds**. The median instrumented call was **1,388.5 µs** and median PC RTT was **33.293 ms**. UART confirmed normal closure. |

For both physical GUI reports, the audit matched each HTML evidence row's sequence, timestamp, request, event and car against JSONL. All eight device choices matched both the corresponding TCP replies and the PC assignments. The corrected report declared the trace complete with zero gaps, drops, PC omissions or duplicate packets. Private reports and raw logs stay outside Git.

Timing around the allocation call includes tracing and preemption. PC RTT includes host, transport and wireless effects. The 480-byte minimum headroom on the older 8,192-byte main stack and 4,464 bytes on the trace build's 12,288-byte stack are observations from different campaigns. Worst-case memory, uninstrumented allocator CPU time, prolonged packet loss, other SDKs and hardware remain unmeasured. [Historical hardware record](TASK11E_CLOSURE.md)
