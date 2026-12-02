# Task 8 implementation plan and Task 8A/8B/8C evidence

## Status and authority

Task 8 is **COMPLETE, independently reviewed and published** at `1cce4d8fd76af8d2370a8badff806adb9c14e8bc`, including Task 8C GUI/incremental integration and the focused trace-portability correction. The historical 8B baseline is `da52a9cc04faf6ef31b619d9cef2b206197c8adc`. Approved policies and the verification record below are unchanged. Task 9 subsequently received separate documentation/verification/local-commit authorization; see [TEST_STRATEGY.md](TEST_STRATEGY.md). Its publication remains a separate gate. Tasks 10-12 have not started.

Authority: official PDF page 2 Task 8, the final private class contract, [HLD](HLD.md), [LLD](LLD.md), [Task 2](OPTIMIZATION_PROBLEM.md), [Task 5](ALLOCATION_METHOD.md), [Task 6](SIMULATION_PARAMETERS.md), [Task 7](REQUEST_GENERATOR.md), [decisions](DECISIONS.md), [contract status](CONTRACT_STATUS.md) and the owner's Task 8B/8C instructions. H-01 through H-04, Architecture A, A-01 through A-05, D-01 through D-05 and P-01 through P-08 are unchanged. B policies are approved project conventions, not extra lecturer requirements or new contract fields. Original sources remain private. Historical status text in older specifications does not override subsequent owner approvals.

## Task 8A modules and inventory

| Boundary / files | Implemented responsibility |
|---|---|
| `include/smartelevator/domain.hpp` | Existing Task 7 values preserved; minimal variant-backed Result supports values and void success (`monostate`), with explicit internal errors. |
| `include/smartelevator/allocation_values.hpp`, `src/allocation_core/values.cpp` | Plain Request/Response/state views, typed validation, unsigned UTF-8 ordering, movement and expected clamped-normal estimators. |
| `include/smartelevator/allocation_engine.hpp`, `src/allocation_core/engine.cpp` | Portable run-scoped ETD/baseline core, observations, prediction shadows, finite replay history and resource admission. |
| `include/smartelevator/local_allocation.hpp`, `src/pc_adapters/local_allocation.cpp` | Direct local configure/readiness/observe/submit/poll endpoint. Owns its core and one pending response. |
| `include/smartelevator/scenario_source.hpp`, `src/pc_simulation/scenario_source.cpp` | PC-only immutable original cohort, whole-input validation and individual canonical release. |
| `tools/allocation_harness.cpp` | Nonphysical executable joining existing JSON decoding/generation, source and local endpoint with explicitly synthetic observations. |
| `tests/allocation_values_tests.cpp`, `tests/allocation_tests.cpp`, `tests/allocation_integration_tests.cpp` | Numeric/value, algorithm/state and PC-boundary tests respectively. |
| `CMakeLists.txt` | Separate allocation_values, allocation_core, local_allocation and scenario_source libraries; harness and CTest targets. Existing Task 7 targets retained. |

`allocation_core` links only allocation_values/elevator_domain. It cannot access JSON parser types, files, Qt, SDKs, transport, generator, original cohort, private logical trips or evaluation. It owns the full validated configuration including exact seed text but never reads seed for choice or sampling. The PC harness links generator/configuration separately; that does not add them as core dependencies. No generic event bus, framework or physical interface mock was added.

## Core behavior and approved policy trace

| Policy | Implemented behavior |
|---|---|
| D-01 / P-02 | Initial reports from every configured car required. One new choice invalidates all refresh gates. Fresh complete ordered reports replace raw queues and absorb that car's shadow, including equal-time identical reports. Replay history remains. |
| D-02 / P-01, P-03, P-04 | Stream raw stops in order, including repetitions; nominal rest-to-rest travel and doors; omit unknown anonymous passenger service and expose uncertainty. Append shadow source/destination service when unabsorbed; incoming trip ends at destination door opening. Nominal reference is the maximum received report/released Request timestamp, not actual decision time. |
| D-03 / P-05 | Prefer candidates without positive full/no-prior-opportunity evidence; then minimum nominal residual ETD. A reported full car with prior modeled work remains unmarked; all marked cars remain usable if necessary. Unknown capacity is not empty. |
| D-04 / P-06 | Endpoint eligibility, exact finite score comparisons, exact unsigned UTF-8 ID ties; immutable per-attempt choice, identical replay and conflicting-payload rejection. A new retry ID is a distinct attempt, with no inferred parent. |
| D-05 / P-07, P-08 | Invalid/unsupported input, unmet refresh, session faults, numeric or resource failure are explicit internal errors. No baseline fallback, silent candidate omission, history eviction or orphan final shadow. |

Movement uses triangular `2*sqrt(d/a)` when `d <= v*v/a`, otherwise trapezoidal `d/v + v/a`. The implementation compares square-root terms to avoid overflow in the branch test. Zero distance is zero. Service uses `E[max(min, X)] = mean - (mean-min)*Phi(z) + std*phi(z)`, with `z=(min-mean)/std`; std zero returns mean. Invalid/nonfinite/unrepresentable costs fail explicitly. Ranking residual durations avoids losing near-ties by adding a large common reference time. The predictor is a heuristic, not a guaranteed completion time, executable schedule or global optimum.

Nearest-source is selected explicitly at run initialization. It uses exact unsigned integer floor distance, the same endpoint/session rules and ID ties; it ignores queues, speeds and ETD capacity preference. No mid-run policy switching is exposed.

Observations preserve per-dimension optional occupancy, ordered/repeated floors and capture time. Regressing timestamps or invalid/contradictory observations fault new choices and retain prior raw state. Final replay still works. Valid delayed observations remain nominal anchors; no invented timeout, age penalty, motion or door extrapolation is used. Diagnostic state exposes missing occupancy, unknown phase, anonymous-service omission, refresh/shadow status, capture time and common nominal reference.

