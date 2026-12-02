# Task 6 - Simulation Parameter Specification

## 1. Scope, authority and completion boundary

**Status:** Task 6 configuration specification completed within the authorized documentation scope, subject to the verification evidence in Section 11. Publication is pending separate approval. Task 7 has not started; no application configuration loader, generator, simulator, GUI or firmware is implemented.

**Official requirement, paraphrased:** Assignment PDF page 2, Task 6 requires a detailed JSON representation of simulation parameters agreed upon with the class. The final supplied class contract already settles that agreement; this task applies it to this project rather than reopening agreement or designing another schema.

**Final contract:** the unchanged local-only `references/CONTRACT.md`, identified by SHA-256 `A192DF9DD574933C2A4F8D391A2A308B2BF651C3B3C6C068A1ADCB9FA049B032`. Section numbers below refer to its explanatory Part A; schema references refer to Part B's first JSON block, Draft 2020-12. Owner confirmation establishes final authority; no unverified revision number or lecturer approval date is introduced. See [CONTRACT_STATUS.md](CONTRACT_STATUS.md) and [reference handling](../references/README.md).

This is an original English inventory and validation guide. Neither the private schema nor its supplied example is reproduced. The [original project example](../examples/simulation-config.example.json) is a configuration instance with independently chosen values, not a replacement schema or universal defaults.

The approved [HLD](HLD.md), [LLD](LLD.md), [allocation method](ALLOCATION_METHOD.md), [problem definition](OPTIMIZATION_PROBLEM.md) and [decision record](DECISIONS.md) govern project behavior. Later owner-approved Task 4/5 decisions supersede historical status statements in older documents; this task does not edit those historical documents.

## 2. Reading the inventory

All object keys below are exact external names; explanations are project paraphrases. `[]` in a path denotes an array element and is not a JSON key. `Floors` is a reusable value representation, not an extra object/key added to the configuration. R means required within its containing object; O means optional. Required children of an optional object apply only when that object is present.

**Defaults:** no configuration field has a schema `default`, and the contract specifies no missing-field substitution. Every required value must be supplied. Missing optional fields remain absent/unknown; omission is not zero, an empty string, a chosen lobby or a demand policy. JSON `null` is not an allowed substitute for any listed value. An empty metadata object is allowed.

**Consumers:** S = PC simulation/setup; A = allocation; G = later scenario generation; D = display/context. Full configuration is delivered even when the selected allocator does not directly use every field. Reproduction annotations identify relevant inputs, not claims that a field alone establishes deterministic execution.

## 3. Complete configuration inventory

### 3.1 Root and building

Contract Sections 4-5; schema `$defs/SimulationConfig` and `$defs/Building`.

| Exact path | Type / presence | Structural restrictions | Meaning, units and relationships | Direct use / reproduction relevance |
|---|---|---|---|---|
| `seed` | integer, R | No sign, magnitude or fixed-width bound is specified | Random initialization input; unitless. Required in the full configuration sent before requests. | S/G random behavior; A receives it but cannot reconstruct future demand/draws. Essential random input, insufficient alone for repeatability. |
| `building` | object, R | Closed Building object | Contains one building and its fleet. | S/A/G/D context; all behavior-relevant descendants must match for comparisons. |
| `building.name` | string, R | At least one character | Building label, no physical unit. Whitespace trimming/nonblank rules are not additional contract constraints. | D/setup identity, not an ETD cost. |
| `building.address` | string, O | Empty string is structurally allowed | Descriptive address only; no physical unit. | D; no direct ETD or physical effect. Avoid real personal data in shared scenarios. |
| `building.floors` | Floors, R | Range or nonempty unique integer list; see Section 3.4 | All building floor identifiers. Negative and noncontiguous values are supported. | S/A/G domain and eligibility; behavior-relevant. |
| `building.metadata` | object, O | Closed BuildingMetadata object; all its children optional | Restricted descriptive context, not an extension container. | D; hints may inform a separately approved method, but do not define demand or the approved ETD score. |
| `building.elevators` | array of Elevator objects, R | At least one item; each item closed | Static fleet; IDs unique semantically. No maximum fleet size is specified. | S/A; G may use serviceability. Behavior-relevant; no implicit future request count. |

### 3.2 Optional building metadata

Contract Section 6; schema `$defs/BuildingMetadata`. Parent `building.metadata` may be omitted; if present it may contain only these keys.

