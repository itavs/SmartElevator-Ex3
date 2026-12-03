# Task 11D - live remote ETD execution

## Scope and authority

Owner-approved Task 11D integrates the real PC simulator with the reviewed Task 11C transport. It is a project implementation/timing convention, not an additional classroom requirement. The private PDF's Task 11 and final class contract remain authoritative. Architecture A, A-01..A-05, H-01..H-04, D-01..D-05, P-01..P-08 and B-01..B-05 remain intact. Official Task 11 is in progress. Task 11E hardware work and Task 12 are not started.

The PC owns original passenger generation/release, private trip/attempt links, physics/time, executable scheduling, retries, evidence, evaluation and output. Remote ETD selects an elevator only. No future Requests, private passenger identity, latent service draw or evaluation state is sent. Complete configuration including exact seed precedes Requests; seed is never used to reconstruct future demand.

## Endpoint and ownership

[AllocationEndpoint](../include/smartelevator/allocation_endpoint.hpp) is a minimal PC execution boundary: configure, readiness, owned complete observations, submit, sampled completion/watermark, close and stop. LocalEndpoint wraps the unchanged synchronous LocalAllocationAdapter. Existing local prepare/run/CLI APIs, both policies, comparison and event traces are retained.

[RemoteEndpoint](../src/pc_adapters/remote_allocation.cpp) implements that interface with one transport worker. It binds a loopback listener before returning, then the worker exclusively owns accept, socket and RemoteProtocolClient operations. A mutex/condition variable protects one command slot and one completion slot; a busy gate prevents overlapping operations. No borrowed simulator pointer enters the worker. No worker or socket mutates the PC engine, journal or registry. RunSession remains serialized on its owner thread; GUI widgets only consume owned bounded snapshots.

Each EndpointSample contains a monotonic watermark and at most one completion. Completion timestamp/publication and sample watermark are linearized under the same short mutex. Timestamp means completion of PC I/O/protocol validation/publication, not kernel packet-arrival time or ESP computation time. Network operations occur outside the mutex. This prevents the owner advancing beyond a completion that was already published and prevents GUI callback delay being mistaken for receipt delay. Timing tests inject an endpoint with a controlled monotonic clock/completion schedule and the actual existing allocation core.

Cancellation sets an atomic flag and wakes the worker. Socket select waits check that flag in at most 20ms slices while preserving each operation's original absolute deadline. Only the I/O owner closes its socket. Destruction stops and joins the single worker; no detach, unbounded worker creation or cross-thread mutable socket access. The 20ms slice is software configuration, not a measured OS/hardware shutdown guarantee. Bounded JSON work and STL/OOM/platform scheduling remain limitations.

Remote mode is explicitly ETD-only. Local nearest-source remains independent. No new class-contract policy field or alternative allocator is introduced.

## Lifecycle and authoritative observations

1. Prepare PC configuration, immutable original cohort, physical engine and registry; enqueue exact full configuration text. Setup remains at virtual time zero.
2. Accept one peer, HELLO, CONFIG and real CONFIG_READY. Capture every initialized elevator from SimulationEngine; await initial OBS_APPLIED.
3. Release due original Requests into an owned queue, at their original virtual timestamps and canonical input order. Physical failed pickups create the approved new attempt IDs through the same shared physical-fact processing path; identity/clocks remain in PC registry.
4. Choose the next released attempt only after previous assignment/post-plan synchronization is resolved. Capture a fresh all-elevator pre-request batch and await OBS_APPLIED.
5. Submit one unchanged Request. Continue physics, source releases and qualifying retry bookkeeping while awaiting its response.
6. At the mapped receipt boundary, validate identity and endpoint eligibility, retain the final choice and record truthful remote receipt. Append through the existing PC ServiceScheduler and accept through SimulationEngine.
7. Immediately after actual acceptance, capture every car's complete outstanding executable queue, including genuine duplicate floors and order. Send that newly captured batch and await OBS_APPLIED before another new Request.
8. Continue service through physical exit. Close the remote session gracefully after quiescence; report completed only when all originals exited and closure succeeded. Failures/cutoffs/cancellation remain explicit.

