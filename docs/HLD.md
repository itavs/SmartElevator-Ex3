# Task 3 - High-Level Design

## 1. Draft status and authority

**Status:** Initial draft for incremental owner review. Task 3 is in progress, not complete. The overall architectural direction is approved for continued review; the component structure is retained. The explicitly approved boundaries and provisional scheduling decision are distinguished below.

Two architectural boundaries are explicitly approved: the PC simulator owns simulated physical state, virtual time and actual service events; the independent allocation engine supports local PC execution and later ESP32 deployment with the same behavioral contract, using only permitted online information. Architecture A is the preferred **provisional** scheduling arrangement, subject to lecturer clarification. Approval of those boundaries does not approve the entire HLD.

Evidence labels used here:

- **Official:** requirement from the privately supplied assignment PDF.
- **Approved:** explicit owner architectural or modeling decision; not additional PDF wording.
- **Provisional:** preferred scheduling responsibility, still conditional on lecturer clarification.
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
| [CONTRACT_STATUS.md](CONTRACT_STATUS.md) | Lecturer approval reported by the owner on 2026-11-29; exact approved artifact/version, approval scope and surrounding semantics remain unconfirmed. |
| Local-only `references/CONTRACT.md` | Reviewed candidate schema and surrounding explanations; it is not authenticated as the exact approved revision. Do not copy or publish it through this document. |
| [ARCHITECTURE_PLAN.md](ARCHITECTURE_PLAN.md) | Earlier proposal used as background only; it is not an approved design. |
| Owner approvals in the current project conversation | Approval of the two boundaries, provisional preference for Architecture A, and approval of the overall direction for continued incremental review. |

Task 4 class definitions, public methods and parameters are out of scope. No allocation algorithm, route-selection rule, application code, schema extension, programming language, framework, process topology or transport choice is selected here.

## 3. Architectural decision register

| ID | Status | Decision and limits |
|---|---|---|
| H-01 | Approved | The PC simulation engine is authoritative for simulated physical state, virtual time and actual service events. A coordinator may request progress, but it does not independently advance another simulation clock. |
| H-02 | Approved | The allocation engine is independent and supports local PC and later ESP32 execution under the same behavioral contract. It uses only permitted online information. Shared source code is a possible implementation outcome, not a language/toolchain commitment. |
| H-03 | Provisional | Prefer Architecture A: allocation selects the elevator; a PC-side service scheduler determines executable stop order; the simulation engine executes it. Lecturer clarification of queue ownership is required before treating this as finalized. No scheduling algorithm is selected. |
| H-04 | Proposed | Use the remaining logical boundaries and flows below to preserve H-01/H-02, isolate presentation/transport, and make evaluation independent of allocator predictions. These are not approved class or process boundaries. |

## 4. Major logical components

| Component | Responsibility and location | Reason for the boundary |
|---|---|---|
| Configuration and contract validation | On PC, load the configuration and check it against the confirmed approved schema and agreed semantic rules. Configuration visibility to the allocator remains open. | Prevent inconsistent interpretation without inventing a competing schema. |
| Request generator and private scenario source | On PC, produce or load the request sequence for a declared scenario. Keep unreleased requests and generator internals private. | The evaluator can know the scenario without making the online allocator clairvoyant. Generator parameters and implementation belong to later tasks. |
| Run coordinator and release boundary | On PC, coordinate execution, expose requests in their declared order, correlate decisions, and retain original request identities, clocks and service progress. | Centralize causal exposure and the assignment record without duplicating physical-state authority. |
| Simulation engine | On PC, own the physical state and virtual clock; execute accepted service schedules under agreed constraints; determine actual movement, door, boarding, completion and exit events. | A single authoritative world prevents forecasts or GUI updates from becoming simulated facts. Exact physical semantics remain open. |
| Service scheduler | Provisionally on PC, transform recorded allocations into executable stop order. The engine owns the resulting executed state; the scheduler does not create an independent physical world or reassign passengers. | Separate elevator choice from service ordering, conditional on H-03. |
| Allocation engine | Locally on PC or remotely on ESP32, choose an elevator using permitted requests/configuration/observations and maintain its own observed or predicted model. | Preserve the same allocation responsibility across deployment modes. It cannot read private simulator state or declare physical completion. |
| Allocation execution boundary | Adapt permitted inputs and allocation responses for local or remote execution; validate contract structure and coordinate transport with the run coordinator. | Isolate placement and communication concerns from allocation behavior. No new payload fields, acknowledgements or wire formats are specified. |
| Event recording, evaluation and output | On PC, independently receive the complete original scenario/request cohort from the private scenario source, retain actual service/assignment evidence, calculate the approved metric and report completeness; later map evidence to agreed output records. | Do not score predicted arrivals or omit unfinished passengers. Internal evidence does not authorize a new external output format. |
| GUI | On PC, display simulated state and results and send run-control intentions to the coordinator. | Rendering frequency must not become the simulation clock or bypass state ownership. UI layout and control details are unselected. |