| Exact path | Type / presence | Structural restrictions | Meaning, units and relationships | Direct use / reproduction relevance |
|---|---|---|---|---|
| `building.metadata.building_type` | enum string, O | Exactly `office`, `residential`, `hotel`, `hospital` or `mixed` | Descriptive building category. | Possible causal hint, not an approved demand distribution or ETD feature. |
| `building.metadata.lobby_floor` | integer, O | No scalar bound | Main entrance floor; must belong to building floors. No requirement that every elevator serves it. | S/G context if later used; A receives it, current ETD does not add a lobby preference. |
| `building.metadata.occupants` | integer, O | At least 0 | Approximate building population, persons; not elevator occupancy or request count. | Context only in the current design; any demand use requires Task 7 definition. |
| `building.metadata.timezone` | string, O | Schema does not assert an IANA format or minLength | Intended IANA timezone label, for display; simulation timestamps remain elapsed seconds. | D only; not a change to virtual-time calculation. |
| `building.metadata.notes` | string, O | No length/content constraint in schema | Human-readable annotation. | Human use only; do not parse as configuration, demand settings or a hidden protocol. |

The IANA meaning is stated by the contract prose. A real timezone-identifier check belongs to later parser/display integration; this sample uses `Etc/UTC`. Do not claim the schema validates timezone membership, or turn a display label into an allocation clock.

### 3.3 Static elevator and passenger service

Contract Section 7; schema `$defs/Elevator` and its inline `boarding_time_s` object. All ten Elevator properties and all three boarding properties are required for each item.

| Exact path | Type / presence | Structural restrictions | Meaning, units and relationships | Direct use / reproduction relevance |
|---|---|---|---|---|
| `building.elevators[].id` | string, R | At least one character | Run-configuration elevator identity; unique across the fleet. No naming pattern or trimming rule is imposed. | S/A correlation; exact ID bytes affect approved ETD equal-score tie-breaking. |
| `building.elevators[].floors` | Floors, R | See Section 3.4 | Elevator stopping/service set; subset of building floors. Passing other floors is not a stop. | S/A/G eligibility; source AND destination must be served by the allocated car. |
| `building.elevators[].initial_floor` | integer, R | No scalar bound | Starting floor must belong to that elevator's service set. At t=0 the car is stationary with closed doors. | S/A shared initial anchor; initial passenger load/commitments are not specified by this field. |
| `building.elevators[].max_weight_kg` | number, R | Strictly positive | Maximum passenger load, kg, independently enforced with person capacity. | S actual capacity; A uses reported load versus this limit for risk. Does not provide incoming passenger weight. |
| `building.elevators[].max_persons` | integer, R | At least 1 | Maximum concurrent persons. | S actual capacity; A compares optional reported persons with this limit. |
| `building.elevators[].door_open_s` | number, R | At least 0 | Seconds from stopping until fully open for alighting under the agreed boundary. | S door/completion timing; A nominal opening cost. Zero is permitted. |
| `building.elevators[].door_close_s` | number, R | At least 0 | Seconds from closing start until movement can begin. | S door timing; A nominal closing cost. Zero is permitted. |
| `building.elevators[].max_speed_floors_per_s` | number, R | Strictly positive | Motion speed ceiling, floors/s. | S movement; A rest-to-rest travel estimate. |
| `building.elevators[].acceleration_floors_per_s2` | number, R | Strictly positive | Constant acceleration magnitude, floors/s squared; braking has the same magnitude. | S movement; A triangular/trapezoidal travel estimate. |
| `building.elevators[].boarding_time_s` | object, R | Closed object with mean, std, min | One passenger's normal entry-duration model, clamped from below; the same sampled passenger duration also applies to exit as stated by the contract. | S actual passenger service; A expected known one-person service, never future realized draws. |
| `building.elevators[].boarding_time_s.mean` | number, R | Strictly positive | Underlying normal mean, seconds; must be at least min. Not generally the post-clamp expectation. | S sampling; A clamped expectation. |
| `building.elevators[].boarding_time_s.std` | number, R | At least 0 | Underlying normal standard deviation, seconds. Zero makes service equal to mean, given min <= mean. | S sampling; A zero-variance branch or clamped expectation. |
| `building.elevators[].boarding_time_s.min` | number, R | At least 0 | Lower clamp, seconds; min <= mean. This is clamping, not resampling/truncating the normal distribution. | S clamp; A clamped expectation. |

All physical/service parameters are behavior-relevant for reproducible comparisons. This inventory preserves their definitions without choosing sampling mechanics or physical event ordering. Capacity release remains at finished physical exit, separately from measured destination completion under A-04. Identical entry/exit duration does not make their occurrence timestamps identical.

### 3.4 Both Floors representations

Contract Section 3; schema `$defs/Floors`. Applied independently at `building.floors` and every `building.elevators[].floors`.

