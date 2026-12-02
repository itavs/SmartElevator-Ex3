# Task 3 - High-Level Design

**Task 10 follow-up:** The approved [complete-run export policy](OUTPUT_CSV.md) now implements truthful CSV for eligible runs and explicit rejection otherwise. C-02/C-03 remain format limitations for failures/incomplete service; they no longer block the owner-authorized restricted export implementation. Historical stage/status statements below describe their original review; architecture/model decisions remain unchanged.

## 1. Draft status and authority

**Status:** Task 3 architecturally completed with owner approval of H-01/H-02/H-03, major logical component boundaries and logical-trip/Request-attempt conventions. The reviewed draft was published; final-contract alignment and closure documentation remain local and uncommitted. C-02/C-03 remain unresolved Task 10 output-compatibility dependencies.

Two architectural boundaries are explicitly approved: the PC simulator owns simulated physical state, virtual time and actual service events; the independent allocation engine supports local PC execution and later ESP32 deployment with the same behavioral contract, using only permitted online information. Following the final consistency review, Architecture A is the chosen project high-level design: allocation chooses an elevator, the PC service scheduler determines executable stop order, and the simulation engine executes it. This is an owner-approved project choice, not a claim that the lecturer mandated Architecture A. No explicit conflicting execution-authority requirement was found in the final contract. The owner approved these responsibility boundaries and logical-trip/retry conventions as architectural completion of Task 3. Downstream output compatibility is not declared resolved.

Evidence labels used here:

- **Official:** requirement from the privately supplied assignment PDF.
- **Approved:** explicit owner architectural or modeling decision; not additional PDF wording.
- **Final class contract:** the exact local reference confirmed by the owner as binding, including explicit explanatory and CSV behavior. Remaining questions concern unspecified operations or genuine conflicts, not version approval.
- **Proposed:** logical decomposition or operating boundary awaiting owner review.
- **Open:** a contract or project decision not settled by this draft.

## 2. Official Task 3 scope and sources

**Official, paraphrased:** Page 2, Task 3 asks for the main software components, considering both simulation of the allocation approach and actual execution on an ESP32 microcontroller. This draft describes responsibilities, deployment boundaries and high-level data flow to address that instruction.

The official context also requires online allocation with call-to-destination duration as the objective (page 1), class-agreed JSON parameters (Task 6), time-based requests and a JSON-driven generator (Task 7), a complete simulation and allocation GUI (Task 8), allocation and every-stop output with elevator identification (Task 10), and ESP allocation connected to the PC simulator through BLE or WiFi (Task 11). Their presence in this HLD is scope/traceability work, not execution or completion of those later tasks.

Sources and their limits:

| Source | Use in this draft |
|---|---|
| Private `I2SE_Exe3.docx.pdf`, pages 1-2 | Primary assignment requirements; original remains outside the public repository. Source handling is described in [references/README.md](../references/README.md). |
| [AGENTS.md](../AGENTS.md) and [ROADMAP.md](ROADMAP.md) | Project boundaries and official 12-task order; architectural approvals below reflect the subsequent design review. |
| [OPTIMIZATION_PROBLEM.md](OPTIMIZATION_PROBLEM.md) and [DECISIONS.md](DECISIONS.md) | Task 2 objective, online boundary, approved A-01 through A-05 and unresolved A-06. |
| [CONTRACT_STATUS.md](CONTRACT_STATUS.md) | Records the owner-confirmed final local contract, its fixed behavior, Architecture A compatibility and remaining substantive issues. No further version confirmation is required. |
| Local-only `references/CONTRACT.md` | The owner-confirmed final authoritative class contract; its whole-file SHA-256 is recorded in CONTRACT_STATUS.md. Its schema and explicit behavior are binding; source publication permission remains separate. |
| [ARCHITECTURE_PLAN.md](ARCHITECTURE_PLAN.md) | Earlier proposal used as background only; it is not an approved design. |
| Owner approvals in the current project conversation | Approval of the two boundaries and overall direction; subsequent confirmation of the final local contract and adoption of Architecture A as a project choice after a consistency check. |

Task 4 class definitions, public methods and parameters are out of scope. No allocation algorithm, route-selection rule, application code, schema extension, programming language, framework, process topology or transport choice is selected here.

## 3. Architectural decision register