These are logical responsibilities, not a requirement for separate executables, services, threads or classes.

## 5. Architecture diagram

The diagram shows proposed logical interactions under **provisional Architecture A**. Local and remote allocation paths are alternatives; the proposal is to select one active path per run, not obtain competing decisions from both. Arrows identify information/control flow, not method signatures or new JSON messages.

```mermaid
flowchart TB
    subgraph PC["PC - simulation and evaluation"]
        CFG["Configuration and contract validation"]
        GEN["Request generator"]
        SCN["Private scenario source"]
        RUN["Run coordinator and release boundary"]
        SIM["Simulation engine: state, virtual time, events"]
        SCHED["PC service scheduler - PROVISIONAL"]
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
        RUN -->|"Assignment evidence"| TRACE
        SIM -->|"Actual service events"| TRACE
        TRACE --> EVAL
        SIM -->|"Display state"| GUI
        EVAL -->|"Results and completeness"| GUI
        GUI -.->|"Run-control intentions"| RUN
        CFG -.->|"Allocator configuration visibility OPEN"| GATE
        GATE <-->|"Local execution path"| LOCAL
    end

    subgraph ESP["ESP32 - later hardware deployment"]
        REMOTE["Remote allocation engine: same behavioral contract"]
    end

    GATE <-->|"Remote path over BLE or WiFi - choice OPEN"| REMOTE
```

The direct scenario-source-to-evaluation arrow supplies the complete original request cohort independently of assignment or completion events. Evaluation reconciles this fixed input with recorded outcomes, so an unassigned or unfinished request remains visible even if it produces no completion event. This is a private PC-side evaluation input, not an allocator input or an additional wire message. Evaluation has no feedback path carrying unreleased scenario data to the allocation boundary, coordinator or allocator. GUI result display does not relay future scenario data into allocation decisions.

The dashed configuration arrow is an unresolved visibility boundary, not permission to remove required fields or pass a nonconforming configuration. The provisional scheduler node and schedule arrow must be revisited if the lecturer assigns route control to the allocation engine.

## 6. Deployment and execution modes

**PC responsibilities:** scenario generation/storage, request release, authoritative simulation and virtual time, assignment records, proposed scheduling under Architecture A, evaluation/output and GUI. The hardware integration target is an allocator connected to this simulator, not a physical elevator-control system.

**ESP32 responsibilities:** execute allocation functionality and maintain the permitted observed/predicted model needed for decisions. It does not own the simulation clock, actual door/movement state, passenger completion evidence, scenario generator or evaluation results.

**Local development mode:** the execution boundary passes permitted inputs to a local allocation engine and returns its result. Same-process versus separate-process execution is open. Local placement must not grant access to scenario files, generator state or unrestricted engine internals.

**Remote hardware mode:** the execution boundary exchanges the confirmed contract structures with the allocation engine on ESP32 using the later chosen BLE or WiFi link. The elevator selection must actually occur on the ESP32; forwarding a PC-computed selection would not satisfy the allocation-deployment requirement.

The same behavioral contract means the same input meaning, online restrictions, allocation responsibility and response meaning in both modes. Identical source code or bit-for-bit outcomes across platforms are not promised. Where equivalent runs are compared, random choices, observable histories and time treatment must be controlled under a later agreed evaluation convention.

Connection setup, framing, message ordering, correlation/retransmission behavior, state synchronization and failure/recovery policy remain open. No silent switch from remote to local allocation after a failure is approved. In particular, this draft neither freezes virtual time while waiting for a response nor assumes zero computation/communication delay. The PC owns virtual time, but mapping wall-clock delays into it requires an explicit later decision.

## 7. High-level data flow and online information

1. **Preparation:** validate the configuration and establish a fixed scenario and initial conditions under agreed rules. The private scenario source supplies the complete original request cohort directly to evaluation, independently of allocator decisions and service events. Assignment and completion logs cannot define or shrink that cohort. Full scenario access stays on the PC evaluation side and does not cross the allocator boundary.
2. **Release:** the coordinator exposes a request only at its release event. Equal-timestamp requests follow stable input order under A-05; exposure does not dictate physical service order. Creation, release and decision need not have equal timestamps.
3. **Observations:** the simulation engine supplies the permitted elevator observations through the coordinator/execution boundary. The candidate `ElevatorState` describes reported floor, queue and optional load/person observations. Exact update triggers, ordering and freshness guarantees are unresolved. Missing optional observations are not automatically zero; a reported integer floor or queue does not reveal every physical detail.
4. **Decision:** the allocation engine receives the released `Request` and previously permitted context. It returns a `Response` identifying the request and selected elevator, subject to the confirmed approved definitions. Decision validation and recording do not authorize silent replacement with a different elevator if a response is unusable; exceptional handling remains open.
5. **Service, provisional A:** the PC scheduler determines an executable order for accepted allocations. The engine executes it and remains authoritative for capacity, movement and actual service events. The allocation engine receives subsequent permitted observations to reconcile its model.
6. **Measurement and presentation:** evaluation combines its independent complete original cohort with actual assignment/service evidence to calculate results and identify missing or unfinished service; results feed the GUI and agreed output. The full original scenario is not forwarded to the online allocator. Retain distinct creation, decision, metric-completion and physical-exit concepts internally; their serialization is not defined here. The objective remains the Task 2 unweighted fixed-cohort sum of destination completion minus original request creation time.