| Representation / exact child | Type / presence | Structural check | Separate semantic check and interpretation |
|---|---|---|---|
| Range object | object alternative | Only min and max, both required | Inclusive integer interval; no assumption of a zero first floor. |
| `min` | integer, R in range | Integer; no scalar bound | Lower included floor; must not exceed max. |
| `max` | integer, R in range | Integer; no scalar bound | Upper included floor; must be at least min. Equality is allowed. |
| Explicit list / `[]` | array alternative, integer elements | At least one item, all unique | Exactly those floor IDs. Schema does not require sorted order or contiguity; a singleton is allowed. |

Do not require the same representation at building/elevator level. Set relationships compare meanings, not JSON spelling. Numeric floor separation is measured in floors, not the number of entries in a sparse list; no floor-height-in-metres parameter exists. Large intervals need not be eagerly expanded by future code.

## 4. Structural and semantic validation

### 4.1 Schema boundary

The schema root references SimulationConfig. Validate the full object against that root, not against Request or ElevatorState. Its reachable objects are closed: SimulationConfig, Building, BuildingMetadata, Elevator, boarding_time_s and the Floors range. Closed means no undeclared keys at ANY such level, including metadata. Arrays have the item, minimum-size and uniqueness constraints noted above. No nullable alternative, seed bound, fixed numeric width, general string maximum, fleet maximum or schema default is supplied.

JSON syntax and schema validation are different checks. JSON booleans are not integers/numbers for schema type checking; NaN and infinities are not JSON numbers. Schema integers are mathematical integral values; accepting or rejecting an integral JSON spelling such as 1.0 must follow the schema rather than a language's raw token classification. Representation overflow or unsupported resource size is a separately reported implementation limit, not a newly invented contract-invalid field.

### 4.2 Relational checks outside the schema

Contract Section 13 provides the binding cross-field checks. Only the first six rows below are configuration-instance checks; Request/Response checks need later runtime inputs.

| Check | Required interpretation | Sample evidence |
|---|---|---|
| Unique elevator IDs | Compare exact ID values across the fleet; schema does not enforce uniqueness by this property. | Cedar and Pine are distinct. |
| Every floor range ordered | max >= min, at building and elevator levels. | Both range instances are -1 through 6. |
| Elevator service set within building | Apply to range/list combinations, including sparse floors. No requirement for each elevator to serve every building floor. | Cedar serves -1..6; Pine serves {-1,0,2,4,6}, both within the building. |
| Initial floor in its service set | Transitive building membership follows from the previous check. | Cedar starts at 0; Pine at 2. |
| Boarding clamp compatible with mean | min <= mean independently for every elevator. | 0.2 <= 1.1 and 0 <= 0.9. |
| Lobby belongs to building, when supplied | No default lobby and no additional per-elevator lobby-service constraint. | Lobby 0 is included. |
| Later Request validity | src != dst; endpoints valid and at least one car serves both. | No Request file is produced in Task 6. Cedar's full coverage makes all distinct building-floor pairs serviceable in this illustration. |
| Later Response eligibility | Chosen car exists and serves both endpoints of the correlated Request. | Requires later released Request/Response inputs; not claimed tested here. |

An individual configuration may be valid even when some possible endpoint pair cannot be served by one elevator. Do not impose total all-pairs coverage as an extra configuration rule. For the original example we deliberately choose a full-coverage car, without making it mandatory.

Positive mean/speed/acceleration/weight and nonnegative standard deviation/minimum/door durations are schema checks, not additional relational checks. The documented IANA timezone intent is separate from the schema's string-only check. Passenger weights, initialization loads, reversal, boarding/exit sequencing and latency are not extra JSON fields waiting to be guessed.

## 5. Configuration ownership and delivery

1. PC contract conversion/validation checks full configuration before normal execution. The run owns immutable configuration for the consumers' required lifetimes, as specified by the LLD.
2. The later generator receives the full SimulationConfig, including seed, when preparing the scenario. Its scenario and future request rows remain private on PC.
3. RunCoordinator configures the single active AllocationEndpoint once for the run. LocalAllocationAdapter initializes AllocationEngine; RemoteAllocationClient later delivers the same approved data to ESP32AllocationHost/core. No filtered object replaces SimulationConfig.
4. A queued/accepted PC configuration is NOT proof of remote initialization. Requests wait for actual allocator readiness under the LLD; compatible establishment remains Task 11 work. No new external acknowledgement/message/field is introduced.
5. PC SimulationEngine uses building/fleet and physical parameters. ServiceScheduler uses static service/capacity constraints plus permitted released commitments. Coordinator/TripRegistry/EventJournal/Evaluator preserve original logical trips, clocks and complete evidence; GUI consumes read-only presentation snapshots.
6. The allocator receives configuration, released Requests and permitted ElevatorState reports only. It does not receive scenario contents, private passenger IDs, complete engine snapshots, evaluation evidence or generator state. Configuration receipt, snapshot capture and GUI rendering never advance virtual time by themselves.

