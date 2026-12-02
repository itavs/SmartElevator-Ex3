# Task 4 - Approved Low-Level Design

**Task 10 follow-up:** The approved [complete-run export policy](OUTPUT_CSV.md) now implements truthful CSV for eligible runs and explicit rejection otherwise. C-02/C-03 remain format limitations for failures/incomplete service; they no longer block the owner-authorized restricted export implementation. Historical stage/status statements below describe their original review; architecture/model decisions remain unchanged.

## 1. Status, scope and authority

**Status: owner-approved; Task 4 is complete at the design/documentation level.** Class responsibilities, conceptual public method contracts, ownership, module boundaries, technology direction and the reviewed flows are approved. Exact type definitions, concrete error codes, compilable headers and the implementation dependencies in Section 15 remain open. No implementation is supplied. Task 5 has not started.

**Official scope, paraphrased:** Assignment PDF page 2, Task 4 calls for detailed abstractions, principal classes, and their public operations and parameters. This document refines the approved HLD without selecting Task 5's allocation algorithm, a concrete stop-scheduling policy, or later-task implementations.

| Source | Authority and use |
|---|---|
| Private official Assignment 3 PDF, pages 1-2 | Primary objective and ordered deliverables. Original source handling is documented in [references/README.md](../references/README.md). |
| [HLD.md](HLD.md) | Approved H-01 through H-04, Architecture A, logical component boundaries and PC/ESP32 deployment responsibilities. |
| [OPTIMIZATION_PROBLEM.md](OPTIMIZATION_PROBLEM.md) | Task 2 mathematics, fixed evaluation cohort, online boundary and A-01 through A-05. |
| [DECISIONS.md](DECISIONS.md) | Existing decision history and initial conventions; subsequent approvals in the owner conversation govern this design. |
| [CONTRACT_STATUS.md](CONTRACT_STATUS.md) | Final contract identity, agreed semantics and unresolved C-02/C-03 output dependencies. |
| Local-only `references/CONTRACT.md` | Final, binding external JSON/CSV contract, including its explicit surrounding behavior. The original remains unchanged and excluded from publication. |
| Owner's Task 4 approvals in the project conversation | C++/Qt/ESP-IDF direction and the refined execution, retry, evidence and GUI boundaries recorded here. |

The PDF remains primary for assignment requirements. Technology and architecture choices are project decisions, not claims about mandated lecturer technology. Existing files contain historical authorization/publication statements; the owner confirmed that Task 3 is completed and published at baseline `6940f54a9a0ea0ed9bc40db0ad46edba21a2c601`. This document does not rewrite that history.

Labels used below:

- **Approved requirement:** the PDF or final class contract, as distinguished in context.
- **Approved project direction:** an explicit owner decision, including H-01 through H-04 and the latest Task 4 refinements.
- **Approved LLD:** the reviewed abstractions, responsibilities, ownership and conceptual public method contracts. C++17-style declarations express the approved design; exact implementation types and compilable headers remain to be finalized.
- **Open:** a detailed behavior not supplied by the sources or not yet approved.

## 2. Approved technology direction and limits

| Approved project direction | Limit of this approval |
|---|---|
| C++17 as the common project language | Use C++17-compatible project declarations and library facilities; no dependence on C++20/23-only types. Exact compiler/library compatibility remains to be verified. |
| Qt 6 Widgets with QGraphicsView on PC | Rendering and GUI integration only. Qt does not own virtual time, physical service or allocation decisions. |
| ESP-IDF with C++ on ESP32 | SDK, task and communication integration stay outside the allocation core. Board, SDK release and toolchain are not selected here. |
| CMake-based build organization | Separate PC and ESP32 builds compile shared sources for their own targets; no shared binary or ABI is assumed. No build files are supplied. |
| Framework-independent allocation core | No Qt, ESP-IDF, FreeRTOS, sockets, file access or private scenario dependencies. |
| Existing C APIs where required | Thin platform integration is allowed; no separate C rewrite of allocation is selected. |

Exact Qt/ESP-IDF versions, Windows Qt kit/compiler compatibility, board resources, JSON libraries, BLE versus WiFi, framing and packaging remain open. No numeric performance target is an official requirement or a measured result.

## 3. Approved boundaries

1. **H-01:** SimulationEngine alone owns simulated physical state, virtual time and actual service events.
2. **H-02:** AllocationEngine provides the same allocation behavior locally and on ESP32 using only permitted online information.
3. **H-03:** The PC ServiceScheduler determines executable stop order. AllocationEngine selects an elevator; its queues are for prediction/reconciliation.
4. **H-04:** The reviewed major logical boundaries are retained. An HLD component need not map to one class.
5. AllocationEngine is separate from AllocationEndpoint. Local and remote adapters implement the execution boundary without placing transport in the core.
6. Logical passenger trips are distinct from external Request attempts. A valid allocation is final for its own attempt; a full-elevator failed pickup produces a new attempt as approved exceptional recovery.
7. RunCoordinator coordinates runtime retry creation and release. TripRegistry preserves original passenger identity, original call time and attempt history.
8. Physical-event processing follows simulation event, evidence recording, trip-state update, then follow-up work.
9. GUI display never advances physical time or directly mutates physical state.
10. C-02/C-03 remain unresolved Task 10 output-compatibility dependencies. Internal evidence is necessary, not a complete output solution.