| ID | Status | Decision and limits |
|---|---|---|
| H-01 | Approved | The PC simulation engine is authoritative for simulated physical state, virtual time and actual service events. A coordinator may request progress, but it does not independently advance another simulation clock. |
| H-02 | Approved | The allocation engine is independent and supports local PC and later ESP32 execution under the same behavioral contract. It uses only permitted online information. Shared source code is a possible implementation outcome, not a language/toolchain commitment. |
| H-03 | Approved project choice | Adopt Architecture A: allocation selects the elevator; the PC service scheduler determines executable stop order; the simulation engine executes it. Internal allocator queues support prediction and reconciliation, not competing physical execution authority. This is contract-compatible project design, not a lecturer-mandated architecture. No concrete scheduling algorithm is selected. |
| H-04 | Approved HLD boundaries | The owner approved the reviewed major components and flows, preserving H-01/H-02, presentation/transport separation and evaluation independent of predictions. These are logical responsibilities, not approved classes or process topology. |

## 4. Major logical components

| Component | Responsibility and location | Reason for the boundary |
|---|---|---|
| Configuration and contract validation | On PC, load the configuration and check it against the final schema and contract semantic rules. Deliver the full approved SimulationConfig, including seed, to the generator and allocation engine once before requests, as specified. | Prevent inconsistent interpretation without inventing a competing schema. |
| Request generator and private scenario source | On PC, produce or load the request sequence for a declared scenario. Keep unreleased requests and generator internals private. | The evaluator can know the scenario without making the online allocator clairvoyant. Generator parameters and implementation belong to later tasks. |
| Run coordinator and release boundary | On PC, coordinate execution, expose requests in their declared order, correlate decisions, and maintain the internal relationship between each original logical passenger trip and all of its Request attempts. Preserve the original passenger, call time and cohort membership across retries; record each attempt and its final allocation. | Centralize causal exposure and the assignment record without duplicating physical-state authority. |
| Simulation engine | On PC, own the physical state and virtual clock; execute accepted service schedules under agreed constraints; determine actual movement, door, all stops, failed pickups, boarding, destination completion and physical exit events and supply this evidence for internal recording. | A single authoritative world prevents forecasts or GUI updates from becoming simulated facts. The contract fixes the stated motion/door/boarding model; only genuinely unspecified execution details remain open. |
| Service scheduler | On PC under chosen Architecture A, transform recorded allocations into executable stop order. The engine owns the resulting executed state; the scheduler does not create an independent physical world or change an existing Request attempt's final assignment. | Separate elevator choice from service ordering under project decision H-03. |
| Allocation engine | Locally on PC or remotely on ESP32, choose an elevator using permitted requests/configuration/observations and maintain its own observed or predicted model. | Preserve the same allocation responsibility across deployment modes. It cannot read private simulator state or declare physical completion. |
| Allocation execution boundary | Adapt permitted inputs and allocation responses for local or remote execution; validate contract structure and coordinate transport with the run coordinator. | Isolate placement and communication concerns from allocation behavior. No new payload fields, acknowledgements or wire formats are specified. |
| Event recording, evaluation and output | On PC, independently receive the complete original logical-passenger cohort from the private scenario source. Retain complete internal evidence of attempts/retries, assignments, all actual stops, failed pickups, boarding, destination completion, physical exit and unfinished trips. Reconcile outcomes against that cohort and calculate the approved metric; later map truthful evidence to the unchanged external output contract. | Do not score predicted arrivals or omit unfinished passengers. Internal evidence neither authorizes a new external output format nor alone fulfills Task 10; C-02/C-03 remain output compatibility dependencies. |
| GUI | On PC, display simulated state and results and send run-control intentions to the coordinator. | Rendering frequency must not become the simulation clock or bypass state ownership. UI layout and control details are unselected. |

These are logical responsibilities, not a requirement for separate executables, services, threads or classes.

## 5. Architecture diagram

The diagram shows retained logical components under **chosen project Architecture A**. Local and remote allocation paths are alternatives; the proposal is to select one active path per run, not obtain competing decisions from both. Arrows identify information/control flow, not method signatures or new JSON messages.

