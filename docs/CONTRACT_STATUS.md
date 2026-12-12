# Shared Class Contract - Final Authority and Compatibility Status

**Task 10 subsequent owner decision:** [OUTPUT_CSV.md](OUTPUT_CSV.md) defines the approved project eligibility/rejection policy. Export succeeds only for completely representable successful runs; failed pickups, retries, cancellation/incomplete service and unsupported stop coverage fail explicitly without a CSV. C-02/C-03 are handled within that restricted scope, not made universally representable or declared new lecturer requirements. The historical analysis below remains the rationale; its earlier demand for clarification is superseded for this authorized implementation. The final source/schema is unchanged. The [current crosswalk](REQUIREMENTS_TRACEABILITY.md) covers implemented interfaces and evidence.

## 1. Authority and exact local version

The owner previously reported lecturer approval of the shared JSON schema on 2026-11-29 and has now explicitly confirmed that the exact supplied `references/CONTRACT.md` is the FINAL, AUTHORITATIVE class contract for SmartElevator-Ex3. This record relies on that owner confirmation; it does not invent the lecturer's original message date or a new revision identifier. No further version confirmation is required.

The unchanged local file has whole-file SHA-256 `A192DF9DD574933C2A4F8D391A2A308B2BF651C3B3C6C068A1ADCB9FA049B032`, identifying the final reference. Its schema is Part B's first JSON block, Draft 2020-12; the second block is an example configuration. The owner's instruction makes explicit surrounding behavior, including configuration delivery and CSV conventions, binding as well. Example values are not universal defaults.

The official PDF governs assignment objectives, deliverables and task order. The final class contract supplies agreed data and behavioral conventions. Genuine conflicts with the PDF or approved A-01 through A-05 are surfaced below, not resolved by silently changing either source. Class agreement is reached. Task 3 subsequently received separate architectural completion approval; receiving the contract alone did not complete it and does not complete Task 6.

The original contract and course material remain local and ignored; source-publication permission remains unconfirmed. No complete schema, source text or example configuration is copied into tracked files. This record contains original summaries and compatibility analysis only.

## 2. Fixed contract obligations

| Contract location | Binding behavior and project consequence |
|---|---|
| Sections 2-7 and schema | Preserve definitions, required/optional fields, types, enums and closed-object constraints. Honor stated units, floor representations, capacities and the motion/door/boarding model. Clamped-normal passenger service timing and the stated boarding/exit relation are fixed; detailed sampling conventions remain for later work. |
| Section 4, SimulationConfig | Deliver the approved configuration including seed once to generator and allocator before requests, locally and in ESP32 mode. Do not remove seed or substitute a filtered nonconforming object. |
| Online allocation, PDF and Task 2 | Receiving seed does not permit using it or generator behavior to reconstruct unreleased requests. Full scenario data and generator state remain private on PC; only released requests and permitted state enter allocation decisions. |
| Section 8, ElevatorState | Retain elevator_id, time_s, integer floor and ordered queue, with optional persons/load_kg. Moving floor means the last floor passed. Empty queue is described as idle; that statement does not define an additional fault/health protocol. |
| Sections 9-10, Request/Response | Request retains request_id, time_s, src and dst. Response retains request_id and elevator_id only; the selected elevator serves both endpoints and allocation is final. No route fields. A full-elevator failed pickup explicitly triggers a new request_id; see Section 5 for its modeling implications. |
| Section 11, requests.csv | UTF-8, comma delimiter, decimal point, the defined columns and ordering by time_s ascending then request_id. A-05 exposes that canonical list stably; exposure does not dictate service order. |
| Section 12, output.csv | Retain request_id, time_s, src, dst, elevator_id, event and floor, and only ASSIGN, PICKUP and DROPOFF. ASSIGN uses request creation time; PICKUP uses source-door opening; DROPOFF uses destination-door opening. No added columns or event types. |
| Section 13 | Apply listed semantic checks: unique elevator IDs, floor relationships/ranges, initial floor, boarding-distribution bounds, request validity and elevator endpoint eligibility. Schema-valid alone is not semantic/physical validity. |

The same-config/seed statement sets a binding repeatability requirement under the same declared allocation/service conditions. A concrete cross-simulator PRNG, sampling and draw-order convention is not supplied. Later work must make these consistent to meet the requirement; it is not waived by missing implementation detail, and seed equality alone is not evidence that equivalent runs have been achieved.