No stored pre-plan batch is substituted for a post-plan capture. Capture is a new engine.observe invocation; equal values/timestamps are valid. The existing engine remains the only source of actual physical facts; processing is engine step, journal record, registry update, then retry/follow-up work. The original local path uses that same fact-processing helper. No second scheduler or physical event stream exists.

Remote software admission retains 8192-byte framing, four elevators and 64 retained allocation attempts, including retries. Initial cohorts above 64 are rejected on PC; retry/history/queue/text/floor constraints can still reject a later operation explicitly. The released queue is bounded by min(64, RunSettings.max_attempts), with one separate in-flight attempt. There is no truncation, history eviction, reconnect or local fallback.

## Measured virtual-time convention

For each live remote wait, retain authoritative virtual time V and monotonic timestamp M at dispatch. A worker completion at R maps to V + (R - M), in seconds. Current pending progression uses the sampled monotonic watermark instead of R until a completion exists. It never uses calendar time, Request.time_s as receipt time, GUI callback time or playback speed. Pending response and live observation synchronization costs are reported as communication_delay_s; these intervals can overlap physical service and must not simply be added again to the objective.

Initial connection/configuration/initial observation setup is reported separately as setup_elapsed_s and excluded from passenger virtual time. Active idle periods also progress at live 1x. Effective pauses freeze authoritative virtual time; resumption establishes a fresh active anchor. Coordinator catch-up processes events at their proper virtual boundaries; delayed owner/GUI processing does not replace an already observed receipt timestamp. A new operation anchors at its actual dispatch on the owner context, not an invented earlier send.

Before applying a completion, drain every due physical/source event through its mapped boundary, including zero-duration transitions. At equal virtual time:

1. Already due physical facts in the existing engine order, including zero-time transitions.
2. Original releases in canonical input order.
3. Eligible retry bookkeeping and pending queue ordering.
4. Received remote Response application.
5. Existing scheduler proposal and actual physical plan acceptance.
6. Fresh complete post-plan capture/dispatch.

Only released attempts are queued/dispatched. No event is skipped by jumping directly over physical boundaries. Existing local equal-time behavior is unchanged. Negative/nonfinite/regressing monotonic values and mapped time outside the supported domain fail explicitly. A cutoff earlier than receipt stops before applying it; equal-time due physical/source work remains ordered before receipt. Cancellation never applies later completions. A known final Response remains available if later evidence/planning/synchronization fails.

Live TCP delay is nondeterministic. Repeated live objectives need not match bytewise. Compare allocation algorithms only under equivalent permitted histories and controlled timing; do not attribute communication cost to a better/worse heuristic. No global optimality claim is made.

## Idle and paused session maintenance

Task 11C's five-second complete-frame receive deadline is unchanged. A normal physical ride or effective pause can last longer. Therefore the owner periodically captures genuinely fresh complete observations after two monotonic seconds of otherwise idle contact and awaits the existing OBS_APPLIED. This is a provisional PC cadence, not a class requirement, new heartbeat message, timeout extension or replay/recovery. No new wire field/type is used.

During an active run these batches use the same measured-delay progression and barrier. While effectively paused, RunSession.maintenance services only fresh captures/ACKs at the unchanged physical time: it does not release Requests, execute physical facts or alter the objective. Paused housekeeping delay is separately recorded as paused_maintenance_s and excluded from live time. Resume/step waits for any outstanding maintenance ACK before reanchoring. If the owner is not serviced within network deadlines, the session can still fail explicitly; there is no liveness guarantee under arbitrary scheduling stalls.

Pure paused maintenance does not advance the coordinator action sequence. GUI presentation serials still update status. This prevents housekeeping from masquerading as a completed Single step. A requested remote step is visibly pending until its actual causal boundary; stale pre-step snapshots cannot re-enable Resume/Step prematurely.

## Pause, step, cancel and shutdown

Pause during an allocation/observation operation is pause pending. For an allocation action, effective pause follows receipt, plan acceptance and post-plan OBS_APPLIED, after all equal-time physical/source work. An idle pause is immediate. Single step performs one causal physical action or a released allocation action through its required synchronization, then remains paused. Idle maintenance alone does not satisfy that step. Resume is available after effective completion, not while a step is still pending.