```mermaid
flowchart TB
    subgraph PC["PC - simulation and evaluation"]
        CFG["Configuration and contract validation"]
        GEN["Request generator"]
        SCN["Private scenario source"]
        RUN["Run coordinator and release boundary"]
        SIM["Simulation engine: state, virtual time, events"]
        SCHED["PC service scheduler - project choice"]
        GATE["Allocation execution boundary"]
        LOCAL["Local allocation engine"]
        TRACE["Event recording"]
        EVAL["Evaluation and agreed output"]
        GUI["GUI"]

        CFG --> GEN
        CFG --> SIM
        GEN --> SCN
        SCN -->|"Requests at permitted release events"| RUN
        SCN -->|"Complete original cohort - PC private"| EVAL
        RUN -->|"Run control"| SIM
        SIM -->|"ElevatorState observations"| RUN
        RUN -->|"Request and permitted state updates"| GATE
        GATE -->|"Response"| RUN
        RUN -->|"Recorded elevator assignment"| SCHED
        SCHED -->|"Executable service schedule"| SIM
        RUN -->|"Trip-attempt links and assignment evidence - PC internal"| TRACE
        SIM -->|"All actual stops and service outcomes - PC internal"| TRACE
        TRACE --> EVAL
        SIM -->|"Display state"| GUI
        EVAL -->|"Results and completeness"| GUI
        GUI -.->|"Run-control intentions"| RUN
        CFG -->|"Full SimulationConfig including seed before requests"| GATE
        GATE <-->|"Local execution path"| LOCAL
    end

    subgraph ESP["ESP32 - later hardware deployment"]
        REMOTE["Remote allocation engine: same behavioral contract"]
    end

    GATE <-->|"Remote path over BLE or WiFi - choice OPEN"| REMOTE
```

The direct scenario-source-to-evaluation arrow supplies the complete original request cohort independently of assignment or completion events. Evaluation reconciles this fixed input with recorded outcomes, so an unassigned or unfinished request remains visible even if it produces no completion event. This is a private PC-side evaluation input, not an allocator input or an additional wire message. Evaluation has no feedback path carrying unreleased scenario data to the allocation boundary, coordinator or allocator. GUI result display does not relay future scenario data into allocation decisions.

The coordinator records trip-to-attempt relationships and retry history internally on PC; the simulation engine supplies all actual stops and service outcomes, including failed pickups. Event recording retains this evidence, and evaluation reconciles it with the independent original cohort to identify unfinished trips even when no success event exists. These internal flows are not new JSON fields, CSV columns or external event types, and are not an alternative output file. Internal evidence alone does not fulfill Task 10.

The configuration arrow delivers the full approved SimulationConfig including seed to the allocator before requests; no filtered replacement configuration is used. Receiving seed does not permit reconstructing unreleased requests. The scheduler node is chosen project execution authority, not a route field added to Response. No concrete scheduling rule is implied.

## 6. Deployment and execution modes

**PC responsibilities:** scenario generation/storage, request release, authoritative simulation and virtual time, logical-trip/Request-attempt linkage and complete internal service evidence, service scheduling under chosen Architecture A, evaluation/output and GUI. The hardware integration target is an allocator connected to this simulator, not a physical elevator-control system.

**ESP32 responsibilities:** execute allocation functionality and maintain the permitted observed/predicted model needed for decisions. It does not own the simulation clock, actual door/movement state, passenger completion evidence, scenario generator or evaluation results.

**Local development mode:** the execution boundary passes permitted inputs to a local allocation engine and returns its result. Same-process versus separate-process execution is open. Local placement must not grant access to scenario files, generator state or unrestricted engine internals.

**Remote hardware mode:** the execution boundary exchanges the final contract structures with the allocation engine on ESP32 using the later chosen BLE or WiFi link. The elevator selection must actually occur on the ESP32; forwarding a PC-computed selection would not satisfy the allocation-deployment requirement.

The same behavioral contract means the same input meaning, online restrictions, allocation responsibility and response meaning in both modes. Shared source code is not mandated. The final contract requires repeatability with the same configuration and seed under the same declared allocation/service conditions; platform placement is not permission to change behavior. PRNG, sampling, observable histories and latency treatment must be made consistent during later work so that requirement can be met, rather than waived because implementation details are unspecified.

Connection setup, framing, message ordering, correlation/retransmission behavior, state synchronization and recovery mechanics remain open beyond the approved full-elevator retry convention. No silent switch from remote to local allocation after a failure is approved. In particular, this draft neither freezes virtual time while waiting for a response nor assumes zero computation/communication delay. The PC owns virtual time, but mapping wall-clock delays into it requires an explicit later decision.

## 7. High-level data flow and online information