## 3. Architecture A: compatible project choice

The owner selected Architecture A provided the final contract contains no explicit contradiction. The consistency review found none: Response conveys elevator choice, the algorithm maintains internal queues, and ElevatorState reports actual state toward it. The contract does not explicitly make internal allocator queues physical execution commands.

The chosen project split is: PC simulation owns physical state, virtual time and actual service events; the PC service scheduler determines executable stop order; the independent allocator selects an elevator locally or on ESP32. Its internal queues are maintained for prediction/reconciliation with actual reported queues, not discarded or treated as competing execution authority. The later PC implementation uses an append-only service plan.

This is project design, not a claim that the lecturer prescribed Architecture A. It requires no added route fields, reversed ElevatorState commands or duplicated scheduling authority. B was reviewed but is not selected. The separately approved trip/attempt convention below closes C-01 at the architectural level; C-02/C-03 remain unresolved downstream output compatibility issues. See [HLD.md](HLD.md).

## 4. Preserved model and event-time interpretation

A-01 through A-05 in [OPTIMIZATION_PROBLEM.md](OPTIMIZATION_PROBLEM.md) and [DECISIONS.md](DECISIONS.md) remain unchanged: ordinary individual same-elevator trips with intermediate stops; fixed normal-operation assignment; original fixed cohort/clocks; destination measurement distinct from physical exit; and stable input-order exposure.

ASSIGN.time_s is the corresponding Request attempt creation time even if the actual decision comes later. It does not approve zero latency; actual decision time remains internal. Without retries, DROPOFF minus ASSIGN expresses original call-to-destination duration. With retries, the successful attempt alone omits earlier waiting; evaluation uses its internal trip linkage and original logical-passenger call time instead, without changing external timestamp semantics. Physical exit and capacity release occur separately after modeled alighting. The short output description that a passenger exited must not collapse the explicit nonzero exit duration into the door-opening measurement event. No additional output event is introduced.