The candidate schema is summarized only to explain boundaries, not reproduced or authenticated here. Request fields and state reports must not be extended with private information. The online allocator cannot inspect unreleased requests, reconstruct them from generator state/seed, or treat actual future failures or completion times as observed facts. Predictions based on permitted current/past information are different from access to those future facts.

Preserve a required seed in the approved configuration. Whether that configuration must be sent in full to the allocator, what the seed determines, and how to avoid future-demand disclosure remain lecturer-clarification questions. A filtered view is not adopted as a replacement wire message. If the required exposure reveals future demand, component separation alone does not resolve the conflict.

## 8. Scheduling ownership: provisional A and alternative B

**Architecture A - preferred provisional arrangement:** the allocation engine chooses the elevator; the PC scheduler controls executable stop order; the simulator executes the schedule. The allocation engine's internal queues can be predictions or models of the shared service rules, not a second execution authority. Under this interpretation, the candidate elevator-only `Response` is sufficient to convey the allocation decision. The PC retains the executed queue, and reported updates allow the allocator to reconcile expectations.

This arrangement simplifies the allocation boundary and permits comparison of elevator-selection policies under the same service rules. It limits optimization freedom: a policy cannot independently select a different actual stop sequence. No particular insertion rule, priority policy, fairness bound or scheduling algorithm is selected here.

**Architecture B - alternative requiring clarification:** the allocation engine controls both elevator choice and stop order. The PC remains authoritative for physical state, clock and actual execution under H-01. This permits joint allocation/routing optimization, but requires an agreed means of conveying executable route decisions and reconciling stale plans. The candidate `Response` carries no route order; `ElevatorState.queue` is described as a report to the allocator, not an established reverse-direction route command. Do not repurpose it or add route fields locally.

The contract prose that the algorithm updates internal queues does not establish whether those queues predict service or command execution. Ask the lecturer which interpretation is required and, if B is required, how route decisions reach the simulator within the approved contract. Duplicating scheduling in PC and ESP32 is not adopted as a workaround: equivalent queues would require shared rules, sufficient observations and synchronized inputs, none yet established.

Comparisons under A evaluate allocation with common scheduling; under B they evaluate combined allocation and scheduling. Both can be meaningful, but their results answer different questions. Fair comparison requires declared common scenarios and service/latency conditions. Passenger fairness is separate: A-03 prevents disappearing unfinished requests but does not establish an approved maximum-wait or priority policy.

## 9. Preservation of approved Task 2 conventions

| Convention | Architectural consequence |
|---|---|
| A-01 | Track distinct ordinary passenger requests. Service stays in one elevator while allowing intermediate stops. Same-floor and invalid inputs need explicit handling; no silent discard or transfer extension. |
| A-02 | Record one fixed normal-operation assignment. Changing stop order does not authorize reassignment. Full-elevator recovery, failures and cancellation remain unresolved; no zero-latency assumption follows. |
| A-03 | Preserve the fixed policy-independent evaluation cohort and original clocks. Continue service after the last request arrival. Report incomplete/infeasible service explicitly; a completed-only subtotal is not a complete finite score. |
| A-04 | Engine events distinguish destination doors sufficiently open for alighting from physical exit completion. Capacity is released only at exit completion, not when the measurement stops. Boarding-start details and physical durations remain open. |
| A-05 | Enforce stable input-order exposure for identical timestamps. Earlier processed occurrences may be visible to later decisions; unreleased requests stay hidden. Exposure order does not fix routing. |

A-06 remains open within the confirmed approved schema constraints. The existence of configuration fields does not settle numeric values, detailed physical fidelity or all runtime semantics. This draft changes neither the Task 2 mathematics nor the approved assumptions.

## 10. Open questions and contract dependencies

The resolution-stage column distinguishes architectural closure from later detail. Task 3 must settle responsibilities, information visibility and required external interactions sufficiently to validate the boundaries. It does not require selecting numeric parameters, detailed message-handling rules, classes or output serialization now. Mixed-stage issues are split by scope below rather than silently resolved; a later detail becomes architectural if it changes an approved boundary or requires an incompatible public interaction.

