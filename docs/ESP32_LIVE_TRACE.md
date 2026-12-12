# ESP32 live allocation trace and run reports

This post-assignment diagnostic shows how the physical board reached each elevator choice. The PC remains responsible for scheduling stops, simulating service and measuring passenger outcomes. The assignment's TCP messages, simulation JSON and output CSV retain their original formats.

## Run a demonstration

1. Build the Qt GUI following the [Windows run guide](../README.md#run-the-gui). Qt Network comes with the Qt base development kit. Use the trace-capable communication application on the ESP32-S3.
2. On the same trusted private LAN, select **Remote ETD (ESP32 LAN, live 1x)**. Enter the PC address and the port provisioned on the board. Leave **Live trace** checked. The listener needs TCP for allocation and UDP on the same address and numeric port for evidence. The session token correlates packets. This plaintext laboratory transport assumes a trusted LAN.
3. Choose **Start listening**, then restart the board when the listener is ready. The resizable trace window shows device sequence numbers and PC receipt timestamps. Filter by event, search for a request or car, pause following the latest row, or copy selected records. Pausing scrolling keeps collection active.
4. At termination use **Open report**. Each traced run receives a unique directory under the application's local data directory in `TraceReports/`. Retain the whole directory if a run is needed for review. Resetting, cancelling or losing the peer can produce partial evidence. The simulation outcome and trace completeness are reported independently.

| Local file | What to use it for |
|---|---|
| `report.html` | Open offline to inspect passenger outcomes, measured times and per-car calculations. |
| `allocation_trace.jsonl` | Inspect admitted device records in sequence order, with their PC receipt timestamps. |
| `summary.json` | Compare run inputs, fixed-cohort outcomes, measurements, trace gaps and errors across runs. |

An original, uninstrumented ESP32 can still serve TCP allocations. Missing device evidence is reported explicitly. Turning off **Live trace** selects ordinary physical allocation without starting the diagnostic receiver. Generated reports belong outside version control.

At shutdown the window allows up to one second for trailing datagrams before saving. Restart waits for the previous traced report. Fresh decisions must show the configured cars, their observations, queue records, modeled legs and candidate outcomes. Replay and rejection have different evidence shapes. A request released on the PC but never confirmed on the device is listed separately in the summary. The [final verification record](FINAL_TEST_REPORT.md) includes a physical GUI run using these checks.

## Reading a request

The ESP records the actual observed floor, ordered queue, occupancy, and any unrefreshed predicted commitment. Missing occupancy remains unknown. Rows for each modeled leg give the travel, door and passenger-service terms and the running ETD subtotal. Candidate rows show eligibility, capacity risk, score and the basis of comparison with the incumbent. The final decision identifies the winning car. An exact replay returns the stored decision without scoring the fleet again. The PC never reconstructs a missing device calculation.

Device elapsed microseconds bracket the real call to `AllocationEngine::allocate` on the ESP32. They include the enabled capture callbacks and any preemption during that interval. PC round-trip milliseconds span sending the request frame through receipt of the complete response frame for a validated matching reply. Passenger times come from the PC simulation's virtual clock. Each measure answers a different question.

## Deployment and bounded capture

Use ESP-IDF v5.5.6 and an isolated build-local configuration following the [firmware guide](../esp32/README.md). New defaults allocate 12,288 bytes to the main task. For an existing private build configuration, set `CONFIG_ESP_MAIN_TASK_STACK_SIZE=12288` in a **separate copy** before building. Verify the effective value in the generated configuration. The previously deployed 8,192-byte profile had only 480 bytes of measured headroom. This trace implementation declines device capture on that smaller profile.

The sender activates only for a valid trace session ID in the existing HELLO exchange. The core's callbacks enqueue fixed-size value records with zero queue wait. A separate task formats and sends bounded JSON datagrams to the provisioned PC. A full queue, oversized record, local send failure or packet loss can leave missing evidence. Sequence numbers and the end-of-session footer expose gaps. Loss of the footer leaves completeness uncertain. Allocation does not wait for delivery or acknowledgment of diagnostic packets.

Before any physical update, identify the device, verify security settings and its partition table, and compare the saved factory partition against a readback digest. Retain the original provisioned image, full partition backup and checksum privately. On the verified 16 MB board the factory application starts at `0x10000` and occupies 1,536,000 bytes. Write and verify **only the application** after checking the image fits that actual partition. To restore, write the verified saved factory-partition bytes at the same offset, verify the device digest, then check the original boot identity and a known allocation. These addresses apply to the documented board layout. [Original hardware evidence](TASK11E_CLOSURE.md)

## Repeat the checks

The headless trace test exercises actual ETD components, comparisons, replay, rejection and identical choices with capture enabled and disabled. The Qt tests cover packet handling, report content and incomplete runs with software peers.

For physical verification, run `python tests/physical_trace_fixture.py PRIVATE_PC_IPV4 PORT off` and repeat with `trace` using the same image. Each invocation prints a ready line before the board should be reset. This controlled fixture checks eight fresh choices, an exact replay and a conflicting request. The opt-in GUI lab driver uses the real window, starts an eight-passenger scenario and saves the same reports as a manual run:

```powershell
cmake --build build/final-gui --target physical_trace_gui
.\build\final-gui\physical_trace_gui.exe $pcLan $port examples/simulation-config.example.json
```

Append `examples/requests.example.csv` to use the imported eight-passenger scenario. The diagnostic report records the selected source and validated count. Private input paths stay on the host. [Physical import results](FINAL_TEST_REPORT.md#external-request-file-remediation)

Inspect the reported directory for the terminal passenger count, matching request/decision IDs, sequence continuity, device footer, timing samples and stack/heap readings. A green simulation alone cannot establish that the trace was complete.

## Verification on the laboratory ESP32-S3

The app-only readback verified against the built image. The original factory partition, its saved digest and partition table were checked against the board before changing the app. The final image occupied 1,304,768 of 1,536,000 available application bytes. The earlier diagnostic and assignment-closure measurements remain separate.

On the same final image, the controlled fixture sent identical observations and requests with capture off and on. Both sessions returned all eight expected fresh choices, replayed the original choice, and explicitly rejected the conflicting duplicate. With capture enabled, the PC received all **128 device records**, including the footer, with zero reported drops. All 24 candidate scores matched the fixture's analytical values, including exact ties and the near-equal door times.

| Measurement | Observed value | Measurement boundary |
|---|---:|---|
| Median successful PC round trip, capture off / on | 19.330 / 31.828 ms | Nine successful request frames per session, including one replay. The difference includes radio, host and firmware variability. |
| Median device allocation call, capture on | 1,346.5 µs | Ten timed calls including replay and conflicting-ID rejection. Includes capture overhead. |
| Minimum main-task / sender-task stack headroom | 4,464 / 3,648 bytes | Main sampled after requests on a 12,288-byte stack. Sender sampled while emitting the footer on its 6,144-byte stack. |
| Minimum free internal heap counter | 214,648 bytes | Reported by the instrumented firmware under this load. |

The queue holds 48 fixed 536-byte records in this build. No individual request waits for UDP delivery. An initial physical run delivered the first 127 consecutive records but lost the footer when the station shut down immediately after sending. Keeping the station up for 100 ms after submitting the footer fixed both subsequent controlled runs. Larger workloads, lossy networks and arbitrary deployments can still lose diagnostics. The GUI records gaps explicitly.

The Windows regression suites passed 23/23 headless and 26/26 Qt-enabled entries. A first concurrent-build run timed out in the pre-existing loopback test; the complete rerun passed with the same test and timeout. A separate Debug microbenchmark over 3,000 paired allocations measured mean times of 2,162 ns without a sink and 2,526 ns with a bounded counting observer. That PC measurement excludes the ESP sender, Wi-Fi and the firmware queue. The board fixture did not measure uninstrumented device-only computation time.

The original full CLI also completed eight of eight passengers on the new firmware in ordinary mode and the board closed normally. In a separate GUI attempt, Windows blocked the new lab executable's inbound connection. Its automatic report correctly showed a failed run, zero completions, zero device records and no timing samples. The controlled physical fixture and the offscreen Qt tests cover different paths. A completed physical GUI report requires an incoming connection to the GUI application on an approved private interface.

The subsequent end-to-end run used the interactive Windows GUI already permitted on the private network. With the example configuration, eight passengers, a 12-second horizon and 70 kg per passenger, **Start listening** opened the diagnostic window automatically. During service, the table showed Pine's queue and travel terms for G7, its predicted 46.571-second ETD and its selection. All eight passengers reached their destinations and exited in the simulation. The GUI finished at 63.830 virtual seconds and the board logged normal session closure.

The saved HTML evidence table matched all 190 JSONL records in device order, including 16 candidate evaluations, 79 scored legs, eight decisions and the closing footer. All eight decisions agreed with the PC responses and assignments. Sequence gaps, device drops and PC omissions were zero. The reported firmware ELF hash matched the locally verified trace build. Reports and raw UART evidence remain private.