The contract defines canonical CSV ordering before exposure. A-05 then exposes that input list stably: these rules apply at different boundaries and are compatible. The generator canonicalizes equal timestamps by bytewise ID order. The [crosswalk](REQUIREMENTS_TRACEABILITY.md#compatibility-and-evidence-limits) distinguishes the in-memory list from file input.

A-06 now covers only unspecified details within the final contract. Explicit units, representations, capacities, motion/door/boarding definitions are no longer unapproved proposals. Scenario values and unprovided execution rules remain for later work; the example is not universal defaults.

## 5. Approved retry convention and unresolved output compatibility

| ID | Final rule versus existing requirement | Impact and unresolved decision |
|---|---|---|
| C-01 | Approved project convention reconciling retry with A-02/A-03 | Distinguish logical passenger trips from external Request attempts. A failed full-elevator pickup creates a new request_id as required. Each valid allocation remains final for its own attempt; a new attempt is explicitly approved exceptional recovery, not reassignment of the earlier Request. Maintain internal PC-side links preserving the original passenger, original call time and fixed cohort across retries. Failed attempts add no independent passengers and never reset measurement. Architectural interpretation is approved; detailed lifecycle/recovery mechanics remain for Tasks 4/8/11. No parent field or external schema change. |
| C-02 | Open downstream OUTPUT COMPATIBILITY ISSUE: passenger events versus PDF Task 10 every-stop line | A failed full-elevator pickup can be an actual stop without truthful PICKUP or DROPOFF. ASSIGN at creation time is not that stop. Preserve all stops/failed pickups internally in Tasks 4/8. Task 10 checks every actual stop before allowing an export and explicitly rejects uncovered stops. Never fabricate success, add STOP/columns or introduce an alternative output file. |
| C-03 | Open downstream OUTPUT COMPATIBILITY ISSUE: three rows per request versus failure/non-completion and A-03 | A failed attempt or unfinished trip cannot truthfully supply all three success events. Preserve original cohort/clocks, trip-to-attempt links and unfinished-service evidence in Tasks 4/8. Task 10 rejects runs for which the three required rows cannot be justified. This is not a component-boundary blocker. A completed-only subtotal is not a complete score; internal detection alone does not resolve external representation. |

C-01 is now explicitly owner-approved project modeling, consistent with the original fixed-passenger objective; it does not alter the final contract or ordinary-service conventions. C-02/C-03 remain genuine downstream coverage issues, not uncertainty about approval and not resolved by recording internal evidence. The approved restricted policy closes the implementation milestone. A wider external representation would require class-level clarification.

The existing PC components have explicit internal evidence responsibilities: the coordinator retains each logical passenger, its original time/cohort membership, all Request-attempt relationships and final allocations; the simulation engine determines all actual stops, failed pickups, boarding, destination completion and physical exit; event recording retains that evidence and evaluation reconciles it against the independent original cohort to identify unfinished trips. Never fabricate PICKUP or DROPOFF for service that did not happen. No new JSON/CSV fields, event types or alternative output file are authorized. Complete internal evidence is necessary but does not alone fulfill Task 10.

Illustrations, not parameter defaults: original call at 0, retry at 20 and destination at 30 still represents 30 units for the original trip, not 10. Creation at 10, decision at 13 and destination-door opening at 24 yield 14, not 11. Door opening at 22 and physical exit ending at 24 measure completion at 22 and retain occupancy until 24.

## 6. Dependencies recorded at the Task 3 design review

| Category | Items | Stage boundary |
|---|---|---|
| Approved architectural conventions | H-01/H-02/H-03 and C-01 logical-trip/attempt distinction, final allocation per attempt and explicit exceptional retry | Task 3 architectural completion and major component boundaries are approved. Preserve original cohort/clocks. The subsequent [implementation](REQUIREMENTS_TRACEABILITY.md) covers lifecycle, recovery and transport. |
| Project choices within the contract | H-03 chooses A; internal predictions versus PC execution; evidence and GUI separation | Record architectural choices in HLD. Later choices must preserve the final contract and approved C-01, and cannot silently resolve C-02/C-03. |
| Later operational details | Concrete scheduling/allocation rules; state-update cadence/order; latency/disconnect policy; boarding/exit sequencing; weights and initial loads | Tasks 4-8/11 as applicable. No algorithm, timeout value or physical default is selected here. |
| Later generator/repeatability details | Demand patterns, duration/count, PRNG/sampling/draw order and request_id comparison | Tasks 6-8. Additional private settings must respect closed contract objects; no new public fields are adopted. |
| Open downstream output compatibility | C-02 every-stop coverage; C-03 truthful failed-attempt/incomplete-trip representation and the three-row claim | Task 10 completed within the owner-approved eligibility/rejection policy. Universal representation remains open. Tasks 4/8 must preserve all supporting internal evidence. No invented event names, columns, alternative output file or claim that internal logs alone fulfill Task 10. |
| Later deployment choices | Language/framework, process placement, ESP32 tools, BLE versus WiFi and transport framing/correlation | Tasks 4/11; same allocation behavior and full configuration delivery remain binding. |
| Source-publication permission | Distribution of the original contract/course material | Separate from version authority. Keep the source local unless publication permission is supplied. |

## 7. Closed earlier review concerns

The following concerns are superseded: whether class agreement exists; whether this exact local version is final; whether full configuration including seed is delivered; whether CSV order, encoding, event names and explicit timestamps are binding; and whether internal queues alone require B. None needs another version-confirmation request.

Relational validation follows final semantic rules and later validation design, not schema rewriting. The prose column-count typo does not override the explicit header. C-01 is closed as an architectural interpretation by explicit owner approval, not by structural validation. C-02/C-03 remain unresolved output compatibility dependencies.

## 8. Architectural closure and documentation alignment

Class §11 file interchange now reaches the local and remote simulator through the shared PC request importer. Its supported numeric and resource domain is documented in the [input guide](REQUEST_GENERATOR.md#external-request-csv-input). C-02 and C-03 concern output and remain open under the original event vocabulary. [Concrete failed-stop and retry examples](OUTPUT_CSV.md#compatibility-review-with-external-request-input)

The published HLD records H-01 through H-04 and the logical-trip/attempt convention. A-01 through A-05 and the original passenger objective remain in effect. See the [CSV policy](OUTPUT_CSV.md) for C-02/C-03 and the [crosswalk](REQUIREMENTS_TRACEABILITY.md) for Task 11 and subsequent reports. The original contract is private.