**P-02 is a caller guarantee, not something inferred from JSON fields.** The local adapter forwards observations; it cannot certify capture after real plan acceptance, complete remaining queue or single delivery. The synthetic harness deliberately supplies the approved order; that is not proof a real scheduler accepted anything. Task 8B now enforces this at RunCoordinator/ServiceScheduler/SimulationEngine boundaries as documented below. Task 11 must establish equivalent remote dispatch/readiness. If it cannot, stop that integration rather than change reconciliation silently.

At most one shadow can exist under this profile; no new choice proceeds until all refreshed. At the next new choice the previous shadow has been absorbed. Historical final choices are never re-added as physical work. Queue disappearance/shared stops cannot establish pickup, completion or physical exit; no lifecycle events are manufactured.

## Admission, numeric and time boundaries

- CoreLimits explicitly bounds fleet count, retained queue entries, history entries, logical retained text bytes and explicit floor-list entries. These are caller-selected platform support budgets, not external JSON fields or future scenario length. A full-run map retains parsed fields and final responses; pending valid attempts also retain conflict identity. No eviction or hash-only substitute is used.
- Text accounting is a logical payload budget, **not a measured heap ceiling**. Map/string/vector overhead, capacity slack and transient copies need board-specific measurement. The harness's generous PC limits are not ESP32 promises. Floor ranges stay compact; lists are normalized without dropping duplicates.
- Expected errors use Result, not exceptions. Allocating boundaries catch `bad_alloc`; atomic finalization constructs response storage before nonthrowing moves/shadow updates. Adapter transfer cannot allocate after a new final choice. Resource-limit tests do not inject a real exhausted heap. Error-message construction and the C++ runtime itself still need available memory; a no-exceptions ESP-IDF build needs compatible allocation-failure handling before Task 11 deployment. No firmware compilation or board memory bound has been verified.
- Floors use signed 64-bit values. Baseline distances use exact unsigned 64-bit subtraction. ETD rejects leg distances above `2^53-1`, rather than round large integers silently. Finite binary64 physical values are the supported scoring domain; very small speeds/large totals can produce explicit numeric errors. Math-library near-tie conformance needs cross-toolchain verification.
- Task 7 Request retains **exact integer milliseconds**. OnlineRequest represents the same four external Request fields with finite binary64 seconds and accepts sub-millisecond times; it does not introduce a millisecond schema restriction. The bridge admits generated time_ms up to `2^52-1`, ensuring adjacent admitted milliseconds remain distinguishable after division by 1000. Seconds can still be rounded binary64 approximations. Larger generated times remain serializable by Task 7 but are explicitly unsupported by this 8A bridge; the entire cohort is rejected, never truncated.
- Original exact times remain in ScenarioSource. At the 8A gate, time/evaluation mapping remained open. Task 8B now supplies the bounded physical clock, cutoff arithmetic and explicitly approved ideal local timing below. General decimal CSV import remains unsupported; synchronous invocation alone does not establish a universal grid or remote latency.

With D distinct attempts, E cars, Q=max(1, maximum queue length) and total shadow count P, selection streams each eligible queue once: O(EQ + P) numeric work plus O(log(D+1)) map comparisons, floor membership checks (O(E log(L+1)) for maximum explicit list length L), request validation and ID-byte comparison costs. P <= 1 under P-02. Storage is O(E + sum(q_e) + P + D) records plus configuration lists and text. Observation lookup is O(E), queue validation/copy O(q_e log(L+1)); history is not rescanned. Cohort preparation is PC-only, with O(N log N) ID-set work plus per-request validation/eligibility and O(N) retained records. Release is one copied Request, not a future batch to the allocator.

## Local endpoint, release and harness

configure succeeds only after this local core actually initializes; isReady reports initialization/session readiness, not that initial/post-plan observations have arrived. allocate still enforces those gates. submit stores one response; another submission while unpolled fails. poll consumes the adapter copy, not the core's final history. Replay returns the fixed choice. No physical receipt timestamp is fabricated by poll.

ScenarioSource accepts the generated validated subset, rejects duplicate IDs, invalid endpoints, unsupported times, impossible original service and noncanonical input as whole-input errors. It never silently filters the cohort. Originals are immutable and retained independently of allocations. Canonical order is exact time_ms then unsigned UTF-8 request_id. releaseNext accepts a nondecreasing **caller-supplied boundary**, releases at most one due Request and leaves later entries private. A const originalCohort view exists for PC evaluation/preparation only and is never supplied to the core. In Task 8B, RunCoordinator generates/releases runtime retries and TripRegistry preserves original identity/clocks; ScenarioSource remains solely the original-cohort boundary.

The harness loads the existing original JSON example and generates two originals, establishes all initial observations, releases one, obtains/replays a final choice, rejects contradiction, supplies controlled fresh queues, then releases the next. A separate invented two-car example verifies ETD chooses B while nearest-source chooses A. Synthetic state time zero is deliberately a historical nominal anchor, not a simulated decision timestamp. The harness emits no output.csv, physical service events or fabricated success. It is not a simulator, scheduler, evaluator, GUI or remote host.

## Task 8A build and executed verification (historical)