Architecture A is unchanged: the allocator chooses a car; PC ServiceScheduler chooses executable stop order; SimulationEngine alone executes physics and virtual time. No loader, transport, build module or runtime parser is implemented by this specification.

## 6. Relationship to the approved ETD method

| Parameter group | Approved allocation use | Boundary preserved |
|---|---|---|
| Building/elevator floors | Validate endpoints and candidate membership. | Both src and dst matter; sparse/negative floors remain supported. |
| id | Correlate reports/final choices and exact-score unsigned UTF-8 tie-break. | No renaming or locale-sensitive tie-break is added. |
| initial_floor | Known stationary, closed-door initialization anchor. | Does not imply zero initial occupancy; required initial actual reports/readiness still apply. |
| Speed and acceleration | Nominal rest-to-rest travel costs for modeled legs. | A report's integer floor is an approximation anchor, not true current velocity/position. |
| Door opening/closing | Nominal components for raw stops, shadow work and new service. | No concrete PC route or residual phase is inferred. |
| Boarding mean/std/min | Approved expected clamped service for known hypothetical one-person entry/exit; precomputation may be used later. | Anonymous raw-stop passenger counts stay unknown/flagged, not guessed. The incoming passenger's own physical exit is excluded from destination score. |
| max_persons / max_weight_kg | Compare available optional occupancy observations with capacity for the approved narrow adverse-risk preference. | Current fullness is not permanent structural ineligibility; unknown persons/load are not zero. No passenger weight is inferred. |
| seed | Receive and retain as required configuration. | No future demand or actual service-draw reconstruction; no Monte Carlo or seed-based forecast is introduced. |
| Descriptive building/metadata fields | Available configuration context. | Current approved ETD/baseline do not derive demand, schedules, weights or clock values from them. Notes remain human-only. |

The exact formulas, P-01 through P-08, D-01 through D-05, preferred-pool rule, baseline, examples and complexity remain in [ALLOCATION_METHOD.md](ALLOCATION_METHOD.md), unchanged by Task 6. Qualifying complete state delivery and replay storage are approved internal operating/resource conventions, not JSON settings or new transport metadata.

## 7. Randomness and reproducibility

The final contract requires the same configuration/seed to reproduce random behavior under the same declared allocation and service conditions. All run randomness must follow the seed-initialized random mechanism. This is a requirement to implement and verify later, not a measured result of this documentation task.

Seed alone does not specify PRNG algorithm/version, seed-to-state mapping, normal sampler, draw order/stream separation, passenger draw association, numeric precision or platform math. Those decisions must make repeatability and fair algorithm comparisons achievable; they are not waived because this contract omits mechanisms. Do not claim that arbitrary simulators already produce identical runs. An algorithm-dependent number/order of service draws could undermine comparison unless the later convention handles it explicitly.

Preserve the same sampled entry/exit duration relationship while keeping physical events distinct. The ETD core computes nominal expectations and must not consume/reconstruct actual future service samples. A zero-variance example branch tests a parameter boundary, not the general random protocol.

No universal seed, initial occupancy, weight distribution, time horizon, rate, memory budget or request-count default is adopted. Future C++17 numeric widths and ESP32 limits must be reported as supported-domain/resource constraints when necessary, without silently truncating contract-valid values.

## 8. Task 7 dependency, without performing Task 7

SimulationConfig contains seed, static building/fleet data and optional building descriptors. It contains **no request count, generation horizon, arrival-rate/time distribution, endpoint-selection distribution or demand-mode parameter**. Building population is not a request count; building type/lobby are hints rather than a specified stochastic demand model. Boarding-time distribution describes service duration, not arrival times. Notes are not machine settings.

Therefore the JSON is a required generator input but does not alone determine the request list. When Task 7 is authorized, decide how separate scenario-preparation inputs supply demand size/duration, release-time behavior and valid source/destination selection while preserving the closed SimulationConfig unchanged. This identifies needed decisions; no extra settings format, extension schema, values, generator signature or demand algorithm is selected here.

Task 7 must also settle the reproducible random protocol and exact request_id comparator consistent with time_s-then-request_id ordering. Runtime failed-pickup retries remain coordinated by RunCoordinator, not added as independent original passengers by the scenario generator. No requests.csv, retry policy or generator implementation is produced now.