## 4. Module separation

These are approved logical source-module boundaries; this document does not create source directories.

| Module | Contents | Dependency boundary |
|---|---|---|
| `allocation_core` | AllocationEngine, its permitted observed/predicted model, and plain value representations of configuration, Request, Response and ElevatorState | C++17 and the deliberately used standard-library subset only. No scenario, evaluator, GUI, transport or SDK. |
| `pc_simulation` | RunCoordinator, ScenarioSource, SimulationEngine, ElevatorRuntime, ServiceScheduler, TripRegistry, EventJournal and Evaluator | May use plain shared values; does not require Qt rendering or ESP-IDF. |
| `pc_gui` | Qt-based SimulationView and the PC GUI bridge | Receives immutable snapshots and sends control intentions. Qt types remain here or in PC adapters, not in shared public headers. |
| `pc_adapters` | AllocationEndpoint, LocalAllocationAdapter, RemoteAllocationClient and PC-side contract conversion | The local adapter calls the core. The remote client exchanges only final-contract data and never chooses an elevator. |
| `esp32_platform` | ESP32AllocationHost, SDK/C API integration and communication-side conversion | Owns an AllocationEngine instance for the remote deployment. Does not contain the PC simulator, original cohort or evaluation history. |

Plain contract values must not depend on Qt or SDK headers. Sharing their meaning and source representation does not require sharing a general-purpose JSON library. Parser selection and placement of reusable conversion helpers remain open.

## 5. Principal abstractions, responsibility and ownership

**Approved LLD:** rows marked essential identify a necessary role, not a requirement for a separate file or elaborate inheritance tree.

| Class, struct or interface | Responsibility | Owner / lifetime | Classification |
|---|---|---|---|
| SimulationConfig, BuildingConfig, ElevatorSpec, ElevatorState, Request, Response | Plain contract-compatible values; configuration is treated as immutable after validation | Owned values or immutable run-lifetime references; no platform handles | Essential values; exact type layout proposed |
| ScenarioSource | Holds canonical original input and supplies its fixed cohort independently of service outcomes | PC run lifetime; accessible to coordinator/evaluator, not allocator | Essential private role |
| RunCoordinator | Coordinates causal release, allocation responses, event processing and retry work | One per PC run; assembles or owns run services | Essential role |
| SimulationEngine | Owns virtual clock and all physical transitions; accepts service plans and emits actual events | Owned by the PC run; owns elevator runtime instances | Essential role |
| ElevatorRuntime | Holds one elevator's physical position/motion, doors, occupancy and accepted execution plan | Exclusively owned and mutated through SimulationEngine | Essential state; separate helper class recommended |
| ServiceScheduler | Proposes executable PC stop plans for final assignments and reconciles plans with actual service | One PC-run service; no physical-state ownership | Essential role; concrete policy open |
| AllocationEngine | Computes Response and maintains permitted prediction/reconciliation state | Owned by LocalAllocationAdapter on PC or ESP32AllocationHost on hardware | Essential portable core |
| AllocationEndpoint | PC-facing abstract execution boundary for configuration acceptance, readiness, observe, submit and collect | One active endpoint per run, owned by coordinator/run assembly | Essential interface |
| LocalAllocationAdapter | Implements endpoint behavior by calling a local AllocationEngine | Owns its local core instance | Essential local-mode adapter |
| RemoteAllocationClient | Implements endpoint behavior using the later selected wireless integration | PC run lifetime; owns platform connection resources | Essential remote-mode role; later hardware integration |
| ESP32AllocationHost | Receives existing contract structures and invokes the embedded core | Firmware/application lifetime; owns core and SDK-side resources | Essential later deployment role; no new wire protocol |
| TripRegistry, PassengerTrip, RequestAttempt | Maintain original identity/cohort/clocks, final per-attempt assignments and observed lifecycle history | Registry owns logical trips and their attempts on PC | Essential internal records |
| EventJournal, RecordedEvent | Retain assignment/lifecycle evidence and all actual physical outcomes, including failures | PC run lifetime; readers receive read-only evidence | Essential role |
| Evaluator, EvaluationReport | Reconcile the original cohort against evidence and compute truthful completeness/metrics | PC run service; reports are owned immutable values | Essential role |
| SimulationView | Present current physical snapshots and results; emit control intentions | GUI/main-thread lifetime, separate from run-state mutation | Essential GUI role; widget composition open |
| ContractCodec | Parse/encode exact contract structures and apply structural/domain checks | Platform boundary; may be ordinary functions rather than a class | Validation essential; wrapper class optional |
| RequestGenerator | Produce the later Task 7 original scenario from full approved configuration and separately defined demand settings | Scenario preparation only; no access from allocator | Required eventual role; implementation deferred |
| GuiBridge / snapshot mailbox | Deliver/coalesce snapshots and forward GUI intentions across execution contexts | PC GUI integration; no authoritative world state | Optional convenience, may be merged into GUI adapter |

No database, generic event bus, repository layer, dependency-injection framework or full event-sourcing architecture is introduced.

## 6. Internal data representations and external contract preservation

The following is an original mapping summary, not a copy of the private schema or example configuration.

