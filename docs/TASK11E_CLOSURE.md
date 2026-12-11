# Task 11E physical validation and closure review

The PC supplied origin and destination requests to the shared C++17 allocation engine on an ESP32-S3 over Wi-Fi/TCP. The PC retained the simulator clock, physical state, schedule and evaluation. This record supplements the [earlier diagnostic and one-passenger CLI and GUI demonstrations](TASK11_IMPLEMENTATION_PLAN.md#physical-validation) with measurements from 2026-12-11. The tested simulator and deployed project sources were at `5bee58d`.

## Physical setup and representative service

Windows identified the CH343 serial adapter. The boot UART identified an ESP32-S3 revision 0.2, ESP-IDF v5.5.6 and the SmartElevator application. Its printed ELF hash prefix matched the provisioned communication build. The station acquired an IPv4 address on the trusted LAN. The serial reset and boot capture were coordinated with each new listener. The working firmware connects once per boot.

| Full CLI run with the original communication image | Completed / originals | Virtual end (s) | Original call-to-destination sum (s) | Output |
|---|---:|---:|---:|---|
| Direct run | 8 / 8 | 63.889916 | 242.026991 | 8 assignments, 8 pickups, 8 drop-offs |
| Repeat with a passive capture on the PC Wi-Fi interface | 8 / 8 | 63.837864 | 241.900120 | Successful complete-run export |

Both runs used the public demonstration configuration, eight original passengers, a 12-second generation horizon and 70 kg per passenger. Both reached physical exit in the simulator. In the captured run Cedar received G1, G3, G6 and G8. Pine received G2, G5, G4 and G7. Replaying the exact captured configuration, observation batches and requests against a fresh **PC software peer** reproduced every reply, including the eight allocation responses. This comparison controls for the different observation histories that independently timed live simulations can produce.

## Decision boundaries and retained history

The [controlled server](../tools/peer_validation.cpp) compares protocol replies against a PC instance of the shared allocator session and checks the expected request and elevator IDs independently. The [fixture](../examples/task11-peer-validation.json) lists Z, B and A in that order. All three serve the same floors. With an empty queue, the pickup at 0 and destination at 2 cost 7 seconds for A and B at floor 0. Z's door opens 0.000000001 s faster, a difference of approximately 0.000000002 s over two openings.

| Controlled check | Physical result |
|---|---|
| 32 exact ties, with Z distant | A won each tie with B, despite appearing last in the configuration. |
| 32 near-equal scores, with B distant | Z won each comparison with A. The close scores remained distinguishable on this fixture. |
| Replay R0 after observations moved the advantage to Z | Returned its original A assignment. A fresh request under the changed observations selected Z. |
| Replay R0 again with 64 distinct requests already admitted | Returned A. The two replays consumed no extra unique-history slots. |
| Submit the 65th distinct request after a fresh observation barrier | The board returned a correlated resource-limit error and logged `Request history admission failed` on UART. The session terminated. |

The same boundary sequence also passed with the PC peer on loopback. The controlled server uses the existing wire codec to exercise the board's own limit: the ordinary simulator client enforces its own matching history limit before sending. Retention here covers exact replays within one live session. No cross-reset or cross-session persistence was tested or assumed.

## Physical interruption

The full PC simulator used the same inputs as the direct run and the board ran the original communication image. A debugger breakpoint in the PC transport client synchronized the electrical reset with its second pending request, G2. The first reply had already been received. The test asserted the CH343 reset line after G2 was registered as pending and immediately before its wire send, resumed the simulator and held the board in reset through the receive deadline.

The PC reported `Transport deadline expired`, 0 of 8 destinations, an incomplete result and a partial sum of zero. Requesting CSV export gave exit code 2 and created no file. The CLI printed an `Exported` prefix before the export precondition diagnostic; the filesystem and exit code confirmed rejection. The PC made no replacement local allocation. This test covers actual peer loss at dispatch. It does not determine whether a response lost **after** board computation would be retrievable across a reset.

## Wireless request/response latency

| Physical sample | Count | Minimum (ms) | Median (ms) | p95, nearest rank (ms) | Maximum (ms) |
|---|---:|---:|---:|---:|---:|
| Representative full simulation | 8 | 18.008 | 20.730 | 28.514 | 28.514 |
| Controlled server, including two successful exact replays | 66 | 16.939 | 18.217 | 22.295 | 56.006 |

The passive full-simulator capture was filtered to the board and the dedicated TCP port. TCP sequence numbers were used to reassemble frames and remove duplicate bytes. For each request the interval starts at the first captured outgoing request byte and ends when the complete correlated response was captured at the PC. The controlled server uses its monotonic clock around sending a pre-encoded frame and receiving the complete reply. Its 66 successful exchanges exclude the terminal rejection. Neither method isolates allocation CPU time. The eight-request p95 is the sample maximum; these are observations from one network, not latency guarantees.

## Communication firmware memory and restoration

The stock communication image only logs session outcomes. For this measurement the owner approved a temporary application-only flash and restoration. An isolated ESP-IDF v5.5.6 build used the same effective configuration, including the 8,192-byte main-task stack and disabled PSRAM. The measurement probe sampled immediately after the session handled each REQUEST, with the live Wi-Fi connection and allocator history in memory, before serializing the response. The startup diagnostic image was not used.

| Eight-passenger physical run, eight samples | Observed bytes |
|---|---:|
| Free internal 8-bit heap at first / last response preparation | 262,604 / 260,552 |
| IDF minimum-free internal 8-bit heap counter | 255,444 at all eight samples |
| Largest free internal 8-bit block | 217,088 at all eight samples |
| Main-task stack high-water mark (smallest remaining space) | **480** at all eight samples |

The probe used `heap_caps_get_free_size`, `heap_caps_get_minimum_free_size` and `heap_caps_get_largest_free_block` with `MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT`, and `uxTaskGetStackHighWaterMark(nullptr)` on the serving task. All eight passengers completed and UART recorded a normal close. The 480-byte stack margin is small. It describes the instrumented task through the sampling points. It does not qualify worst-case stack depth, all Wi-Fi tasks, post-close behavior or larger profiles. The latency measurements above were taken separately on the original image.

Before writing, the on-device partition table matched the local reference. Secure Boot and flash encryption were disabled. The full 1,536,000-byte factory partition was read and verified and its application bytes matched the provisioned binary. Both writes targeted that partition at `0x10000`. After the load test the full saved partition passed device digest verification. UART again reported the original ELF prefix `700dfd031` and a fresh one-passenger remote run completed and closed normally. No bootloader, partition-table or NVS flash operation was issued. Provisioned binaries and the partition backup remain private.

## Regression and formal closure

The Windows headless build passed **22/22** CTest entries and the Qt build passed **24/24**, including software-peer tests on an isolated host-only adapter. The redesigned GUI was not rerun against the board in this campaign. The previous nominal GUI result is owner-confirmed physical evidence.

**The owner formally approved Task 11 as complete within the official assignment scope on 2026-12-11.** The original allocator served the full PC simulation over Wi-Fi, including a representative multi-passenger run. The requested physical conformance, history, disconnect, latency and memory checks have evidence. The 480-byte minimum observed on the instrumented main task is an engineering limitation. Recheck stack headroom under representative load after changes to the firmware, input profile or SDK. Long-duration operation, other boards or networks, cross-reset recovery, and allocation CPU time have no measurement in this campaign. Task 12 has not started.

Private evidence includes UART boots and session outcomes, CLI and CSV results, the filtered capture and replay summary, controlled-server replies, the synchronized interruption log, individual memory samples, factory readback and flash verification records. Raw captures, device/network identifiers, firmware binaries and provisioned settings are excluded from Git.

## Reproducing the checks

From the repository root, set `$bin` to the Windows host build directory. The private bind address must belong to the trusted PC interface configured on the board. Start each listener before resetting the board. Use a fresh destination for each CSV.

```powershell
& "$bin/simulate_remote.exe" examples/simulation-config.example.json 8 12 70 3333 --bind-private $pcLan --output $newPrivateCsv
& "$bin/allocation_transport_server.exe" examples/task11-peer-validation.json 3333 --bind-private $pcLan --validate-history
```

For the host-only control, omit `--bind-private`, use port 0 and run `allocation_transport_peer.exe 127.0.0.1 <reported-port>` in a second terminal. The final history error is intentional in this fixture. An exploratory Python listener timed out after Wi-Fi association. The native project server completed the physical tests on its existing permitted listener. Firewall rules were unchanged.
