# Shared JSON Schema - Approval and Compatibility Status

## Evidence and authority

Recorded on 2026-11-29 from the owner's explicit report that the lecturer officially approved the shared JSON schema distributed through the course group. This records the reported approval; the lecturer's original message, actual approval date and exact approved artifact/version have not been independently inspected. Do not invent them or treat their absence as absence of approval.

The class-level JSON agreement required by official Task 6 has been reached, as reported by the owner. The approved JSON schema is the authoritative class-level data contract, subject to identifying its exact approved version. The official assignment PDF remains the primary source for the objective, deliverables and task order. Any conflict requires explicit clarification rather than a silent override of either source or approved project conventions.

This is documentation maintenance, not HLD, LLD, Task 6 execution or contract implementation. Tasks 3-12 remain pending and require approval. A-01 through A-05 remain unchanged; A-06 and unresolved service semantics are not approved by implication.

## Local artifact and version confirmation

- The unchanged local reference is `../references/CONTRACT.md`. It remains ignored by Git; publication permission has not been confirmed. Do not copy the contract, embedded schema or example into tracked files.
- Candidate schema location: Part B, the first JSON fenced block, described as `elevator-contract.schema.json`, Draft 2020-12. The second JSON block is an example configuration, not the schema.
- Whole-reference SHA-256: `A192DF9DD574933C2A4F8D391A2A308B2BF651C3B3C6C068A1ADCB9FA049B032`. This identifies the reviewed local file only; it does not prove that the lecturer approved these exact bytes.
- Before binding implementation to this candidate, match the actual approved attachment, revision or digest to the local schema and confirm the approval scope. Keep version evidence outside schema instances unless the approved schema itself provides a version field.
- Approval of the JSON schema does not automatically approve all surrounding prose, CSV serialization rules, examples or sample numeric values as defaults. If the confirmed approved schema includes CSV-row definitions, their structural constraints and event enums are part of that schema; this still does not establish CSV encoding, ordering, event timing or scoring semantics.

## Consequences for the existing model

The approved conventions in [OPTIMIZATION_PROBLEM.md](OPTIMIZATION_PROBLEM.md) and [DECISIONS.md](DECISIONS.md) remain in force:

- A-01: one ordinary passenger, different endpoints, same elevator with intermediate stops allowed; invalid and same-floor inputs require explicit handling.
- A-02: one fixed normal-operation assignment; exceptional recovery and latency remain open.
- A-03: a fixed, policy-independent cohort and original request clocks; continue service and report incomplete requests explicitly.
- A-04: measured completion when destination doors sufficiently permit alighting; capacity is released only at physical exit completion.
- A-05: stable input-order exposure at identical timestamps, without revealing unreleased requests or imposing service order.

The schema fixes data structures within its confirmed scope. It does not itself settle every physical parameter, runtime value, event meaning or exceptional lifecycle. Read the still-open A-06 items within the approved schema's structural constraints, not as permission to select incompatible fields or types. Task 2 notation is conceptual; it is not a competing wire format. Map it to the confirmed contract in later approved work.

## Reclassification of the 2026-11-27 contract review

The issue numbers below refer to the owner's read-only review report in this conversation. Locations refer to sections of the unchanged local reference. Suggestions to change the schema in that review are not authorized changes.

### Lecturer clarification or approval-scope questions

| Prior issue / location | What remains open | Compatibility boundary |
|---|---|---|
| Version and approval evidence; Part B | Which exact schema revision was approved, and does the approval include all definitions or also surrounding prose? Is publication permitted? | Do not infer a version, publish the source or reopen whether class agreement exists. |
| 1; Section 4, configuration and seed | Must the entire configuration be exposed to the allocator? What does the seed determine, and what future information must remain hidden? | Preserve the required seed in the approved configuration. Do not remove or rename it; clarify visibility while preserving online causality. A restricted allocator view is only a possible later design, not an approved replacement wire message. |
| 2; Section 9, full-elevator retry; Section 10 | Is a new request ID after a failed pickup an approved rule? How are the original passenger, clock, cohort and fixed assignment preserved? | No automatic reassignment or score reset is approved. Internal attempt linkage is only a possible technique after the recovery rule is clarified; do not add a parent ID to the schema. |
| 3; Section 12, three rows per request | How must incomplete, infeasible and deferred requests be reported under the approved output definitions? | Preserve A-03. Do not add status fields or event values to a closed row schema. A separate report requires agreement on its role and compatibility. |
| 4-5; Section 12, event timestamps; Section 7, doors and boarding | Does ASSIGN store request creation or actual decision time? What precisely do PICKUP and DROPOFF measure? Is fully open the agreed A-04 threshold? | Retain original request clocks and distinguish measured completion from physical exit. Approval of event names alone does not approve zero latency or early capacity release. |
| 6; Sections 8 and 10, queues and response | Who owns route order and how do simulator and allocator agree on it when the response identifies only an elevator? | Resolve responsibilities in later approved design; do not add queue commands to Response. |
| 8; Section 12, output rows; official Task 10 | How does the approved output represent every actual stop, including one without passenger events? | An event enum in the approved schema remains binding. The earlier suggestion to add STOP or stop_id is not a permitted local schema edit. Seek an agreed compatible representation or authorized revision if needed. |
| 9; Section 11, equal-time ID sorting | Is sorting by request ID approved, and how does it relate to stable input-order exposure under A-05? | Preserve A-05; do not silently reorder an existing input list. If an approved rule conflicts, surface it for resolution. |
| 10 and 12; Sections 4 and 7, randomness and parameters | Which cross-simulator randomness protocol, demand settings, weight source and physical semantics are shared requirements rather than local choices? | Identify which choices affect interoperability. Keep extra internal settings outside closed contract objects; no alternative configuration format or parameter values are selected here. |