| Final contract concept | Proposed C++17 representation | Serialization invariant |
|---|---|---|
| SimulationConfig | Plain value containing seed and BuildingConfig | Full approved configuration is delivered before requests; no filtered replacement configuration. |
| Building | BuildingConfig with name, Floors, elevator specifications and optional address/metadata | Preserve required/optional fields and closed-object constraints. |
| Elevator | ElevatorSpec with the stated static capacity, service-floor, initial-state, movement, door and passenger-service parameters | Internal name differs only to distinguish static specification from runtime; external keys remain unchanged. |
| Floors | A value supporting range or explicit-list alternatives, potentially `std::variant<FloorRange, std::vector<Floor>>` | Honor both permitted forms and their domain/uniqueness rules; add no discriminator field. |
| ElevatorState | Value with elevator_id, time_s, integer floor, ordered queue and optional persons/load_kg | Report actual execution queue and last floor passed during movement. Missing optional observations are unknown, not zero. |
| Request | Value with request_id, time_s, src and dst | Exactly the final Request fields; request_id is unique within the run, including retry IDs. |
| Response | Value with request_id and elevator_id | Exactly the final Response fields; no route, parent, status, timing or error extensions. |
| RequestsCsvRow / OutputCsvRow | Typed values for the existing CSV definitions | Preserve exact headers, encoding, ordering, timestamp definitions and event vocabulary. |

Identifiers can be represented by `std::string` while preserving their exact external meaning. Names such as `Time`, `Floor`, `Seed`, `TripId` and `EventId` below describe domain value types, not additional JSON fields. Numeric widths, parsing range and precision must be checked against the final contract and target resources before implementation; the draft does not silently narrow the schema's accepted numbers or truncate strings.

All explicit final-contract semantics remain binding, including stationary initial elevators with closed doors, the stated motion/door model, both capacity measures and clamped-normal passenger service timing. Remaining scenario values and unprovided sequencing/weight details are not invented here. Human metadata notes are not a hidden protocol.

### 6.1 Internal-only records

| Record | Necessary meaning |
|---|---|
| Cohort | Fixed original logical passengers and original call times, established independently of allocation; invalid inputs are reported separately under the agreed policy-independent validity rules. |
| PassengerTrip | Original passenger identity, original call time, source/destination, cohort membership and observed completion/physical-exit information. |
| RequestAttempt | Its immutable Request, release/receipt evidence, optional final Response, and observed service outcome; links internally to one PassengerTrip. |
| StopPlan | Ordered internal service actions, with the released request/assignment context needed for execution and references to relevant attempts/trips. Not a route message. |
| PhysicalEvent | A fact produced only by SimulationEngine: movement/door facts as needed, actual stops, failed pickups, boarding, destination completion or physical exit. Includes internal identity and actual virtual time. |
| EvidenceRecord / RecordedEvent | Internal evidence with journal identity/order, actual internally observed event/receipt timing and physical occurrence timing where applicable. Request creation time is retained separately; an exported ASSIGN timestamp is not receipt evidence. Not an external event envelope. |
| RetryIntent / RetryTiming | Reference to a recorded failed pickup and its logical trip, plus explicitly supplied creation/release timing. No default delay or retry policy. |
| ExecutionSnapshot / GuiSnapshot | Read-only current execution commitments or presentation data. Neither grants the allocator private state or future requests. |
| EvaluationReport | Completeness, unresolved/unfinished trips and only legitimately computable metrics. Not a new external output schema or file. |

Exact layouts and exhaustive internal lifecycle enumerations remain proposed. One actual stop must be identifiable internally even if it serves no passenger, or multiple passenger outcomes occur at that stop. Internal event identities are never added to Request, Response, ElevatorState or CSV.

## 7. Ownership and lifetime rules

**Approved LLD:**

- A PC run owns the configuration, scenario, coordinator, engine, scheduler, endpoint, registry, journal and evaluator for the duration of that run. Ordinary value ownership or `std::unique_ptr` for replaceable services is sufficient; no global mutable singleton is needed.
- SimulationEngine exclusively owns ElevatorRuntime instances and the accepted physical execution state. Scheduler outputs are proposals until the engine accepts them. A plan cannot overwrite an existing attempt's final elevator assignment or violate movement already committed for execution.
- AllocationEngine owns its observed/predicted model only. It has no pointer/reference to the scenario, registry, journal, evaluator or engine internals. The remote client does not own a hidden local decision engine.
- TripRegistry owns trip/attempt history as a projection of recorded evidence. It never moves elevators, opens doors, boards a passenger or releases physical capacity.
- EventJournal retains immutable evidence. A borrowed read-only evidence view is valid only while the owning run/journal is alive and is not mutated concurrently. GUI snapshots contain owned data, not borrowed journal iterators.
- Temporary const-reference parameters are borrowed for the call. An adapter that queues data must own/copy the needed value rather than retain a caller's stack reference. A long-lived shared immutable configuration is possible if its lifetime is explicit.
- The GUI owns widgets/graphics items on the GUI thread. A bridge delivers owned or `std::shared_ptr<const GuiSnapshot>` values across contexts. A GUI worker host may own the coordinator, but the GUI does not directly invoke mutable engine operations across threads.
- Approved execution model at design level: one serialized PC run loop processes engine/coordinator/registry/journal work. GUI and SDK communication contexts communicate through adapters. Exact OS-thread/task mechanics and shutdown/draining remain to be reviewed.

## 8. Approved conceptual public method contracts