Cancel has priority in every phase, stops transport activity and produces a cancelled result with the full original cohort. An already published matching Response is retained as an unapplied pending choice, never assigned to the registry during cancellation. Private pending-receipt monotonic/mapped timestamps survive an unapplied cutoff/cancel choice; they are not inserted retroactively into physical evidence or exported. Subsequent late responses are not applied. Reset/close uses the same cancellation and joined ownership. No long socket wait is performed on the Qt thread or inside physical event processing. Remote playback is fixed at live 1x; the speed selector is disabled and ignored by the remote worker path. Local controls and speed behavior remain unchanged.

## Truthful evidence, evaluation and CSV

An internal remote_response_received event records PC receipt/provenance at the mapped receipt instant. It means a remote allocation was received, not that the PC knows exactly when ESP computed it. No allocation_computed event is invented for remote execution. Existing local computation/receipt evidence is unchanged. Internal enum extension does not add any output.csv event value.

The exporter requires matching remote-run provenance for this alternative receipt stage and otherwise retains all successful-run evidence, every-stop, cohort, final-state and three-row checks. ASSIGN.time_s stays Request creation time; PICKUP/DROPOFF remain actual service timestamps. Unsupported retries, failures, cutoff/cancellation and incomplete service still fail export; C-02/C-03 are not universally resolved. No extra output file, column or external event is introduced. Evaluator still uses original passenger clocks and the fixed cohort. Remote UI withholds a full objective until confirmed successful termination; partial observed sums remain available.

## Headless usage

Build the existing host CMake project. From the root, start the PC first in one terminal:

```powershell
./build/task11b-headless/simulate_remote.exe examples/simulation-config.example.json 1 0 70 3333
```

Then start the real host peer in another terminal:

```powershell
./build/task11b-headless/allocation_transport_peer.exe 127.0.0.1 3333
```

Arguments: CONFIG.json COUNT HORIZON_SECONDS PASSENGER_KG PORT, optionally --output PATH for the existing safe exporter. Port 0 selects/prints an ephemeral port. This entry generates the ordinary supported original cohort and runs real physical service, unlike the independent synthetic Task 11C server. Bind is loopback only. Startup accept timeout is 5s by default; prepare the peer command promptly. Existing simulate and allocation_transport_server commands are unchanged.

## GUI usage

Select Remote ETD (loopback, live 1x), set the loopback port (0 = automatic), configuration/count/horizon/weight and Start. Start allocation_transport_peer with the displayed port. Setup, response wait, observation synchronization, pause pending/effective pause and failures appear in snapshot-derived status. The first metrics row is Remote ETD; the local nearest/comparison channel is not started. Playback is disabled. Existing local selections/default comparison remain available in separate runs.

No widget reads mutable socket/simulator state. The simulation owner services bounded work per tick and renders owned snapshots; repainting is not the simulation clock. A paused remote owner continues network-only maintenance. Close/reset/cancel interrupt blocked I/O. The test peer's artificial delayed modes are test-only, not production policies or latency measurements.

## Verification and remaining hardware gates

Actual results, defects found/corrected and firmware size are in [Task 11 evidence](TASK11_IMPLEMENTATION_PLAN.md). Deterministic tests use fake monotonic timestamps with actual allocation logic; real process tests use loopback and actual PC physics/remote core, without exact objective expectations. Qt tests cover responsive pending operations, pause maintenance beyond five seconds, safe step/resume, cancellation/reset and blocked close. Existing local/CSV/incremental suites remain intact.

Firmware is rebuilt because shared socket cancellation support changed; the simulator/endpoint/Qt implementation is PC-only. ESP32-S3, SDK v5.5.6, C++17, exceptions and disabled RTTI remain. No flash, serial, physical credentials, firewall or external-network operation occurred. No physical heap/stack/PSRAM, wireless latency, silicon numerical conformance or real PC-to-ESP demonstration is established. Application transport is plaintext and unauthenticated; session IDs are correlation only. Task 11E requires separately approved identified hardware and trusted isolated LAN testing. Task 12 is not started. No push is authorized for this milestone.