### Details that can be handled without changing the approved schema

These are implementation or later design concerns, not completed work or approval of a specific solution:

- Validate types and required fields against the confirmed schema, then apply agreed domain checks for IDs, floor eligibility, ranges, capacity and event chronology. Schema-valid does not mean physically feasible. Do not label an additional local restriction a schema rule; extra restrictions on otherwise valid class inputs require agreement.
- Keep actual decision, boarding and exit times and the original cohort in internal state where needed. Internal records do not authorize extra serialized fields or an unapproved output side channel.
- Preserve distinct request occurrences. Handle retransmission correlation, ordered state processing and stale updates using agreed message semantics and transport capabilities; no new sequence field is adopted here.
- Treat absent optional load/person observations as unknown rather than zero. Do not infer that an empty stop queue proves operational availability. Exact update policy, routes and missing-data handling remain for later design/clarification.
- Document parsing and the mapping between Task 2 concepts and approved field names. Parse typed CSV rows only if that serialization is confirmed; JSON Schema does not validate raw CSV text.
- Track a schema digest/version in project evidence without injecting version keys into closed schema objects. Select PRNG and sampling details locally only if no class-wide requirement applies; cross-simulator equivalence needs a shared convention.

### Concerns superseded by the approval

- The earlier statement that no class-level JSON agreement had been reached is obsolete. Approval is now recorded; exact-version confirmation remains necessary.
- Selecting a competing schema, renaming required fields or treating structural choices in the confirmed approved schema as optional local proposals is no longer appropriate.
- Missing relational checks in JSON Schema are not, by themselves, grounds to reject the approved schema. Agreed semantic validation can supplement it without modifying it.
- The presence of a seed, request IDs and row definitions is not itself a defect. Their visibility, lifecycle and temporal meaning still need the clarifications above.
- The prose typo about the number of added CSV columns is not a schema compatibility blocker. It remains an editorial note only; the local original is preserved unchanged.

The prior review's successful structural validation does not authenticate the approved version, establish semantic completeness or approve its surrounding narrative. No new simulator tests are claimed by this reclassification.

## Constraints on future tasks, not execution of them

| Task | Constraint to carry forward after task-specific approval |
|---|---|
| 3 - HLD | Treat the confirmed schema as an external boundary for PC and ESP32 responsibilities. Resolve information visibility, state ownership and queue authority without inventing an incompatible public API. No components or interfaces are designed here. |
| 4 - LLD | Map internal concepts to the confirmed types, fields and enums; preserve closed-object constraints. Specify agreed semantic validation and lifecycle behavior without changing A-01 through A-05. |
| 6 - JSON | Record class agreement as reached. Confirm and identify the exact artifact, document applicable parameters and unresolved semantics, and validate project configurations. Task 6 is not completed merely by receiving approval news. |
| 7 - Requests and generator | Preserve approved request identity and field structure, causal exposure and stable equal-time input order. Resolve seed visibility and generator parameters without adding incompatible keys. |
| 10 - Output | Preserve approved row structures/enums and satisfy the PDF's allocation and every-stop requirements. Clarify event clocks, completeness reporting and CSV rules before implementation. |
| 11 - ESP integration | Carry the confirmed data contract over the later selected BLE or WiFi transport. Resolve framing, correlation, ordering and latency separately; the schema does not choose a transport or authorize extra payload fields. |

## Current gate

The owner authorized this documentation-only update on 2026-11-29. Do not stage, commit, push, publish the reference, install dependencies, implement code or begin HLD. Confirm the exact approved artifact and obtain task-specific approval before further work. No open question above is silently resolved by this record.