Declarations in the tables express approved conceptual method contracts. Exact implementation type definitions and final compilable headers remain open; no method bodies, headers or source files are supplied. Ordinary constructors and interface destructors are omitted for readability.

`Result<T>` denotes a small explicit success/error result; `Result<void>` denotes status only. C++17 does not provide `std::expected`. This draft does not select a result library or a generic framework. Failures, timestamps and progress returned by these APIs are local information, not new external fields or messages.

### 8.1 Portable computation and execution adapters

| Conceptual declaration | Expected behavior and limits |
|---|---|
| `Result<void> AllocationEngine::initialize(const SimulationConfig& config);` | Initialize the core from the full configuration before requests. It may retain necessary permitted configuration, but cannot use seed/generator behavior to reconstruct future demand. |
| `Result<void> AllocationEngine::observe(const ElevatorState& state);` | Reconcile prediction with an allowed actual-state report. Freshness/duplicate rules require further review; no reverse physical command. |
| `Result<Response> AllocationEngine::allocate(const Request& request);` | Compute an elevator choice for an already released attempt and maintain corresponding internal prediction queues. Allocation method is deliberately unspecified. This synchronous core call performs no transport, GUI, file or OS scheduling work. |
| `virtual Result<void> AllocationEndpoint::configure(const SimulationConfig& config) = 0;` | Submit the full configuration once through the active adapter. Success means acceptance by the PC adapter, possibly only into its outgoing queue; it does not prove remote delivery, initialization or readiness. Requests remain gated on separately established readiness. |
| `virtual Result<void> AllocationEndpoint::observe(const ElevatorState& state) = 0;` | Pass an existing state report through the adapter without adding fields. Ordering/delivery guarantees remain open. |
| `virtual Result<bool> AllocationEndpoint::isReady() const = 0;` | Local-only readiness query: true requires the selected core to have successfully initialized from this run's full configuration, including seed. False means readiness has not been established; failure is explicit. No external message/acknowledgement is defined. |
| `virtual Result<void> AllocationEndpoint::submit(const Request& request) = 0;` | Submit a released Request only after readiness has been established, and track it by its existing request_id. It does not imply immediate allocation or zero virtual-time latency. |
| `virtual Result<std::optional<ReceivedResponse>> AllocationEndpoint::poll() = 0;` | Collect a response already available locally, or report no result/local failure. ReceivedResponse contains the exact Response plus locally observed receipt metadata; it is not transmitted as an added envelope. |

LocalAllocationAdapter implements AllocationEndpoint and owns a core. RemoteAllocationClient implements the same PC interface and handles platform communication. ESP32AllocationHost invokes the embedded core from decoded existing structures. Its detailed dispatch/startup interfaces are **open for Task 11 integration**, because framing/message discrimination and error propagation are not defined by a new protocol here.

Configuration acceptance and allocator readiness are different stages. LocalAllocationAdapter may establish readiness after successful synchronous core initialization. RemoteAllocationClient must not infer readiness from queue acceptance, a successful local send, elapsed time or an assumed zero latency. RunCoordinator gates Request submission until remote initialization with the full configuration has been established; pending readiness is not permission to send. The exact compatible remote readiness mechanism is an explicit Task 11 integration dependency, with its PC-side gate defined here. It must not add a JSON message, acknowledgement field or transport protocol. Startup failure or unestablished readiness prevents a successful run start; startup waiting/time behavior remains open.

Core errors cannot automatically become a JSON error Response: the external Response has no such fields. How a remote core failure becomes observable without changing the contract remains open. Local return values do not establish remote acknowledgements, new message types or timeout policy.

### 8.2 PC coordination and authoritative execution