1. **Preparation:** validate the configuration and request domain against the final contract, including different source/destination floors and an elevator serving both endpoints. Invalid or unsupported input is reported explicitly before evaluation; it is not silently counted as successful service or filtered by allocator decisions. Deliver SimulationConfig including seed once to both generator and allocator before requests. Establish the original scenario and initial conditions using contract rules: initial floor, stationary elevators and closed doors are fixed; initial loads/commitments need later specification. The private scenario source supplies the complete original request cohort directly to evaluation, independently of allocator decisions and service events. Assignment and completion logs cannot define or shrink that cohort. Full scenario access stays on the PC evaluation side and does not cross the allocator boundary.
2. **Release:** requests.csv is ordered by time_s ascending, then request_id. The coordinator exposes requests only at release events and preserves that canonical input order under A-05. File validation/canonical preparation precedes allocation; an unsorted existing input is not silently reordered during decisions. The contract defines the input list; A-05 governs exposure of that list. Creation, release and decision need not have equal timestamps. Exposure does not determine service order. The precise request_id string comparison convention is a later interoperability detail.
3. **Observations:** the simulation engine supplies the permitted elevator observations through the coordinator/execution boundary. The final `ElevatorState` reports elevator_id, time_s, integer floor and ordered queue, with optional persons and load_kg. During movement floor means the last floor passed. The engine reports its execution queue; the allocator reconciles its internal prediction with it. Exact update triggers, ordering and freshness guarantees are unresolved. Missing optional observations are not automatically zero; a reported integer floor or queue does not reveal every physical detail. The contract describes an empty queue as idle: this is a service-queue indication, not an added fault/health field or permission to ignore physical exit in progress.
4. **Decision:** the allocation engine receives the released `Request` and previously permitted context. It receives the final Request fields request_id, time_s, src and dst and returns Response with request_id and elevator_id only. The selected elevator must serve both endpoints; no route fields are added. Each valid allocation is final for that Request attempt. A full-elevator failed pickup creates a new attempt with a new request_id, linked internally to the same logical passenger trip; this is approved exceptional recovery, not reassignment of the earlier Request. Other unusable-response/failure handling remains open.
5. **Service, chosen A:** the PC scheduler determines an executable order for accepted allocations. The engine executes it and remains authoritative for capacity, movement and actual service events. The allocation engine receives subsequent permitted observations to reconcile its model.
6. **Measurement and presentation:** evaluation combines its independent complete original cohort with actual assignment/service evidence to calculate results and identify missing or unfinished service; results feed the GUI and agreed output. The full original scenario is not forwarded to the online allocator. Retain distinct creation, decision, metric-completion and physical-exit concepts internally. The fixed output definitions in Section 10 are respected without using time_s as every event's actual decision/exit timestamp. The objective remains the Task 2 unweighted sum, over the fixed original logical-passenger cohort, of destination completion minus original call time. Retries neither add independent evaluation passengers nor restart the measurement. Unfinished or infeasible trips remain visible; a completed-only subtotal is not a complete finite score.

The final schema is summarized only to explain boundaries, not reproduced here. All definitions, required/optional fields, types, enums and closed-object rules are binding. Request fields and state reports are not extended with private information. The online allocator cannot inspect unreleased requests, reconstruct them from generator state/seed, or treat actual future failures or completion times as observed facts. Predictions based on permitted current/past information are different from access to those future facts.

The allocator receives the approved configuration including seed. Online discipline prohibits using that seed or generator behavior to reconstruct unreleased future requests. Full scenario data and generator state remain private on PC; complete evaluation input is not allocator input. Seed delivery is settled contract behavior, not an approval/visibility blocker. PRNG, normal-sampling, draw-order and cross-simulator repeatability details belong to later tasks; their absence does not justify hiding or replacing seed.

## 8. Chosen scheduling responsibility and compatibility

**Architecture A - chosen project design:** allocation chooses an elevator; the PC scheduler determines executable stop order; the simulator executes it. Response selects an elevator, contains no route command and makes assignment final. The internal-queue wording requires allocator-side maintenance but does not explicitly make those queues physical execution commands. Maintaining them for prediction/reconciliation with actual queues reported through ElevatorState satisfies that wording without competing execution authority, locally and on ESP32.

This is a project architectural choice supported by the contract's message roles, not a claim that the lecturer prescribed a PC scheduler. No explicit contradiction with A was found. The approved retry interpretation is recorded below; output representation remains unresolved in Section 10 and [CONTRACT_STATUS.md](CONTRACT_STATUS.md).

Comparisons under A use common service-scheduling rules to isolate elevator-selection behavior. The allocator can predict their effects using permitted information. No concrete scheduling algorithm, insertion rule, priority policy or fairness bound is chosen. Scheduling cannot silently reassign passengers or reset original clocks.