## 9. Original illustrative JSON instance

[simulation-config.example.json](../examples/simulation-config.example.json) supplies every required field, all five optional metadata fields and optional address using fictional descriptions. Its seed 73129, two named cars, eight building floors (-1 through 6), distinct service sets, motion/capacity/door values and boarding distributions were chosen for this project. They are not copied from the source example, performance targets, calibrated measurements or production defaults.

The instance exercises range and sparse-list Floors, different initial positions and positive as well as zero boarding standard deviation. It serves the Task 6 JSON representation deliverable and makes relational checks concrete. It does not define a complete demand scenario or runnable comparison because Task 7 demand and later operational conventions remain open.

Omitting optional metadata/address is allowed; missing optional occupancy is a later ElevatorState issue, not an initial capacity value in this example. No schema, private source file, original source example, request list or application validation module accompanies it.

## 10. Deferred implementation and compatibility dependencies

| Dependency | Later boundary / consequence |
|---|---|
| Demand inputs, PRNG/sampling/draw association and request ID ordering | Task 7/affected Task 8 behavior; supply the generator's missing information without changing SimulationConfig. |
| Initial loads/commitments, passenger weights, occupancy start, physical boarding/exit order, retries/equal-time ordering and zero-time progress | Affected Task 8 implementation; fixed initial floor/motion/doors and A-04 exit boundary remain binding. |
| PC executable scheduling and prediction divergence | Task 8; no route policy selected by Task 6. |
| Numeric ranges, precision, normal expectation implementation and finite-run replay/resource budgets | Tasks 8/11; preserve contract meaning and D-01 through D-05, report unsupported inputs explicitly. |
| Configuration readiness, ordered qualifying reports, latency/receipt-time mapping, errors, transport and session recovery | Tasks 8/11 under approved HLD/LLD/Task 5 boundaries; no JSON or protocol extension. |
| C-02 and C-03 | **Unresolved Task 10 output-compatibility dependencies.** Every-stop, failed-attempt and unfinished-trip reporting still require resolution. Internal evidence alone does not fulfill Task 10. No STOP event, columns or alternative output file. |

A-01 through A-05 and the original fixed-passenger, original-call-to-destination sum remain unchanged. Each retry has a new Request ID and its own final allocation; internal PC trip links preserve the original passenger and clock. Task 6 neither resolves output compatibility nor authorizes later-task execution.

## 11. Verification evidence and completion criteria

Verification on 2026-12-02 distinguishes actual automated checks from document review:

- **Source/document review:** re-read the official two-page PDF, final local contract, HLD, LLD, Task 2 model, decisions, contract status and approved ETD design. Inventory entries trace to contract Sections 3-7 and reachable schema definitions; Section 4.2 traces relational rules to Section 13. Class agreement is already established by the recorded owner confirmation.
- **Automated JSON/schema checks:** parse the original example as JSON; validate against the actual locally extracted schema without publishing it. An existing general Draft 2020-12 validator was not found. A temporary, fail-closed schema-subset evaluator outside the repository checks every assertion keyword reachable from this schema's configuration root; unknown keywords fail rather than silently pass. This is not general Draft 2020-12 conformance certification or application parser implementation.
- **Automated semantic checks:** the sample passed unique-ID, range-ordering, service-set-inclusion, initial-membership, lobby-membership and boarding min/mean checks; its timezone was found in the existing timezone database. All 82 structural/semantic negative and boundary controls passed, including optional absence/empty metadata and allowed zero/singleton/negative-floor cases. Schema-valid relational failures were rejected separately. No runtime Request/Response behavior is claimed tested.
- **Automated documentation/Git checks:** field-inventory coverage against schema properties/required sets, relative links, Markdown table shape/fences, whitespace, unchanged official task descriptions/order, restricted-source hash/exclusions and exact changed/staged file scope. Full new files and the roadmap diff receive manual review before commit.
- **Review perspectives:** contract coverage, HLD/LLD ownership, ETD inputs, seed/repeatability limits, actual Task 6 coverage and Git/publication safety are reviewed separately. No benchmark, compiled test, simulator execution or Task 9 testing strategy is implied.

Task 6 is complete for its specification scope when the inventory covers all configuration fields, class agreement/final authority are recorded, the original JSON instance passes structural and relational checks, no incompatible fields/defaults or private sources are introduced, and the authorized documentation/Git verification passes. Demand-generation and operational implementation dependencies do not invalidate this parameter deliverable or authorize Task 7. Publication remains separate; later tasks require owner authorization.