| Conceptual declaration | Expected behavior and limits |
|---|---|
| `Result<void> ScenarioSource::load(const std::vector<Request>& originalRequests);` | Validate/retain original canonical input and input-validation evidence. No silent deduplication or policy-dependent filtering. Future rows remain private. |
| `std::optional<Time> ScenarioSource::nextReleaseTime() const;` | Supply the next original release boundary to coordinator only. Detailed release-latency convention is open. |
| `Result<std::optional<Request>> ScenarioSource::releaseNext(Time now);` | Expose at most the next permitted original Request in stable canonical order. Cannot reveal an unreleased batch. |
| `const Cohort& ScenarioSource::originalCohort() const;` | Supply the fixed original cohort to registry/evaluator independently of assignments and completions. Never an allocator dependency. |
| `Result<void> RunCoordinator::prepare(const SimulationConfig& config, ScenarioSource& source, const RunTimingConventions& timing);` | Prepare the run's already assembled services/cohort and request endpoint configuration; success here is not proof of allocator readiness. The coordinator checks the readiness gate before Requests. Supply approved internal run-timing conventions explicitly; source/config/timing lifetime must cover the run. Initial conditions remain subject to review. |
| `Result<RunProgress> RunCoordinator::step(Time limit);` | Coordinate the next permitted creation/release, physical boundary or available response without skipping dependent work. No concrete equal-time priority or remote waiting convention is selected. |
| `Result<RequestId> RunCoordinator::scheduleRetry(const RetryIntent& intent, const RetryTiming& timing);` | Verify a recorded failed pickup, reserve a unique attempt ID and coordinate later creation/release. Supplied timing must satisfy the declared chronology; no implicit immediate retry or backoff. |
| `Result<void> RunCoordinator::handleControl(const RunControlIntent& intent);` | Receive run-control intentions through the GUI adapter on the run execution context. Concrete controls and their timing behavior are not finalized. |
| `Result<void> SimulationEngine::initialize(const SimulationConfig& config);` | Establish the contract-required initial physical state. Initial loads, passenger weights and other unspecified run conditions must be settled before this contract is implementation-complete; no invented defaults. |
| `Result<void> SimulationEngine::applyPlan(const StopPlan& plan);` | Accept a valid executable plan using released service commitments only. Rejection must leave the previously accepted execution plan unchanged and return an explicit error. It cannot erase the already recorded final allocation. Coordinator retains that pending obligation; retry/replanning/error policy is open, and unresolved application failure makes service/run explicitly unsuccessful or incomplete rather than silently dropping the allocation. |
| `Result<EngineStep> SimulationEngine::step(Time limit);` | Advance authoritative virtual time up to the next relevant boundary no later than limit. Commit at most the next physical fact for coordinator processing, or return reaching a nonphysical limit. Exact simultaneous-event semantics remain open. |
| `std::vector<ElevatorState> SimulationEngine::observations() const;` | Project actual current execution state into the exact allowed external state records, at the engine's current time. Reported floor is not a replacement for internal physical position. |
| `ExecutionSnapshot SimulationEngine::snapshot() const;` | Provide current released commitments and physical execution context for PC planning/presentation. Not sent to the allocator. |
| `ElevatorSnapshot ElevatorRuntime::snapshot() const;` | Read-only observation of one runtime. Mutation is internal to engine-controlled execution, not public setters available to other components. |
| `Result<StopPlan> ServiceScheduler::planAssignment(const Request& request, const Response& assignment, const ExecutionSnapshot& state);` | Propose executable stop order for that final allocation. No insertion, priority, fairness or route-selection rule is chosen. |
| `Result<std::optional<StopPlan>> ServiceScheduler::reconcile(const PhysicalEvent& outcome, const ExecutionSnapshot& state);` | Successful empty optional means no plan change is needed; a value proposes changes after actual service, including removal of failed-attempt work where appropriate. Error is distinct from no change. Does not create/release retries or change earlier assignments. |

The distinction between request creation and release must be explicit when ScenarioSource is refined: its release methods cannot silently assume equality. RetryTiming and coordinator work queues are internal PC concepts, not additional SimulationConfig keys. The proposed RunTimingConventions parameter is a small internal run-setup value, not a new service or external schema: implementation setup must supply the subsequently approved retry creation/release rules and applicable timing/ordering conventions to RunCoordinator::prepare. Coordinator uses those rules to derive each RetryTiming when handling follow-up intent. Its exact representation and policy values remain open; no immediate retry, backoff or equal-time priority is selected. Missing required conventions must be reported rather than replaced with defaults.

### 8.3 Evidence, logical trips, evaluation and presentation

| Conceptual declaration | Expected behavior and limits |
|---|---|
| `Result<void> TripRegistry::initialize(const Cohort& originalCohort);` | Reserve original logical identities and their original clocks before decisions. Planned future input is not falsely recorded as an already observed service event. |
| `Result<FollowUpWork> TripRegistry::apply(const RecordedEvent& event);` | Apply a recorded creation/release/assignment/physical outcome once to trip/attempt history. Return necessary follow-up intent, such as retry needed; do not schedule it or mutate physics. |
| `Result<PassengerTripView> TripRegistry::trip(const TripId& id) const;` | Read original identity, attempts and observed progress; returned ownership/borrowing must be explicit. No allocator access. |
| `Result<RecordedEvent> EventJournal::append(const EvidenceRecord& evidence);` | Retain immutable internal evidence with actual observation/receipt timing, occurrence timing where applicable, and journal identity/order. Do not derive observed-at time from external CSV timestamps. Preserve physical source identity so the same physical event cannot cause duplicate application. Duplicate/conflict policy needs detailed review. |
| `EvidenceView EventJournal::viewUntil(Time cutoff) const;` | Read-only evidence observed no later than cutoff on the agreed internal evaluation timeline; physical facts must also have occurred by cutoff. Include actual stops, failures, boarding, completion and exit, not only successful CSV events. A late response is excluded from earlier views even if its ASSIGN row carries an earlier Request creation time. |
| `Result<EvaluationReport> Evaluator::evaluate(const Cohort& originalCohort, const EvidenceView& evidence, Time cutoff) const;` | Use only evidence actually observed by cutoff, with physical completion also occurring by cutoff; reject an inconsistent evidence view/cutoff rather than treating later facts as known. Reconcile every original passenger, calculate valid measured durations from original call times and report missing/infeasible service explicitly. A completed-only subtotal is not a complete finite score. |
| `GuiSnapshot RunCoordinator::guiSnapshot() const;` | Build current read-only presentation data on the run context. Does not expose mutable state or future scenario rows. |
| `void SimulationView::render(const GuiSnapshot& snapshot);` | Update widgets/graphics on the GUI thread only. Never changes assignments, occupancy, service timestamps or virtual time. |
| `Result<SimulationConfig> ContractCodec::decodeConfig(const std::string& json);` | Parse exact final structure and apply agreed structural/domain checks. Similar conversion roles exist for Request and ElevatorState; overload details/library selection remain open. |
| `Result<void> ContractCodec::validateAssignment(const Response& response, const Request& request, const SimulationConfig& config);` | Verify correlation, IDs and endpoint service eligibility. Current fullness alone is not automatically invalid allocation. |
| `Result<ScenarioData> RequestGenerator::generate(const SimulationConfig& config);` | Non-final future placeholder, not a sufficient generator contract: SimulationConfig does not contain all demand-generation settings. Tasks 6/7 must define any additional settings as separate scenario-preparation inputs without extending the approved JSON schema. Signature/parameters, demand rules and random protocol remain open. |