| ID | Unresolved decision | Dependency and effect | Resolution stage |
|---|---|---|---|
| O-01 | Exact approved schema artifact/version and approval scope | Owner reports lecturer approval; do not claim the local candidate or an approval date is independently verified. Confirm the artifact before finalizing contract bindings. | Task 3: identify the approved artifact and scope sufficiently to finalize external architectural boundaries; detailed configuration validation belongs to Task 6. |
| O-02 | Actual stop-order authority and internal queue meaning | Lecturer clarification is required to finalize A versus B. Do not add routing fields, invert state-report direction or assume deterministic replication solves it. | Task 3 blocker: settle route authority and the required PC/allocator interaction before finalizing the scheduling boundary. |
| O-03 | Seed visibility and reproducibility | Clarify configuration exposure and a shared randomness convention where needed. Preserve required fields and online causality; seed equality alone is not proof of equivalent scenarios/runs. | Task 3 blocker: settle allocator visibility sufficiently to preserve online causality. PRNG, sampling and repeatability details may remain for Tasks 6-8. |
| O-04 | Full-elevator retry and exceptional recovery | Clarify whether surrounding retry prose is approved and how original passenger identity, clock, cohort and assignment survive it. No new request-link fields, automatic reassignment or clock reset is adopted. | Tasks 4, 8 and 11: detailed retry/recovery behavior. Revisit Task 3 only if clarification changes identity, assignment ownership or the external interaction boundary. |
| O-05 | Event timestamps and capacity boundaries | Clarify the semantics of the candidate ASSIGN/PICKUP/DROPOFF output events, door-opening threshold, boarding and exit timing. Preserve A-04 while keeping metric completion distinct from exit. | Tasks 4, 6, 8 and 10: detailed service events, physical values and output semantics, while retaining the approved separation of metric completion and exit. |
| O-06 | State updates and remote timing | Decide observation ordering/freshness and treatment of stale/duplicate messages, disconnects and response latency. Simulator and wall clocks are distinct; no numeric deadlines or timeouts are invented. | Task 3: clarify whether synchronization needs change the PC/allocator boundary. Message ordering, latency policy, timeouts and recovery details may remain for Tasks 4, 8 and 11. |
| O-07 | Output completeness and every-stop representation | Official Task 10 covers each stop. Clarify how the confirmed row definitions represent stops without passenger events and unfinished requests. Do not add STOP, status fields or unapproved output side channels. Internal evidence is not a substitute for the required external output. | Task 3: establish that the agreed output boundary can satisfy every-stop and completeness obligations, or record a required clarification. Exact representation remains for Task 10. |
| O-08 | CSV and simultaneous-request conventions | Approval of row definitions/enums does not automatically approve CSV encoding, sorting or event interpretation in surrounding prose. Resolve any ID-sorting conflict with A-05 without silently reordering input. | Tasks 4, 7 and 10: detailed ordering and serialization rules; A-05 remains fixed unless explicitly reconsidered. |
| O-09 | Physical inputs and generator parameters | Initial loads/commitments, demand settings, passenger-weight source and detailed service semantics remain open. Do not insert extra settings into closed contract objects or invent values. | Tasks 6-8: parameter definitions, generator behavior and physical-model details within the existing ownership boundaries. |
| O-10 | Deployment and technology choices | BLE versus WiFi, board/toolchain, programming language, framework and local process placement require later approval. Internal synchronization design cannot silently change the external contract. | Tasks 4 and 11: concrete implementation/deployment choices. Any constraint that prevents the approved PC/ESP32 split must be surfaced during Task 3. |
| O-11 | Original-contract publication permission | Keep the original reference and course material local and ignored. This draft contains original summaries only and grants no publication permission. | Before any original-source publication, if requested; not a Task 3 architecture blocker. Retain the source-handling restriction throughout later work. |

The JSON schema is the authoritative class-level data contract, subject to exact-version confirmation. Its confirmed fields, types, enums and closed-object rules constrain all later work. Agreed semantic checks may supplement structural validation; local restrictions on otherwise permitted class inputs need agreement. No surrounding proposal is promoted to an approved requirement by this draft.

## 11. Architectural review status

The component structure and approved PC/allocator separation are retained for continued incremental review. Task 3 closure still depends on resolving the architectural aspects identified in Section 10, especially the exact contract scope, stop-order authority and allocator information visibility, and confirming compatible synchronization/output boundaries. Lecturer-dependent questions remain open.

This is an HLD draft, not a declaration of Task 3 completion, contract compatibility closure or implementation readiness. Detailed issues assigned to Tasks 4-11 remain explicit dependencies for those tasks rather than additional requirements to complete their work during Task 3.
