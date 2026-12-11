# Task 11C - allocation transport protocol v1

## Scope and authority

**Task 11D implementation boundary:** the wire contract below is unchanged. [REMOTE_EXECUTION.md](REMOTE_EXECUTION.md) adds a PC-only asynchronous endpoint and real simulator integration. Optional atomic cancellation makes socket waits interruptible in 20ms slices without resetting/lengthening absolute deadlines. Fresh complete observation batches every two otherwise idle seconds maintain the existing session during long rides/pauses; these are new captures, not replays or new messages. Effective paused housekeeping does not advance virtual time. Task 11C evidence below remains historical; actual Task 11D results are recorded separately.

Owner-approved implementation milestone: Wi-Fi/TCP, PC server and ESP32 client. The unchanged private class contract governs SimulationConfig, ElevatorState, Request and Response. This document defines an internal carrier only; no classroom JSON field, CSV column, event, allocation algorithm or physical policy changes. The implementation uses the real portable AllocationEngine, not replacement decisions. [HLD](HLD.md), [LLD](LLD.md), [allocation method](ALLOCATION_METHOD.md) and [Task 11 record](TASK11_IMPLEMENTATION_PLAN.md) remain governing sources.

Task 11C established the protocol on host loopback. Task 11D integrated RunSession, scheduling, GUI, evaluation and virtual time. Task 11E subsequently demonstrated the same protocol with the physical board, first in the controlled harness and then with both simulator front ends. See the [physical validation record](TASK11_IMPLEMENTATION_PLAN.md#physical-validation). The owner approved [Task 11 closure](TASK11E_CLOSURE.md) within the official assignment scope.

## Framing and exact representation

Each frame is four bytes of unsigned big-endian payload length followed by exactly that many UTF-8 JSON bytes. Length must be 1..8192, excluding the prefix. Validate the prefix before reserving the payload. The decoder persists partial prefixes/payloads between reads; it handles coalescing and rejects truncation, invalid UTF-8, zero/oversized length and excess buffered work. Frame decoding and JSON decoding are separate checks.

Every envelope is a closed JSON object with exactly these six keys:

| Key | Wire type / constraint |
|---|---|
| version | JSON unsigned integer; supported value 1. Other versions terminate the session. |
| type | Nonempty UTF-8 string, at most 32 bytes; one of the message types below. |
| session | Nonempty UTF-8 string, at most 64 bytes. PC selects it in HELLO; all subsequent messages match exactly. Not authentication. |
| sequence | Canonical unsigned decimal **string**, 1 upwards independently in each direction. No leading zeros, gaps, duplicates or wrap. UINT64_MAX is reserved as exhaustion. |
| reply_to | Canonical unsigned decimal string. PC commands use "0"; peer replies echo the command sequence. OBS_APPLIED correlates to OBS_END. |
| payload_json | String containing the complete JSON text of one object, validated again after unescaping. It is not an additional classroom field. |

Example envelope for the empty HELLO control payload:

```json
{"version":1,"type":"HELLO","session":"ReviewSession1","sequence":"1","reply_to":"0","payload_json":"{}"}
```

Using a JSON-text string for payload_json intentionally incurs escaping overhead, counted in the 8192-byte envelope limit. It preserves original numeric lexemes, particularly an exact SimulationConfig.seed above binary64's exact-integer domain. The PC sends the original complete configuration text, without parsing and dumping its seed through double. The existing exact-seed configuration decoder is reused unchanged. Request floors, queue floors and persons use exact integer lexemes and checked canonical conversion, including mathematically integral decimal/exponent spellings. Sequence/correlation IDs never pass through double. Contract real-valued quantities remain finite binary64 values as in the existing core.

## Complete message definitions

Unless stated otherwise, control payloads are the empty object text `{}`. No additional keys are accepted in controls, Request, Response or ElevatorState. Configuration uses the existing strict decoder, including closed objects, ranges, optional fields and semantic validation. Payload names below refer to the existing private contract, not copied schema definitions.

| Direction / type | payload_json contents | Effect / response |
|---|---|---|
| PC -> HELLO | Empty object | First command only; establishes session, replies HELLO_ACK. |
| Peer -> HELLO_ACK | Empty object | Version/session accepted; allocator not yet configured. |
| PC -> CONFIG | Full original SimulationConfig object text | Once after HELLO. Includes exact seed and all supplied optional fields. |
| Peer -> CONFIG_READY | Empty object | Sent only after actual AllocationEngine.initialize succeeds and ready() is true. Not a TCP-send acknowledgment. |
| PC -> OBS_BEGIN | Empty object | Opens a fresh complete all-elevator batch. No immediate reply. |
| PC -> OBS | One ElevatorState object text | One distinct configured elevator per batch; preserves queue order and absent occupancy. No immediate reply. |
| PC -> OBS_END | Empty object | Requires exactly one member per configured elevator; then applies observations once, in received order. |
| Peer -> OBS_APPLIED | Empty object | All observations were accepted by the real engine; permits the next new Request. |
| PC -> REQUEST | One Request object text | One active allocation. Only released input supplied by caller. New IDs require the fresh batch barrier. |
| Peer -> RESPONSE | One Response object text | Actual shared-core result with unchanged request_id and eligible elevator_id; no route. |
| PC -> CLOSE | Empty object | Graceful terminal close except during incomplete batch; PC must not have a pending allocation. |
| Peer -> CLOSED | Empty object | Terminal acknowledgment followed by socket close. |
| Peer -> ERROR | Closed object: code (integer ErrorCode 0..8), message (string, at most 256 bytes), decision_may_exist (boolean) | Best-effort terminal semantic error; uncertainty is conservative. Not a new class-contract response type. |

ErrorCode order: invalid_input=0, unsupported_domain=1, resource_limit=2, infeasible=3, io=4, not_ready=5, conflict=6, session_fault=7, numeric=8. These internal numeric codes match the existing implementation enum; they are not external assignment requirements.

Malformed frames/envelopes close without relying on an ERROR response. A structurally decoded command that fails the session state machine receives a best-effort ERROR then closes. Any ERROR received by PC is terminal; its contents cannot certify service or authorize a replacement choice. A REQUEST error is conservatively marked decision_may_exist even when the failure may have preceded allocation. Socket failure may prevent any ERROR delivery.

## State machine, readiness and P-02

Peer states: hello -> configuration -> observations -> batch -> ready. A new REQUEST from ready computes a decision and returns to observations. Each later new decision requires OBS_BEGIN, every car's OBS, OBS_END and receipt of OBS_APPLIED. Explicit exact Request replays may use ready or observations and return the stored choice without consuming a fresh-observation barrier. CLOSE leads to closed; any violation/disconnect leads to failed. No transition recovers a failed session.

PC separately tracks greeting, configuration readiness, completed observation barrier, pending request and terminal status. It waits for each expected correlated acknowledgment. Sending CONFIG or OBS_END alone is never readiness. The PC controller owns no allocation engine and cannot choose a fallback.

The complete batch is buffered before any core observe call. Missing, duplicate or unknown members do not apply a partial batch. Semantic failure during core application may follow earlier valid observations; it makes the session terminal, sends no OBS_APPLIED and permits no allocation. This is fail-closed application, not rollback/transactional core mutation.

Transport sequence/session validation precedes every observe. An old duplicate frame is rejected before core.observe and closes the session; it is not silently ignored and retried. A genuinely fresh full batch with identical values and timestamps has new sequences and is accepted. Payload equality is not used as a freshness test. Regressing observation time fails the unchanged core validation.

**P-02 limitation:** controlled host fixtures prove ordered admission, single application and the batch acknowledgment barrier. They do not prove that states were captured after an actual accepted physical plan. Task 11D must capture fresh complete PC snapshots after plan acceptance and await remote application before dispatching the next allocation. No physical authority moves to the remote peer.

## Final assignments, replay and failure

One active Request is permitted. PC retains its Request while awaiting RESPONSE. It checks envelope version/session/sequence/reply_to, exact request_id, valid eligible elevator for both endpoints and unchanged previously accepted assignment. An unexpected or malformed reply fails the session and leaves pending uncertainty visible. It never computes a local replacement.

An explicit same-session replay uses a **new transport sequence** and the identical Request fields. The unchanged engine returns its retained final Response. A conflicting Request with the same ID fails; the original allocation is not replaced. Retained history is never evicted to make room. Transport-frame replay using an old sequence fails even if its body is identical. No automatic observation retry, reconnect, request replay after reconnect, recovery or policy switching exists.

The peer retains a computed choice before serialization/send where storage succeeds. A disconnect after computation does not prove PC receipt. The independent PC boundary preserves the pending Request and any prior accepted Response when failure occurs. There is no cross-session persistence/recovery in 11C. Extreme allocation failure can itself prevent recording/reporting; the outer application exception boundary closes resources rather than promising OOM recovery.

## Admission and memory budgets

These are provisional software admission choices, not classroom limits or measured hardware guarantees.

| Resource | Initial limit / treatment |
|---|---|
| Envelope / decoded payload JSON | Each at most 8192 bytes; escaping means usable class payload can be smaller. |
| JSON preflight | At most 256 value/container nodes, 12 nesting levels and 16384 decoded key/string/numeric text bytes per parse; duplicate keys rejected before DOM construction. |
| ID / session / type | 128 / 64 / 32 UTF-8 bytes. No truncation. |
| Allocation core | 4 elevators, 64 aggregate queue entries, 64 retained decisions, 8192 accounted text bytes, 128 explicit floor entries; same initial profile as 11B. |
| Observation batch | Exactly all configured elevators; at most 64 aggregate queue entries; buffer until complete. |
| Socket read | 512-byte chunks; partial frame bounded by advertised validated size. |
| Decoder API | At most 4*(8192+4) bytes per feed; at most 16 completed frames per feed; excess coalesced work explicitly rejected. |
| Socket write API | At most 4*(8192+4) bytes per call; protocol sends one frame at a time. |
| Listener / active requests | Backlog 1, one accepted session, one pending Request. Controlled tool closes listener after accept. |
| Transport deadlines | Default 5000 ms per complete frame receive/send/connect; one absolute deadline per operation, not reset by fragments. Test server accept 60000 ms; firmware Wi-Fi acquisition 20000 ms. These are wall-clock bounds, never virtual time. |

Memory includes raw frame plus decoded carrier text, SAX preflight sets/tokens, transient DOM, exact configuration decoder tree, owned config and its initialization copy, buffered states, core map/history, last Response, serialization copies, PC replay records, STL overhead, socket/TCP buffers, Wi-Fi/SDK runtime and exception machinery. Preflight limits bound admitted work, not allocator overhead or total peak heap. Socket buffers/Wi-Fi heap and stack need real-device measurement. The code does not enable or rely on PSRAM; 8MB flash is not runtime heap. Explicit admission failures never silently truncate history, queues or IDs.

## Executables and safe host reproduction

Build through the existing root CMake host configuration; no SDK is needed for PC. New targets: allocation_protocol (framing/codec), allocation_tcp (sockets/PC controller), allocation_peer (real allocator session), allocation_transport_server, allocation_transport_peer and transport_tests. The server does not link the decision engine. The peer uses the shared engine. Platform socket code is isolated from the unchanged core.

Run in two terminals from the repository root, substituting the existing build directory:

```powershell
./build/task11b-headless/allocation_transport_server.exe examples/simulation-config.example.json 3333
./build/task11b-headless/allocation_transport_peer.exe 127.0.0.1 3333
```

The server is an independent **nonphysical test harness**: full config, initial typed observations, two controlled released Requests, fresh synthetic batches and correlated decisions. It does not capture a physical plan or advance simulator time. Port 0 chooses an ephemeral port printed by the server; tests use that mode. No privileged port/external network is needed.

Default bind is 127.0.0.1 only. Later non-loopback use requires explicit `--bind-private RFC1918_IPV4` and an actually assigned private interface; 0.0.0.0/public binds are rejected. The host peer similarly requires `--allow-private` for a non-loopback RFC1918 destination. No firewall rule, DNS discovery, network scan or port forwarding is performed. Test execution in 11C uses loopback only.

## Firmware boundary and security

[ESP32 build instructions](../esp32/README.md) use the pinned SDK and an ignored build-local sdkconfig. The application compiles without credentials, and empty configuration returns an error before initializing Wi-Fi/NVS. Later authorized provisioning uses local Kconfig settings only; never commit generated sdkconfig, binaries containing credentials or passwords. No real credentials have been supplied in 11C. Passwords are not logged. Wi-Fi configuration is RAM-only; existing NVS is never erased as recovery.

The station requires an explicitly selected private PC IPv4 and WPA2-or-stronger password-protected Wi-Fi, connects once, serves one session and stops Wi-Fi/closes TCP on terminal exit. There is no reconnect loop. The compiled SDK/runtime libraries may provide additional capabilities; this application implements no public-internet operation, TLS, authentication or encryption at the application layer. Session IDs and sequence numbers provide ordering/correlation, not security. Use only a trusted isolated LAN for future authorized tests. The closure record documents physical Wi-Fi operation, controlled peer loss and request/response round-trip measurements. Driver resource reclamation and allocator-only computation time remain unmeasured.

The firmware references the real unchanged core and existing exact configuration decoder by source path. It links lwIP/Wi-Fi/SDK components, not Qt, PC physics, scheduler, generator, journal or CSV exporter. The file-loading function in the reused configuration translation unit is unused and discarded at link time. The separately selectable Task 11B diagnostic remains available; it is not a production fixed-request protocol.

## Verification

The actual host/firmware results and warnings are recorded in [Task 11 evidence](TASK11_IMPLEMENTATION_PLAN.md). transport_tests covers all 30 requested transport categories, including real TCP, real shared decisions, partial/coalesced frames, exact integer/seed handling, state readiness, duplicate suppression, fresh identical states, replay/finality, malformed peers, resource rejection, pending disconnect, deadlines and shutdown. Negative scripted peers test rejection, not decision correctness. Separate CLI processes also exchanged real decisions over loopback.

Task 11D integrated the simulator endpoint under the [approved timing and execution conventions](REMOTE_EXECUTION.md). Task 11E verified wireless operation, decision agreement and internal memory use on the ESP32-S3. PSRAM was disabled in the tested profile. C-02/C-03 remain Task 10 representation limitations under its restricted export policy. Neither transport logs nor synthetic success resolve them. Task 12 is not started.