Evidence cutoffs use actual internally observed event/receipt timing and journal order, never the timestamp of an exported row as a substitute for observation. Physical events retain authoritative virtual occurrence time; remote responses retain actual PC receipt observations. Mapping wall-clock receipts into the evaluation/virtual timeline and resolving equal-time cutoffs remain explicit timing decisions before implementation. Until that mapping is defined, incomparable timestamps cannot be silently combined. Once defined, a response received after a cutoff cannot enter its evidence view merely because ASSIGN.time_s equals an older Request creation time. The original logical passenger clock remains the objective's start time; receipt timing does not reset it.

Full configuration delivery occurs once before requests; the generator receives it when preparing a generated scenario, and the active allocator receives it when configuring the run. The allocator never receives ScenarioData or the generator's internal state.

No complete OutputExporter contract is finalized while C-02/C-03 remain open. Later serialization may encode only valid existing OutputCsvRow values; it must not invent missing successful events or claim full output compatibility on that basis.

## 9. UML-style class relationships

This diagram shows principal types and ownership, not one process/thread per class. Contract values, conversion helpers and optional GUI bridge details are omitted for readability.

```mermaid
classDiagram
    direction TB

    class RunCoordinator
    class ScenarioSource
    class SimulationEngine
    class ElevatorRuntime
    class ServiceScheduler
    class TripRegistry
    class PassengerTrip
    class RequestAttempt
    class EventJournal
    class Evaluator
    class AllocationEngine
    class LocalAllocationAdapter
    class RemoteAllocationClient
    class ESP32AllocationHost
    class SimulationView

    class AllocationEndpoint {
        <<interface>>
        +configure(config)
        +isReady()
        +observe(state)
        +submit(request)
        +poll()
    }

    RunCoordinator "1" *-- "1" SimulationEngine
    RunCoordinator "1" *-- "1" TripRegistry
    SimulationEngine "1" *-- "1..*" ElevatorRuntime
    TripRegistry "1" *-- "0..*" PassengerTrip
    PassengerTrip "1" *-- "1..*" RequestAttempt

    RunCoordinator --> ScenarioSource : original release
    RunCoordinator --> AllocationEndpoint
    AllocationEndpoint <|.. LocalAllocationAdapter
    AllocationEndpoint <|.. RemoteAllocationClient
    LocalAllocationAdapter "1" *-- "1" AllocationEngine : local instance
    ESP32AllocationHost "1" *-- "1" AllocationEngine : embedded instance
    RemoteAllocationClient ..> ESP32AllocationHost : existing contract data

    RunCoordinator --> ServiceScheduler
    ServiceScheduler ..> SimulationEngine : read-only snapshot
    RunCoordinator --> EventJournal : record before projection
    Evaluator ..> EventJournal : actual evidence
    Evaluator ..> ScenarioSource : independent cohort
    RunCoordinator --> Evaluator
    RunCoordinator --> SimulationView : immutable snapshots
    SimulationView ..> RunCoordinator : control intentions
```

The diagram's remote dependency does not specify framing, message discrimination, transport or new message types. The same AllocationEngine class denotes separate instances compiled for each deployment, not an object shared over the network.

## 10. Normal Request flow

1. Validate configuration and original inputs; retain explicit input-validation results and a fixed original cohort. Canonical requests.csv order is time_s ascending, then request_id. A-05 exposes that list stably, without imposing service order.
2. Configure the selected local/remote endpoint with the full approved SimulationConfig, including seed, and establish actual allocator initialization/readiness before submitting Requests. Accepted/queued configuration alone is insufficient. Generator internals and future rows stay private.
3. At creation/release boundaries, coordinator records lifecycle evidence and releases only the permitted Request. It forwards permitted actual ElevatorState updates under the still-to-be-reviewed update convention.
4. The adapter invokes the local core or communicates with the embedded host. The core selects an elevator and maintains its own prediction queues; it does not return a route.
5. When a Response becomes available, coordinator validates it against the released attempt and eligibility rules, records observed receipt/assignment evidence and updates registry history. The attempt assignment cannot be overwritten silently.
6. ServiceScheduler proposes a StopPlan. SimulationEngine accepts only a physically consistent plan and owns its subsequent execution. If planning/application fails, the recorded valid allocation remains a pending obligation for its assigned elevator; it is not discarded or reassigned. Coordinator reports the failure and prevents a falsely successful run; detailed recovery remains open.
7. Each actual physical event follows Section 12 before dependent work continues. Source-door opening, boarding progress, destination measurement and physical exit remain distinct facts.
8. Evaluator combines the independently supplied original cohort with recorded outcomes. GUI receives presentation snapshots, never authority to create those outcomes.

No zero computation/communication delay is implied. ASSIGN.time_s remains the corresponding Request creation time, not response receipt time. In remote mode, true algorithm decision time may be unobservable from the approved Response; it is not fabricated from the PC receipt timestamp.