**Alternative B - reviewed, not selected:** allocator control of executable order would compare joint allocation/routing policies. Response supplies no route order, and ElevatorState.queue remains a report toward the allocator. Internal queues alone do not require reopening A. No incompatible fields, reversed state commands or duplicate execution authority are introduced.

## 9. Preservation of approved Task 2 conventions

| Convention | Architectural consequence |
|---|---|
| A-01 | Track distinct ordinary passenger requests. Service stays in one elevator while allowing intermediate stops. Same-floor and invalid inputs need explicit handling; no silent discard or transfer extension. |
| A-02 | Record a final assignment for each valid Request attempt; changing stop order does not authorize reassignment of that attempt. A new attempt after a failed full-elevator pickup is explicitly approved exceptional recovery for the same logical trip. Other failures/cancellation remain open; no zero-latency assumption follows. |
| A-03 | Preserve the fixed policy-independent evaluation cohort and original clocks. Continue service after the last request arrival. Report incomplete/infeasible service explicitly; a completed-only subtotal is not a complete finite score. |
| A-04 | Engine events distinguish destination doors sufficiently open for alighting from physical exit completion. Capacity is released only at exit completion, not when the measurement stops. Boarding-start details and physical durations remain open. |
| A-05 | Enforce stable input-order exposure for identical timestamps. Earlier processed occurrences may be visible to later decisions; unreleased requests stay hidden. Exposure order does not fix routing. |

A-01 through A-05 retain their approved ordinary-service meaning and mathematical objective. The owner has now explicitly approved the logical-trip/Request-attempt distinction and full-elevator exceptional recovery described in C-01. The A-02 architectural consequence above records this approved refinement; it is not a silent change to normal-operation assignment or approval of other recovery behavior. A-06 now covers only genuinely unspecified details: the final contract fixes units, floor representations, capacity fields, the stated motion/door model and clamped-normal per-passenger service-time semantics. Scenario values and unprovided execution rules remain for later tasks. Example values are not universal defaults.

## 10. Fixed behavior, approved retry conventions and downstream dependencies

### 10.1 Fixed contract behavior and metric mapping

The final contract fixes full SimulationConfig delivery including seed, all JSON definitions and Section 13 semantic rules, requests.csv ordering and the existing output.csv structure. No further version confirmation applies. CSV encoding, delimiter and decimal notation follow Section 11. Original-source publication permission remains separate.

Retain output.csv columns request_id, time_s, src, dst, elevator_id, event and floor, and only ASSIGN, PICKUP and DROPOFF. ASSIGN.time_s is the corresponding Request attempt creation time, not actual decision time. Actual decision time remains internal. PICKUP.time_s is source-door opening and DROPOFF.time_s is destination-door opening. For a trip completed without retries, DROPOFF minus ASSIGN measures its original call-to-destination duration. After retries, subtracting only the successful attempt creation time would undercount: evaluation instead uses the preserved original logical-trip call time. This distinction does not redefine any external timestamp or solve C-03.

A-04 completion occurs when destination doors sufficiently permit alighting. The contract's door-opening event is the measurement reference; its short wording that a passenger exited does not erase the explicitly modeled nonzero alighting duration. Physical exit completion and capacity release are separate internal events after that duration. Door/boarding sequencing and occupancy transitions need later specification, not additional output event names.

### 10.2 Approved logical-trip convention and open output compatibility

| ID | Category | Issue and impact | Resolution boundary |
|---|---|---|---|
| C-01 | Approved project modeling convention | Distinguish a logical passenger trip from its external Request attempts. A full-elevator failed pickup requires a new request_id. Each valid allocation stays final for its own attempt; the new attempt is explicit exceptional recovery, not silent reassignment of the earlier Request. Preserve the original passenger, original call time and fixed evaluation cohort through all attempts. | Architectural interpretation approved by the owner. The PC must maintain internal trip-to-attempt links and complete retry/service evidence. Failed attempts are not additional passengers and never reset duration. Detailed lifecycle/recovery mechanics belong to Tasks 4/8/11; no parent ID, extra field or schema change. |
| C-02 | Representation gap against official Task 10 | Passenger events do not automatically represent every actual stop. A full-elevator failed pickup can be a real stop without a truthful PICKUP or DROPOFF; ASSIGN at original request time is not that stop. | Open downstream OUTPUT COMPATIBILITY ISSUE owned by Task 10, not a blocker to defining Task 3 component boundaries. Tasks 4/8 must preserve all actual stops and failed pickups internally. Task 10 cannot be completed until compatible every-stop coverage is resolved. Never fabricate PICKUP/DROPOFF or add STOP, columns or an alternative output file. |
| C-03 | Literal three-row rule versus non-completion | Section 12 states three rows per request. A failed original attempt or unfinished/infeasible request cannot truthfully supply all three success events. Omitting that passenger or scoring only completions violates A-03. | Open downstream OUTPUT COMPATIBILITY ISSUE owned by Task 10, not a component-boundary blocker. Tasks 4/8 retain original trip clocks, attempt links and unfinished-service evidence. Task 10 cannot be completed until truthful failed-attempt/incomplete-trip representation is resolved within the unchanged contract. Internal reconciliation alone does not fulfill Task 10. |