Verified on 2026-12-02 with existing Windows GCC 16.2.0, CMake/CTest 4.3.1 and Ninja, C++17 Debug. No installation/download was performed. With tools on PATH:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/allocation_harness.exe examples/simulation-config.example.json
```

Existing CLion-bundled CMake/CTest/Ninja and MSYS2 UCRT64 compiler were selected by executable paths on this host. CMAKE_CXX_COMPILER and CMAKE_MAKE_PROGRAM may be needed locally; machine-specific paths are not project settings. An additional fresh `build/8a-clean` configure/build/test checks independence from stale build products. All build/run artifacts stay ignored under build/.

| Executed CTest target | Evidence |
|---|---|
| allocation_values_tests | Result<void>, zero/triangular/trapezoidal travel, branch continuity, clamped expectation including std zero, nonfinite/overflow rejection, UTF-8 comparator and generated-time bridge boundaries. |
| allocation_tests | 168 assertions: initialization, duplicate IDs, sparse/negative floors, missing reports/occupancy, queues, source/destination/speed choices, ETD versus baseline, risk counterexamples, exact/near ties, shadows/shared/repeated stops, equal-time fresh reports, stale fault/replay, conflicts, retry IDs, infeasibility, numeric and storage failures with no orphan shadow, extreme exact baseline distance. |
| allocation_integration_tests | 95 assertions: actual local initialization/readiness, outbox/poll, replay/conflict, controlled refresh, generated original cohort, individual equal-time release, fixed cohort, future hiding, regressing cutoff, invalid/duplicate/infeasible/oversized cohorts, same visible history with changed future suffix and changed seed. |
| allocation_harness | Actual executable, two generated releases and controlled observations; final replay/conflict and ETD B versus baseline A demonstrated. |
| config_tests | Existing Task 7 regression: 58 configuration mutations plus exact-seed/resource checks. |
| generator_tests | Existing deterministic generation/serialization and domain regression. |
| generator_boundary | Existing plain-value generator boundary without JSON/platform dependencies. |
| cli_reproducibility | Existing separate-process deterministic CSV, refusal/invalid-output and zero-cohort regression. |

All eight CTest entries passed, including in the fresh build. Automated documentation checks passed for 20 local Markdown links, five consistent tables, balanced fences and whitespace; the existing marked parser also parsed all three updated/new Markdown documents into HTML. No Mermaid diagram was added or changed, so no new Mermaid syntax required validation. This is structural parsing, not visual GitHub rendering verification. These are host unit/component tests, not physical end-to-end tests, allocation-quality benchmarks, GUI/ESP32 tests, actual heap-failure injection or Task 9 completion. The standalone allocation_tests link only the portable libraries. Test counts are assertion counts only where explicitly instrumented, not invented scenario totals.

## Approved Task 8B policy register

The owner's Task 8B instruction explicitly approves the following policies. The former 1 ms local response delay, periodic 1 ms retries, default 100-attempt rule and universal 70 kg default were NOT adopted.

| Policy | Approved behavior and implementation refinement |
|---|---|
| B-01 | Empty, stationary, closed-door initial cabins at configured initial_floor. RunSettings requires positive finite passenger weight; every original keeps it across attempts. Actual person and kilogram limits govern boarding, with a private entry reservation. Capacity is released only after physical exit. Physical infeasibility does not invalidate the class configuration or remove an original. |
| B-02 | ServiceScheduler appends one source/destination pair after accepted work. SimulationEngine validates a revision/prefix and atomically accepts the full plan, preserving active phases. No stop merging or earlier-work reordering. Failed pickup removes only that attempt's future unfulfilled work. |
| B-03 | SimulationEngine owns event-driven binary64 virtual time. Local computation/receipt share the current virtual instant, with distinct causal evidence; CPU wall time does not advance the clock. Original exact timestamps stay separate. Zero-duration transitions use phases/ordinals, never epsilon. |
| B-04 | Failure creates a new uniquely reserved attempt at failure time. Its release waits for an unused, physically evidenced capacity opportunity. Completed exits advance capacity epochs; an already capable alternative may supply an initial opportunity. No periodic retries or unchanged-state spin; quiescence/guards/cutoffs preserve unfinished originals. |
| B-05 | Stable private standard-normal latent per original, from a domain-separated seed/ID protocol. Apply the selected elevator's parameters and clamp; reuse the applicable duration for entry and exit and across retries. Demand draws and physical event order do not consume this service stream. |

The precise opportunity-token, equal-time tie, sampled-value and support-limit details below are implementation refinements within these approvals. No allocation rule or external schema is changed.

## GUI/tooling gate history and verified Task 8C setup

The 8B scan did not find Qt on PATH, in C:/Qt or inspected MSYS2 Qt CMake directories. The 8C audit confirmed a matching x86_64 MinGW/UCRT64 compiler and an inspectable targeted package transaction. Under the owner's conditional authorization, only Qt base and 14 new dependencies were installed; no package upgrade, removal or compiler replacement occurred. Qt 6.11.2-2 was built with UCRT64 GCC 16.2.0-3; the existing compiler remains GCC 16.2.0-4. CMake 4.3.1/Ninja 1.13.2 configured and built a separate Widgets smoke target, and its real Windows window loaded qwindows successfully before the application GUI was developed. No Qt Creator installation was found in the audit; it is not required. Exact provenance, licenses, runtime and build instructions are in [GUI_USER_GUIDE.md](GUI_USER_GUIDE.md).

The implemented GUI retains Qt 6 Widgets/QGraphicsView. Widgets/graphics stay on the GUI thread; the worker serializes run state and delivers immutable owned values. Display coalescing is bounded and does not coalesce evidence. Presentation interpolates committed motion segments and door phases only. Shutdown requests interruption, cancels pending work and joins the thread. The local deployed-folder launch also succeeded without the kit on process PATH, with application-local Qt and qwindows modules verified. This is not a clean-machine installer or redistribution verification.

## Review gates and downstream evidence

Tasks 8B/8C passed independent owner review and were published, with the final Task 8 commit identified above. Full configuration/readiness, one-in-flight P-02 queue completeness, original-clock retry tracking and plan failure handling remain exercised with actual engine events. GUI evidence includes actual Windows interaction as well as offscreen Qt Test; it does not verify firmware or remote latency. Current Task 9 evidence is recorded separately in [TEST_EXECUTION_REPORT.md](TEST_EXECUTION_REPORT.md).

**C-02 and C-03 remain unresolved Task 10 output-compatibility dependencies.** The internal journal retains actual stops, failed pickups, boarding, destination completion, physical exit and unfinished-run evidence. This alone does not fulfill Task 10. No STOP event, extra CSV columns, fabricated success rows or alternative output file is introduced. No output.csv writer is implemented.

## Task 8B source and ownership inventory

| Files / target | Responsibility |
|---|---|
| `simulation_values.hpp`, `pc_simulation/simulation_values.cpp` / pc_simulation_values | Explicit RunSettings, checked time addition, private deterministic service transform, plain internal evidence/lifecycle values. |
| `evidence.hpp`, `pc_simulation/evidence.cpp` / pc_evidence | TripRegistry owns original passengers and attempts; EventJournal owns immutable ordered evidence; Evaluator reads cutoff-bounded evidence over the fixed original cohort. |
| `simulation_engine.hpp`, `pc_simulation/simulation_engine.cpp` / pc_physics | SimulationEngine exclusively owns physical runtime, clock, accepted work, load/reservations and event IDs. ServiceScheduler proposes append-only plans. |
| `run_coordinator.hpp`, `pc_simulation/run_coordinator.cpp` / pc_run | RunCoordinator assembles source, local adapter, scheduler, engine, registry, journal and evaluator; sequences release, receipt, plan acceptance, snapshots and retries. |
| `tools/simulate.cpp` / simulate | Headless console demonstration with explicit weight and policy. Uses the existing JSON loader/generator, not a new data contract. |
| `tests/simulation_test_support.hpp`, `simulation_values_tests.cpp`, `physical_simulation_tests.cpp`, `simulation_run_tests.cpp`, `simulation_cli_test.cmake` | Focused evidence/numeric, physical, integrated-run and separate-process checks. |

Headers are under `include/smartelevator/`; source paths in the table are under `src/`. Headless targets do not link Qt, ESP-IDF or transport. Existing allocation-core sources, Task 7 implementation and approved architecture/algorithm specifications remain unchanged. No full RunCoordinator/physical interfaces have been placed in allocation_core.

## Physical execution and accepted work

Each engine-owned car stores a rest floor, current phase, due time, motion start/duration/acceleration/cruise parameters, ordered private visits, onboard manifest and physical load. Its position is computed analytically at the engine's current time using the acceleration/cruise/deceleration segments. Arrival is at rest. Continuous position never enters ElevatorState. During motion its floor is the last crossed existing building floor: ascending uses the preceding floor, descending the following one. Sparse building identifiers remain coordinate distances, not compressed indices. Passing non-service floors produces no actual-stop event.

Phases are idle, ready, moving, opening, service-begin, entering, exiting and closing. Door-open completion precedes the associated pickup check or destination-completion fact at the same virtual timestamp. A successful source check reserves both capacity dimensions during entry; actual onboard aggregates change at entry completion. At destination, the objective completion occurs before exit; the passenger continues to consume capacity until exit completion. Every visit closes doors before the next, even repeated floors. Permitted zero durations advance causal phase rather than invent time.

The production scheduler appends source then destination, preserving all existing work and active motion/service. This deliberately simple policy generally serializes trips on each car, limiting ride sharing. The physical engine also validates general append-only suffixes with source-before-destination precedence; a direct-engine test interleaves pickups to stress real full-capacity failures. That test is not an alternative production scheduler and generates its outcomes through actual engine steps, not fabricated journal facts.

Plans carry an internal revision and complete work list. Prefix mutation, stale revision, duplicate attempt, missing/changed source-destination pair, unsupported endpoints or resource overrun reject before accepted physical work changes. Throwing storage copies precede plan mutation. Final allocation/response evidence remains when a plan fails; coordinator stops with retained obligation rather than reassign. A failed pickup keeps its actual source stop until closure and removes only its own future work. Other commitments stay intact. External queue includes the active visit until closure plus all remaining accepted visits, preserving repetitions; it is never a private passenger manifest or a lazy next-stop list.

## Virtual clock, causality and P-02

Engine advanceTo cannot regress, exceed the declared range or skip a due physical fact. Each step chooses the earliest due event; completed exits win independent equal-time ties, then unsigned UTF-8 elevator ID. Causal child phases become due at the same time when appropriate and are still processed after their parent. Engine physical IDs and journal vector order provide deterministic ordinals. A finite transition/evidence resource guard detects runaway zero-time processing without an epsilon increment.

RunCoordinator drains due physical facts, records each immutable event, updates TripRegistry once, then performs follow-up work. Due original Requests are exposed individually in canonical order. A local allocation is computed and received at the same current virtual instant; creation, release, computation, receipt and plan acceptance have separate evidence records even when times coincide. No artificial delay or wall-clock mapping exists. After the engine accepts a plan, coordinator captures and logically delivers a new complete state for EVERY car before any next new decision. It also captures fresh current state before allocation. These are actual captures, not cached snapshot replay; capture never advances time. Engine-produced complete queues enforce P-02, including equal-time identical fresh captures. Private weights, trip links and future source data never cross this boundary.

Only original generated/validated integer-millisecond scenarios are imported in this milestone. Exact time_ms remains in the fixed cohort; conversion to finite binary64 physical seconds is explicit and preserves distinct admitted milliseconds. OnlineRequest/core itself is not restricted to that grid. No general arbitrary-decimal CSV importer or silently rounded external timestamp support is claimed. Evaluation subtracts exact original milliseconds in extended precision from the observed physical destination timestamp and reports a binary64 sum. Physical arithmetic is a finite approximation, not exact real arithmetic.

## Event-driven retry rule

An actual failed pickup first passes engine -> journal -> registry. Coordinator then reserves a new globally unique attempt ID, linked privately to that same original; its Request creation time is the failure instant. Pending retries are not submitted. Original IDs, including unreleased originals, are privately reserved solely to prevent collisions; no information about them reaches the core.

For each original, track spent `(eligible elevator ID, completed-exit epoch)` opportunity tokens. A car supplies a token only if it serves both endpoints and its actual current capacity, including entry reservations, can hold the passenger. An exit increments that car's epoch. A pending retry wakes if at least one available token has not previously been consumed for that trip. On release consume ALL currently available tokens, preventing alternation between unchanged alternatives. The already-capable alternative's initial epoch may trigger once; elapsed time, report reception or loop iteration alone cannot regenerate it. Due originals take precedence over retry dispatch; waiting trips use stable original-cohort order. No prior final assignment changes.

This is an opportunity-based release policy, not proof that the allocator will choose the physically capable car. Hidden passenger weight stays private. A policy can repeatedly prefer an unsuitable car after real new progress; each attempt remains final, and eventual quiescence is reported incomplete. No hardcoded retry delay or 100-attempt semantic exists. An explicit run resource budget may terminate execution without declaring failed attempts to be completed passengers. Tests exercise an actual alternate-car successful retry after exit, while another original remains truthfully unfinished.

## Private service-randomness protocol

Protocol `SmartElevator-Service-v1` is independent of Task 7 PRNG consumption. For each original ID, UTF-8 encode the concatenation `SmartElevator-Service-v1:<seed byte length>:<canonical seed>:<ID byte length>:<ID>`. FNV-1a 64-bit starts at 14695981039346656037, XORs each byte then multiplies by 1099511628211 modulo 2^64. Apply two SplitMix64 steps: add 0x9e3779b97f4a7c15; xor-shift 30/multiply 0xbf58476d1ce4e5b9; xor-shift 27/multiply 0x94d049bb133111eb; xor-shift 31. For each word use the upper 52 bits: `u=(bits+0.5)/2^52`, strictly inside (0,1).

Use Box-Muller `z=sqrt(-2*log(u1))*cos(2*pi*u2)`. Store z privately with the original, independent of retry IDs and event order. The applicable elevator duration is `max(min, mean+std*z)`; std zero yields mean. Entry and exit use that SAME duration. Changing elevator can legitimately change the duration, while the same original latent/weight remains across policy comparisons. The protocol is a deterministic finite pseudorandom approximation, not a cryptographic mechanism or proof of independent continuous samples. Standard math-library rounding may differ across toolchains; only same-host reproducibility is verified. An independent Python implementation produced the checked seed-73129/G1 reference z=0.27052313504345959.

## Evidence, evaluation and unsuccessful runs

Journal records internal occurrence and actual observation/receipt time, physical source ID, causal order and private trip/attempt references. Physical kinds require a nonzero engine event ID; PC orchestration kinds do not impersonate physical facts. Journal and registry reject repeated/out-of-order physical IDs. If recording fails, execution stops and cannot certify a complete audit/objective. This does not simulate recovery after host allocation failure.

observedThrough filters actual occurrence AND receipt time; Request creation time is retained separately. An external ASSIGN row's creation timestamp is never used to backdate evidence. Evaluator uses that view over ALL fixed original passengers. It sums destination-open time minus the original call, counting a successful retry once and retaining infeasible/uncompleted originals. It reports partial_sum separately and exposes total_s only when every original has observed destination completion and the evidence is intact. A run cut off after all destinations but before an exit may have a valid complete-cohort DESTINATION metric while RunOutcome remains cutoff; it is not claimed fully physically completed. The runner's successful outcome also requires actual exits and physical quiescence.

Preparation/domain errors return explicit Error. Once execution starts, planning/session/numeric/resource failures return an unsuccessful RunResult with retained registry/journal whenever report storage is available. A received final Response is retained privately in pending_response until plan acceptance and refresh finish, including when the evidence budget prevents recording receipt; this preserves the obligation without pretending the journal is complete. Quiescence with unfinished originals, weight-infeasible originals and explicit cutoffs have distinct diagnostics. If final report allocation itself fails, no complete result is claimed. There is no guessed allocation, cohort filtering, implicit eviction or invented PICKUP/DROPOFF. Console diagnostics are not a competing external output format.

## Supported domain, resources and complexity

- Physical floor coordinates are supported within +/-1,000,000, speeds and accelerations within [1e-6,1e6], with configured door times and all applicable sampled service values finite and within the declared run time. Unsupported longest legs are rejected before execution. These are explicit implementation limits, not schema-invalidity rules.
- Default declared max_time_s is 1e9; RunSettings can choose a smaller positive finite maximum and an optional cutoff within it. Positive door/service durations that cannot advance binary64 at that maximum are rejected in preparation; legitimate zero durations remain valid. Every later addition checks finite range and positive progress. Aggregate execution exceeding the maximum stops explicitly incomplete.
- Default internal guards: 1,000,000 evidence/transition records, 100,000 Request attempts, 200,000 accepted remaining stops. They are explicit support budgets, not success/failure definitions, hidden demand count or new SimulationConfig fields. Portable core budgets remain fixed at up to 1024 cars, one million explicit floor entries, declared queue/attempt guards and 16 MiB logical text; these are not measured heap limits.
- Full-run evidence and attempt history are retained. The PC holds original input plus registry; evaluation creates a bounded copy of visible evidence. Actual heap includes strings, vectors/maps/sets, transient plans and copies; out-of-memory fault injection is not claimed.
- Selecting a physical event scans E cars. Plan validation/copy scans queued work and copies accepted attempt-ID history; repeated append is potentially quadratic over a large run. This favors a clear atomic implementation for assignment-sized demonstrations, not a high-throughput guarantee at the resource ceiling. Event processing, registry and evidence are headless and serialized. No GUI frame rate or thread owns time.

## Task 8B executed verification and demonstration

Verified on 2026-12-02 using existing GCC 16.2.0, CMake/CTest 4.3.1 and Ninja, C++17 Debug. No dependencies were installed. Commands below assume those tools on PATH; local executable paths were used on this Windows host.

```powershell
cmake --build build
ctest --test-dir build --output-on-failure
./build/simulate.exe examples/simulation-config.example.json 20 30 70 both
cmake -S . -B build/8b-clean -G Ninja -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_CXX_FLAGS=-D_GLIBCXX_ASSERTIONS -D_GLIBCXX_DEBUG"
cmake --build build/8b-clean
ctest --test-dir build/8b-clean --output-on-failure
```

Clean configuration also explicitly selected the existing compiler and Ninja through CMAKE_CXX_COMPILER/CMAKE_MAKE_PROGRAM. All clean targets used matching libstdc++ debug-container/iterator ABI settings. A real `-fsanitize=address,undefined` link probe failed because this installed MinGW toolchain lacks libasan/libubsan. LLVM/clang++ was not found on PATH or the inspected conventional LLVM/MSYS2 clang64 paths. ASan/UBSan therefore did NOT run for 8B; debug-library checks are not a substitute sanitizer claim. The owner's independent 8A sanitizer review is not represented as 8B evidence.

| Executed check | Result |
|---|---|
| simulation_values_tests | 49 assertions: checked times, explicit settings, latent/clamp/golden reference, lifecycle finality, duplicate prevention, receipt cutoffs and journal failure. |
| physical_simulation_tests | 190 assertions: initial state, triangular/trapezoidal/descending/negative/sparse motion, actual stops, active-leg append, rejected-plan atomicity, door/service separation, zero durations, reserved/person/weight capacity, failed pickup isolation and exit-first equal-time facts. |
| simulation_run_tests | 35,560 assertions, including 30 generated scenarios of 20 originals each, with ETD, repeated ETD and baseline runs (90 runs plus edge fixtures). Complete metrics, identical repeated traces, same private attributes, canonical causality, retry/clock/ID preservation, quiescence, infeasibility, cutoff, resource and plan failure checks. |
| physical_demo | Actual two-policy headless physical execution completes 20 originals under each policy. |
| simulation_cli_reproducibility | Two independent processes produce identical captured console results; invalid weight exits 2 and infeasible service exits 1 without a complete total. Captured-text SHA256: cb556a58f16ef800cfa51f691b573b245d3fadf5ff20af49e002928605e56996. |
| All eight Task 8A/Task 7 CTest entries | Passed unchanged, including config/generator/CLI regressions and portable allocation behavior. |

All 13 CTest entries passed in the ordinary Debug and clean debug-container builds. Documentation checks passed for 20 local links, eight tables, fences and whitespace; marked parsed the three updated documents. Official task paraphrases/order and approved architecture/algorithm/model files are unchanged. No Mermaid diagram was changed and no GitHub visual-rendering check is claimed before push. Assertion counts are not independent scenario counts or a formal proof. The single-passenger fixture manually checks destination 7s, exit 8s, final closure 9s; a two-passenger different-call-time fixture checks total 24.5s. These actual physics tests supersede any inference from the older synthetic harness; they do not verify a GUI, ESP32 or arbitrary third-party session profile.

For the existing example configuration, count=20, horizon=30 seconds, explicit weight=70 kg, seed=73129:

| Policy | Original destinations / physical exits | Actual stops / failed pickups | Total original-call-to-destination (s) | Final virtual time (s) |
|---|---|---|---|---|
| ETD | 20/20 and 20 exits | 40 / 0 | 1224.5798534073192 | 144.50008138429274 |
| Nearest source | 20/20 and 20 exits | 40 / 0 | 1451.8569231836666 | 185.39134102574442 |

Both use identical original requests, weight, private latent draws and append-only physical policy. ETD improves the measured sum in THIS example; no universal superiority/global-optimum claim follows.

The 8B ten-perspective self-review covered physical events, causal time, accepted scheduling, trip/attempt identity, capacity/service, fixed-cohort evaluation, D-01 snapshots, portable-core isolation, repeatability/comparison and build/resource/Git integrity. Counterexamples are covered in the listed tests and limitations. Owner review/publication subsequently completed 8B. The 8C extension below preserves these policies; Task 9, output.csv and hardware remain out of scope.

## Task 8C incremental execution and ownership

`RunSession` owns a prepared scenario, engine, local endpoint, registry, journal and retry state. It starts paused. `advance` runs only while resumed; `singleStep` runs only while paused. Each commits one physical fact with its journal/registry/follow-up consequences, or one Request/retry allocation with plan acceptance and P-02 refresh. A clock-only jump is not an exposed half-step. Equal-time zero-duration transitions remain separate ordered causal actions. A terminal action can establish quiescence/cutoff; cancellation stops at the last committed time and records truthful retained obligations. `RunCoordinator::run` uses this same session, not a second simulator. Final result transfer is terminal-only and once-only.

`GuiSnapshot` contains owned PC-side presentation values, original-cohort evaluation and at most 64 recent evidence records, 32 floor labels and 16 preview stops per car. Engine-derived motion segments and phase bounds support interpolation; no last-reported integer-floor guess drives actual movement. Committed time and the presentation cursor are labeled separately. The cursor cannot pass the next causal boundary or a terminal state; no interpolation writes physical state, completion clocks or capacity.

The Qt worker owns independent ETD and nearest sessions with the same config, originals, weight and private draws. A tick processes at most 64 actions per policy before yielding. GUI polling takes a two-slot mailbox of immutable shared snapshots; generation/serial checks reject stale reset/run frames. Terminal evidence moves once into shared const ownership, without copying the whole journal per frame. Only display frames may be replaced. Journal records are never dropped to satisfy rendering. Evaluator traversal now filters the original const evidence directly instead of copying a complete cutoff vector; timing semantics are unchanged.

The native Qt worker initially exposed a last-bit total discrepancy caused by a different Windows floating-point environment, although event times matched. The PC adapter now captures the caller environment and establishes it on worker initialization, failing explicitly if unavailable. Strict full-trace and exact-total comparisons pass. This corrects thread numeric setup; no physical, allocation or scoring policy was changed. Exact cross-toolchain or ESP32 numeric equivalence is not claimed.

## Task 8C implementation inventory

| Boundary | Files and responsibility |
|---|---|
| Headless session | `run_coordinator.hpp/.cpp`: prepare, causal stepping, pause/resume/cancel, terminal result and owned snapshot projection. |
| Presentation values | `gui_snapshot.hpp`, engine display projection, `presentation_mailbox.hpp`: Qt-free values, committed motion, two latest-frame slots and immutable terminal result. |
| Qt worker | `src/pc_gui/simulation_worker.hpp/.cpp`: bounded serialized progress, independent comparison sessions, generation-scoped control and shutdown. |
| Qt view | `src/pc_gui/building_view.hpp/.cpp`: GUI-thread graphics, bounded floor overview, car/door/capacity/queue rendering, pan/zoom and resize. |
| Qt application | `src/pc_gui/main_window.hpp/.cpp`, `main.cpp`: explicit inputs, validation, playback, status/metrics, comparison and bounded activity. |
| Build | Optional GUI OFF by default; GUI-only imported Qt6::Widgets/Qt6::Test and AUTOMOC. Existing portable/core targets do not find or link Qt. |
| Verification | `incremental_tests.cpp`, `simulation_trace.hpp`, `snapshot_tests.cpp`, `qt_gui_tests.cpp`: regression, lifetime/coalescing and actual threaded GUI behavior. |

## Task 8C executed verification

Verified on Windows 11, UCRT64 GCC 16.2.0-4, Qt 6.11.2-2, CMake 4.3.1 and Ninja 1.13.2:

| Check actually performed | Result and evidence scope |
|---|---|
| Clean Debug GUI OFF build in `build/8c-headless-clean` | 15/15 CTest entries pass, including all 13 existing entries; no Qt find/link is required. |
| Clean Debug GUI ON build in `build/8c-gui-clean` | 16/16 CTest entries pass, including Qt Test offscreen. |
| Clean headless debug-container build in `build/8c-debug-containers` | 15/15 pass with `-D_GLIBCXX_DEBUG -D_GLIBCXX_ASSERTIONS`; this is not ASan/UBSan and does not mix debug-container ABI with Qt binaries. |
| Incremental regression | Initial 8C verification: 6,211 assertions on the verified Windows kit. The follow-up below strengthens this to 13,184 Windows-profile / 13,178 portable assertions. Six Windows numeric references remain exact in their verified environment; six discrete references and strict same-build full/incremental comparisons run on every profile. Fixtures include both example policies, retries, cutoff, infeasibility and empty input. Cancellation before release/during exit and owned-input lifetime are also checked. |
| Snapshot/mailbox regression | 1,126 assertions; independent owned values, bounded projections, monotonic sequences, authoritative capacity/reservations, committed-leg interpolation, 1,000 coalesced publications and rejection of old serials/generations. |
| Qt Test | Three functional test slots pass (plus init/cleanup: five Qt Test passes total). Strict original totals and full terminal traces match headless for both policies after pause, step, speed change, resize, minimize and a deliberate 200 ms GUI-thread stall. Reset/empty/infeasible/missing-file cases, cancellation, repeated cycles, active/paused shutdown and eight-car/million-floor bounded overview pass. |
| Actual Windows interaction | Smoke and application windows launched. Published example loaded; start, pause, step, resume, speed change, reset, repeated runs, invalid horizon, partial cancellation, both-policy completion and active-window close were observed. The closed process exited. Genuine screenshots remain in ignored `build/screenshots/`. |
| Local deployment | windeployqt plus matching UCRT64 dependency closure; launched with only Windows system directories on process PATH. Module paths confirmed local Qt/ICU/compiler runtime and `platforms/qwindows.dll`; published comparison completed. No clean-machine or installer test is claimed. |
| Existing demonstrations | Physical CLI totals/stops/exits match the 8B table above; controlled harness still distinguishes ETD from nearest and is explicitly nonphysical. |

Numeric fingerprints were captured from the published 8B Windows executable before refactoring, including event identities/order, observed/occurred times, attempts, original private attributes, destination/exit times, final states and evaluation. They are environment-specific regression evidence, not portable numeric constants or a formal collision-free proof. The GUI test separately compares the full serialized strings within its compiled environment. The example totals are not hardcoded in application logic.

Ordinary compiler warnings were checked. The existing toolchain does not supply the required MinGW ASan/UBSan runtimes; no new sanitizer installation was performed and no Task 8C sanitizer pass is claimed. Existing 8B physics tests cover simultaneous Requests, sparse/negative floors, zero door durations and capacity/retry edges; incremental/GUI checks extend, rather than replace, that evidence. Test counts, polling intervals and shutdown timeouts are project checks, not official performance targets or measured FPS/heap guarantees.

## Task 8C final review, limits and handoff

The final self-review checked authority separation, deterministic traces, causal stepping, thread/object lifetime, owned/coalesced snapshots, kit/runtime compatibility, playback/comparison, visual truth, resource limits and restricted-source/Git integrity. No HLD/LLD, D/P/B policy, A-01 through A-05, original objective or external JSON/CSV field/event was changed. Full configuration including seed still reaches each allocator before Requests; no future cohort/private passenger details enter allocation.

GUI admission is explicitly limited to 5,000 originals and 64 cars; weight input is 0.01-1,000,000 kg with two decimal places. Existing physical numeric/evidence limits still apply. Floor graphics are a bounded overview, not one widget per floor; very large ranges compress nearby floors and long stop/service descriptions are abbreviated. Pan/zoom and tooltips help, but this is not an individual-floor explorer for million-floor scenarios. Snapshot/evaluation construction scans retained evidence and is not a constant-time/real-time guarantee. Logical record budgets do not prove a heap ceiling; exhausted-heap injection, soak/FPS measurements, alternative kits, high-DPI/multiple-monitor configurations and clean-machine redistribution remain unverified.

Official Task 8 is complete and published: actual building/elevator simulation, timestamped requests, original-clock evaluation and a working graphical allocation demonstration were reviewed. Task 9 is documented separately under its later authorization. **C-02/C-03 remain unresolved Task 10 dependencies; no ESP32, BLE/WiFi or output.csv implementation was added.**

## Independent-review follow-up: trace portability and x87 diagnostic

The owner reported GCC 14.2 Linux inspection: four of six Windows numeric fingerprints differed, while the other incremental/control checks and published example totals passed. That report is owner-supplied evidence, not a locally executed GCC 14.2/sanitizer run. The follow-up also found an available local Ubuntu WSL environment (GCC 15.2.0, CMake 4.2.3), and executed the 15 headless CTest entries there successfully after the test correction.

**Root cause observed locally:** each of the four differing Windows/Linux serialized fixtures differs only in original passenger G17's private Box-Muller latent: `-0.91045689211037628` versus `-0.91045689211037606` (two binary64 ULPs). Physical event identities/order/timestamps, destinations/exits and evaluation totals are identical in these fixtures. C++17 does not require bit-identical transcendental math-library results across runtimes. Formatting a complete trace at 17 digits exposes the difference; a whole-trace hash cannot distinguish that difference from a physical regression.

The focused correction changes tests/documentation only:

- `trace_regression.hpp` selects the verified numeric reference profile using Windows x64/UCRT64, GCC 16.2.0, libstdc++ header stamp 20260807, ordinary binary64 expression evaluation, no fast-math and nearest rounding, with the verified floating-type precisions. It never selects a profile based on whether a fingerprint matches. All six original numeric constants remain unchanged and active by default on the installed kit. Different runtimes/flags are not automatically claimed equivalent, even if compiler metadata matches.
- Every profile checks six baseline-derived discrete trace fingerprints: ordered event kinds/IDs/passenger-attempt-elevator links/floors, exact original IDs/millisecond clocks/endpoints, final lifecycle states, queues and outcomes. No floating text enters these references. These fixtures have matching discrete traces on the two tested kits; this is not a guarantee for every compiler or numerically sensitive scenario.
- Independent direct audits check creation/release/assignment/plan order, contiguous physical IDs, actual source/destination stops, boarding/failure/completion/exit transitions, original clocks across retries, explicit incomplete/infeasible outcomes and final quiescence. Destination/exit timestamps must equal journal evidence exactly; evaluation is reconstructed from the fixed original cohort and compared exactly, without a new numerical tolerance.
- Full versus incremental batches 1/7/64, pause/resume/step and final evidence still compare complete serialized strings exactly in the same build. `--portable` explicitly exercises the non-Windows-golden branch on Windows; it does not disable structural/audit/equivalence checks. The selected profile is printed.
- Four temporary negative-control executables deliberately corrupted a Windows numeric reference, a portable discrete reference, a stop count and the full/incremental comparison. Each failed at its intended check. No unconditional pass or result-dependent fallback was introduced.

Separate tracked-source exports of published 8B `da52a9c` and pre-follow-up 8C `eb2210c` were built with the same compiler on each platform. All six complete trace files are byte-identical between 8B and 8C under Windows GCC 16.2.0 and, separately, under WSL GCC 15.2.0. The six discrete reference constants were captured from the 8B export. Temporary exports/captures remain ignored; no private files were exported. Current runtime/GUI source is unchanged by this follow-up.

Final follow-up verification: Windows headless 15/15, Windows GUI-enabled 16/16, and WSL Linux headless 15/15 pass. Windows selects and checks all six original numeric goldens; the portable branch passes both on Windows and Linux. Existing Qt tests preserve pause/resume/step/speed/reset/cancel, shutdown and full-trace comparison. GUI OFF remains Qt-independent. No new Linux GUI, sanitizer, ESP32 or arbitrary-toolchain equivalence claim is made.

**Unresolved forced-x87 limitation:** `-mfpmath=387` reproduces the reported attempt-chronology failure in both the published 8B export and current 8C on Windows. A minimal diagnostic with 9,511 ms stores `9.5109999999999992` as double, but a recomputed division remains in excess precision; the strict comparison incorrectly judges the stored time earlier. Explicitly materializing both operands as binary64 makes that isolated comparison equal. The diagnostic also remained sensitive with `-fexcess-precision=standard` on this kit; that flag is not an adopted workaround. This is a pre-existing implementation sensitivity to forced excess-precision execution, not evidence that 8C changed chronology or the model. It was not reproduced in the ordinary verified SSE builds. No runtime code, chronology inequality, tolerance or compiler default was changed here. Supporting/canonicalizing that forced mode requires a separate owner decision and focused runtime validation; it is not declared solved or supported. No numerical equivalence on ESP32 is claimed.