## 11. Full-elevator retry flow

1. SimulationEngine observes an actual assigned-elevator stop at which pickup fails because it is full. It emits a physical failed-pickup fact tied internally to that attempt and actual stop.
2. Coordinator records the fact in EventJournal and applies the recorded event to TripRegistry. No PICKUP or DROPOFF is fabricated.
3. Registry returns a RetryIntent for the same logical passenger. The previous attempt and its final elevator assignment remain in history.
4. Coordinator schedules retry work using the approved creation/release convention supplied through internal run setup to prepare; no convention is chosen by this draft. It owns the internal pending-work queue and run-wide unique-ID reservation. ScenarioSource's original cohort is not extended or rewritten.
5. At the scheduled creation event, coordinator creates the new Request with a new request_id and that attempt's creation time. Its source/destination remain the passenger's trip endpoints. Creation evidence carries the internal trip link; only the exact Request crosses the allocator boundary.
6. Registry applies the recorded creation and links the new attempt to the existing logical passenger. Coordinator exposes it only at its permitted release event, not when future retry work was merely planned.
7. The new attempt receives its own final allocation. No parent field, new error message or reassignment of the earlier Request is introduced.
8. Destination completion is measured from the original logical passenger call, irrespective of attempt count. Failed attempts never become additional independent cohort members.

**Illustrative trace only:** original call at 10, failed pickup at 18, retry creation at 19, destination completion at 32 and physical exit at 34 yield one passenger duration of 22. Using the successful attempt's clock alone would yield 13 and is not the approved objective. These values do not select delay, capacity, movement or retry policy.

Immediate versus delayed retry, creation versus release delay, equal-time ordering with original requests and prevention of zero-time retry loops remain open. Identifier formatting/comparison is not silently chosen. These are implementation-semantic dependencies to settle before the affected runtime behavior is implemented; they do not reopen the approved Task 4 responsibilities or conceptual interfaces.

## 12. Physical-event recording and single authority

**Approved event-processing sequence:**

1. Engine commits the next physical transition at its authoritative virtual time and emits an immutable PhysicalEvent with internal source identity.
2. Coordinator appends corresponding evidence to EventJournal. Journal identity/order does not turn the journal into a second physical engine.
3. TripRegistry consumes the RecordedEvent once, updating logical history and observed statuses only.
4. Coordinator processes returned follow-up work: retry creation/release scheduling, plan reconciliation, permitted observations, evaluation and snapshots. Successful reconciliation may require no new plan; errors are not equivalent to no change. An application error preserves the final assignment and is explicitly reported rather than silently losing service.
5. Dependent subsequent processing does not run between a physical fact and its required evidence/projection updates.

The approved design uses one serialized run-processing sequence, not a distributed transaction system. A logging/projection failure makes the run explicitly unsuccessful/incomplete; the system cannot continue to claim a successful complete evaluation. Detailed recovery from partial processing, duplicate evidence and shutdown remains open. No silent rollback/reassignment or physical transition performed by a projection is authorized.

Preserve all actual stops, failed pickups, boarding, measured destination completion, physical exit and unfinished trips. Distinguish planned actions from occurred events. Engine decides capacity release only at completed physical exit, not metric completion. No GUI animation, allocator prediction, registry setter or CSV row may create physical truth.

## 13. Objective, online boundary and GUI delivery

For each original valid logical passenger, retain original call time and observed destination completion. The objective remains the unweighted sum of completion minus original call time over the fixed, policy-independent cohort, under the Task 2 initial-state/service conditions. If any cohort member lacks completion, the completed subtotal is not a complete finite score. Invalid, infeasible, temporarily unavailable and unfinished service are not silently conflated or removed.

A-01 retains ordinary individual same-elevator service with intermediate stops. A-02 retains final ordinary allocation and explicitly approved per-attempt exceptional retry. A-03 retains original clocks/cohort and continued service after the last original arrival. A-04 retains destination-door measurement separately from finished physical exit. A-05 retains stable equal-time exposure and hidden unreleased requests. Neither retry nor this LLD alters those mathematical conventions.

The allocator receives full configuration including seed, released Requests and permitted ElevatorState/history only. It cannot receive private trip links, original future cohort, complete ExecutionSnapshot, EventJournal, generator state or future service outcomes. Predictions are not authority. The PC scheduler plans current released commitments rather than exploiting the unreleased scenario.

Approved GUI delivery boundaries:

- Engine/coordinator run processing is separate from the GUI thread. Mutable run objects are not read directly across threads.
- The PC bridge delivers immutable, timestamped GuiSnapshot values and separately forwards control intentions. Qt dependency and cross-thread lifetime handling stay in PC integration.
- Visual updates may coalesce to the latest snapshot; evidence and physical events may not be dropped. Coalescing must not create an unbounded GUI queue.
- Interpolation is presentation-only and must respect engine-provided motion segments. Animation completion never causes pickup, destination completion or exit.
- A rendering timer controls repaint requests, not physical event times. Slow rendering, minimized windows or a different frame cap must not change the simulated outcome under the same declared conditions.
- Do not build one full-history GUI item per request; presentation can summarize while complete required evidence remains retained on PC.

Wall-clock playback pacing and mapping communication delay into virtual time remain explicit open decisions. Neither an asynchronous endpoint nor a worker thread selects zero latency or freezing virtual time.