C-01 records explicitly owner-approved project modeling choices, not new class-contract requirements. A logical trip remains one passenger and uses the original clock even if multiple attempts fail. No failed pickup creates a truthful PICKUP event, and no unfinished trip creates a truthful DROPOFF. C-02 and C-03 remain unresolved and prominent Task 10 completion dependencies; any necessary lecturer clarification concerns compatible output interpretation, not approval of the final contract. No external STOP event, extra column or alternative output file is introduced.

### 10.3 Project choices and later-task details

| Topic | Classification | Remaining scope |
|---|---|---|
| Route authority | Chosen project architecture | H-03 adopts A. No lecturer confirmation of this version or of a mandated A/B placement is needed to retain it. Concrete scheduling rules remain for later approved work. |
| Input order versus A-05 | Compatible interpretation | The contract defines the canonical sorted file; A-05 exposes that file stably. Explicit legacy-input validation, request_id comparison and parsing errors belong to Tasks 4/7. |
| Configuration/randomness | Contract fixed; later details | Deliver the entire configuration including seed and obey non-anticipation. PRNG/sampling/draw-order details belong to Tasks 6-8; no new public seed fields. |
| State reconciliation | Project choices within fixed fields | PC reports execution queues; allocator maintains predictions. Update cadence, stale/duplicate handling and fault semantics belong to Tasks 4/8/11. Idle queue status alone does not specify hardware health. |
| Virtual time and latency | Later operational decision | PC time authority is fixed. Compute/communication delay, timeouts and disconnect handling belong to Tasks 4/8/11. Neither zero latency nor freezing virtual time is selected. |
| Physical fidelity | Contract fixed plus later details | Honor stated capacities, units, motion, doors and passenger service distribution. Initial loads, weight source and precise event ordering belong to Tasks 6-8; use existing contract fields only. |
| Generator demand | Later task | Demand duration/count, arrival patterns and distributions belong to Tasks 6/7. Their location must respect closed objects; no extra public fields are adopted. |
| Deployment and stack | Later approved choices | BLE versus WiFi, language/framework, local process placement, ESP32 tools and framing belong to Tasks 4/11. Same allocation behavior remains local or on ESP32; no silent fallback is selected. |
| Original-source publication | Separate permission | The unchanged reference stays ignored. Final/authoritative status does not authorize publishing it. |

Earlier questions about whether this version is final, seed delivery, binding CSV ordering/event definitions, or whether internal queues necessarily imply B are closed. C-01 is an approved architectural convention; C-02/C-03 are unresolved downstream output compatibility dependencies, not approval uncertainty.

## 11. Architectural review status

The reviewed component structure and H-01/H-02 boundaries are retained. The exact local contract is final and binding by owner confirmation. H-03 adopts Architecture A as the chosen project design after a consistency check found no explicit route-authority contradiction. Configuration delivery and canonical CSV definitions are settled obligations.

**Architectural completion criteria:** the HLD identifies the major components and PC/ESP32 responsibilities; establishes one authority for physical state/time, executable stop ordering and allocation; defines local/remote execution under the same external contract and online boundary; supplies the original cohort privately to evaluation; and explicitly assigns internal trip/attempt, stop, retry and completion evidence to PC components. The owner reviewed and approved these responsibility boundaries as Task 3 architectural completion. H-01, H-02 and H-03 remain unchanged.

**Separate downstream gates:** Tasks 4/8 must specify and implement the detailed lifecycle and evidence handling; Task 10 must resolve C-02/C-03 before its output deliverable can be marked complete. Internal logs do not establish external output compliance. Concrete algorithms, classes, transport and physical operational details remain later work, not requirements to implement during Task 3.

**Publication boundary:** HLD architectural completion is approved. Final closure/alignment updates have not been staged, committed or pushed. This does not assert implementation readiness, resolved C-02/C-03 or completion/authorization of later tasks.