## 14. Error handling and resource principles

**Approved C++17/ESP-IDF-compatible direction:**

- Use explicit Result/status values for expected validation, transport and resource errors. No exception-based control flow is required; exact Error codes/library are not finalized.
- Use RAII for owned resources. Neither raw owning pointers nor platform-specific resource handles leak into allocation_core.
- Plan and measure container allocations, parser buffers and stacks. Disabling exceptions does not make allocation failure recoverable automatically; the selected resource strategy must handle exhaustion deliberately.
- Preserve missing optional observations as unknown. Never fabricate elevator IDs, successful service, actual decision times or defaults absent from the agreed model.
- Distinguish invalid contract input from a valid configuration that exceeds a device's supported resources. Do not silently truncate IDs, queues or elevators; agreed support limits and reporting require review.
- Retain immutable per-attempt final assignments. Duplicate/late/conflicting response handling requires an explicit policy; it cannot become silent reassignment or an extra independent passenger.
- JSON parsing is not schema/domain validation. Honor closed-object, numeric, floor, capacity and relational rules without loading a general validation framework into the core by default.
- Remote errors, acknowledgements, reconnect/fallback and timeouts have no invented external representation. Local error types do not change the approved message vocabulary.

## 15. Open decisions and resolution stages

| ID | Unresolved detail | Resolution boundary |
|---|---|---|
| L-01 | Exact implementation types, compilable declarations, Result/Error representation, concrete error codes and service construction | Implementation refinement within the approved conceptual interfaces; no further broad Task 4 design review is required. |
| L-02 | Retry creation/release convention, equal-time merge with original requests, duplicate failure handling and zero-time progress | Resolve before affected runtime implementation within the approved design. Do not insert an unapproved delay/backoff or new external fields. |
| L-03 | Compute/communication latency, response waiting, receipt-to-evaluation timeline mapping/equal-time cutoffs, late/duplicate/conflicting responses, disconnect/recovery and actual decision-time observability | Implementation-semantic refinement before affected Tasks 8/11 behavior. No implicit virtual-time freeze or zero latency. |
| L-04 | Simultaneous door/boarding/exit ordering, occupancy-start convention, initial loads, passenger-weight source and remaining initial conditions | Implementation-semantic refinement and Tasks 6-8 details, within final physical rules and A-04. No default weight or early capacity release. |
| L-05 | State-report cadence/freshness and how allocator predictions reconcile failed/finished attempts from permitted observations | Resolve before affected Tasks 8/11 integration. Queue reports alone do not guarantee full attempt-lifecycle observability; no new message or field is introduced. |
| L-06 | Allocation algorithm and its private prediction strategy | Task 5. This draft defines responsibility only. |
| L-07 | Concrete executable stop-order policy, treatment of committed movement and recovery from rejected plans while retaining final allocations | Later approved design before Task 8 implementation; no scheduling policy is selected here. |
| L-08 | PRNG, normal sampling/draw order, numeric precision/range and cross-toolchain reproducibility | Tasks 6-8; seed equality/shared C++ alone is not proof of identical runs. No incompatible configuration change. |
| L-09 | Separate demand-generation settings and non-final generator signature, generator behavior and precise request_id comparator | Tasks 6/7 with final CSV ordering and A-05 preserved. |
| L-10 | Qt/ESP-IDF versions, board, Windows kit, JSON libraries, memory budgets and build/deployment verification | Before relevant implementation; approved technology direction does not establish tested compatibility. |
| L-11 | Contract-compatible remote readiness establishment, BLE versus WiFi, framing/discrimination, fragmentation, buffers and remote failure reporting | Task 11 integration, while preserving the approved Task 4 interface constraints. No protocol or extra message types selected. |
| L-12 | Exact GUI composition, bridge/shutdown mechanics and performance measurements | Implementation refinement for Task 8; earlier numeric feasibility targets are proposals, not assignment obligations or results. |
| C-02 | Existing success events may not represent every actual stop, including failed pickup | **Unresolved Task 10 OUTPUT COMPATIBILITY ISSUE.** Internal stop evidence is required, but does not alone fulfill the official every-stop output deliverable. |
| C-03 | Literal three-row-per-request wording versus failed attempts and unfinished trips; original-clock scoring across attempts | **Unresolved Task 10 OUTPUT COMPATIBILITY ISSUE.** Task 10 cannot be completed until truthful compatible reporting is resolved. |

The external output remains exactly the approved columns and ASSIGN/PICKUP/DROPOFF vocabulary. No STOP event, extra column, parent identifier or alternative output file is adopted. C-02/C-03 are not declared solved by this design.

## 16. Design approval and implementation dependencies

The owner has approved the reviewed LLD responsibilities, conceptual public method contracts, ownership, module boundaries, retry/event flows, GUI separation and local/ESP32 allocation architecture. Task 4 is complete at the design/documentation level. Section 15 records implementation dependencies rather than a requirement for another broad design review. Approval does not resolve those dependencies or complete later tasks. Task 5 has not started; no allocation algorithm, concrete scheduling policy, transport protocol or implementation is supplied. Git publication is separate from design approval.

Documentation consistency, Markdown/link/table checks and Mermaid structural review are verification of this design document only, not compiled-code tests, measured performance or execution of the formal Task 9 testing-strategy deliverable.
