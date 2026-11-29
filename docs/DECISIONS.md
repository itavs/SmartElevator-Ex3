# Decisions, Proposals and Open Questions

## Approved owner workflow decisions

- D-01: This is an independent Assignment 3 project, separate from all other projects.
- D-02: A dedicated agent uses this project's `AGENTS.md`.
- D-03: Code, comments, documents, filenames and commit messages are English; owner communication is Hebrew.
- D-04: Follow the official tasks in numerical order with approval before each task and major decisions.
- D-05: No external repository creation, commit, push or publication without explicit authorization.
- D-06 (2026-11-25): The owner approved updating existing planning documentation to match the official PDF. That approval covered documentation alignment; subsequent Task 1 permissions are recorded in D-08 and D-09.
- D-07: Preserve the existing project structure and useful documentation; keep the approach top-down.
- D-08 (2026-11-25): The owner approved local Git setup on `main`, then one initial commit and creation/publication of the public `itavs/SmartElevator-Ex3` repository. This historical authorization did not cover later tasks; Task 2 documentation was subsequently authorized in D-10.
- D-09 (2026-11-25): Reuse a consistent prior commit identity in local Git configuration only; remove personal absolute paths; preserve but ignore lecture notes; paraphrase the official task list and exclude private course sources from publication.

- D-10 (2026-11-25): The owner authorized Task 2 specification documentation and necessary consistency updates. At that time, staging, commit, push, HLD, LLD, allocation-strategy design, implementation and dependencies were not authorized. This historical approval did not approve model assumptions; A-01 through A-05 were subsequently approved in D-11.

- D-11 (2026-11-25): The owner approved A-01 through A-05 as initial project conventions and authorized minimal documentation consistency updates and closure validation. A-06, physical parameters, latency and exceptional failure/recovery behavior remain open. At that stage Task 2 still required final approval and staging was not authorized; the subsequent closure/staging authorization is recorded in D-12.

- D-12 (2026-11-25): The owner authorized final Task 2 closure subject to verification, recording Task 2 as completed and staging exactly its seven documentation files. Approved A-01 through A-05 and all remaining open questions are preserved. At that time, commit, push and Task 3 were not authorized. Final validation and staged-diff results were reported in the Task 2 closure handoff; subsequent authorizations are recorded below.

- D-14 (recorded 2026-11-29): The owner confirmed the supplied local references/CONTRACT.md as the final, authoritative class contract, including its schema and explicit JSON/CSV behavior. No further version confirmation is required; example values are not universal defaults. The owner approved Task 3 architectural completion, H-01/H-02/H-03 and the reviewed major logical boundaries. The earlier draft was published; final closure/alignment updates are local and uncommitted. Current authorization is documentation consistency alignment only: no staging, commit, push, implementation, dependencies or Task 4.
- D-15 (recorded 2026-11-29): Approved project recovery conventions distinguish one logical passenger trip from its Request attempts. A full-elevator failed pickup creates a new request_id; each valid allocation remains final for its own attempt. Internal PC links preserve the original passenger, call time and fixed evaluation cohort across retries. Failed attempts neither add passengers nor reset measurement. PC components must retain all stops, failed pickups, boarding, destination completion, physical exit and unfinished trips. Never fabricate success. C-02 and C-03 in docs/HLD.md and docs/CONTRACT_STATUS.md remain unresolved Task 10 output-compatibility dependencies: every-stop coverage and truthful failed-attempt/incomplete-trip reporting. Tasks 4/8 must preserve complete internal evidence; internal logs alone do not fulfill Task 10. No added external fields, STOP event, columns or alternative output file are approved.

## Lecturer-approved class contract

- C-01 (recorded 2026-11-29): Lecturer schema approval was reported by the owner; the exact supplied local contract is now owner-confirmed final and binding, including explicit JSON/CSV behavior. The lecturer original message date is not independently asserted.
- C-02: Keep final references/CONTRACT.md unchanged, ignored and unpublished without permission. Its schema/explicit behavior are binding; examples are not defaults. These C-01/C-02 authority entries are distinct from the HLD.md/CONTRACT_STATUS.md C-01/C-02/C-03 compatibility register.
- D-13 (2026-11-29, historical): Initial schema-approval documentation authorization did not start HLD or permit repository mutations. Subsequent approvals are recorded in D-14/D-15; see CONTRACT_STATUS.md.

## Approved initial modeling conventions

Approval source: explicit owner instruction on 2026-11-25. These are project decisions, not official PDF requirements. The same table appears in OPTIMIZATION_PROBLEM.md. A-01 through A-05 are preserved below as the initial approval record. D-15 supplements the initially unresolved recovery wording: full-elevator retry is now approved; other exceptions remain open. Ordinary service and the objective are not redefined.

| ID | Status | Convention and limits |
|---|---|---|
| A-01 | Approved project decision | Each ordinary request represents one passenger with different source and destination floors. The passenger stays in the same elevator; intermediate stops are allowed. Same-floor and invalid requests require explicit handling rules and must not be silently discarded. |
| A-02 | Approved project decision | Each ordinary serviceable request receives one elevator assignment, fixed during normal operation. Exceptional failure/recovery behavior remains unresolved. Zero communication, release or decision latency is not approved by A-02. |
| A-03 | Approved project decision | Use an unweighted sum over a fixed, policy-independent evaluation cohort. Continue service after the last request arrival. Report incomplete requests explicitly; never omit them to improve the score. |
| A-04 | Approved project decision | Measured completion occurs at the destination when doors are sufficiently open for alighting. Release physical capacity only when the passenger finishes exiting. Boarding-start details and physical durations remain open. |
| A-05 | Approved project decision | Expose identical-timestamp requests in stable input order. Earlier processed requests may be visible to later decisions; unreleased requests remain hidden. Exposure order does not determine service order. |
| A-06 | Open within final contract | Only genuinely unspecified physical/operational details, scenario values, event sequencing and telemetry cadence remain open. Explicit contract units, capacities, floor, motion, door and boarding definitions are binding. |

## Official constraints, not implementation decisions

- S-01: `I2SE_Exe3.docx.pdf` is authoritative. It was supplied and reviewed on 2026-11-25. `docs/ROADMAP.md` now follows its 12 tasks rather than the former eight-stage provisional sequence.
- S-02: Page 1 defines the online objective as total time from calling an elevator until reaching the destination.
- S-03: HLD and LLD are separate Tasks 3 and 4. ESP32 deployment must be considered in HLD.
- S-04: JSON simulation parameters and class agreement are official Task 6 requirements. P-02 is superseded. Class agreement and final local artifact/scope are settled; project Task 6 execution remains pending.
- S-05: The time-based request list and JSON-driven auto-generator are required by Task 7.
- S-06: An allocation GUI is required by Task 8; its visual design is open.
- S-07: Task 10 requires allocation/stop output records; Task 11 requires ESP allocation execution and BLE or WiFi communication with the PC simulator. Hardware is an eventual deliverable, not merely an extension.

## Lecturer recommendations / transcript interpretations

- L-01: Separate the simulator and allocator through a clear interface.
- L-02: Begin with an understandable baseline and evaluate alternatives on the same scenarios.
- L-03: Use realistic traffic patterns; simple 2D visualization and time-speed controls may help explain results.
- L-04: Keep the project focused on a single building instance and avoid beginning with hardware integration.

These are based on summarized auto-generated transcripts, not verified verbatim lecturer clarifications. They cannot replace the official task order.

## Unapproved technical proposals

- P-01: Historical repository-name proposal resolved by D-08: `SmartElevator-Ex3`, public under `itavs`. This is an owner decision, not an official visibility requirement.
- P-02: Historical JSON proposal superseded by S-04 and C-01; use the final class contract without incompatible changes.
- P-03: Full configuration including seed must reach generator and allocator before requests. Seed does not authorize reconstructing unreleased demand. Generator demand, PRNG and sampling details remain later work.
- P-04: Provide CLI support for diagnosis/evaluation alongside the required GUI; no interface stack or implementation sequence is selected.
- P-05: Use a simple baseline first and optionally compare additional policies; a second policy is not an explicit ToDo requirement.
- P-06: Approved HLD.md supersedes the historical sketch at architecture level. Class names and optional implementation proposals remain unapproved; detailed classes belong to Task 4.

## Open decisions and questions

- Q-01: Source was supplied and reviewed privately. `references/I2SE_Exe3.docx.pdf` is a portable lookup convention, not its current location. PDF publication is excluded; local lecture notes remain ignored.
- Q-02: Select implementation language, libraries, toolchain and board details at the appropriate approved tasks.
- Q-03: Task 1 local repository on `main` is constructed. Public publication is complete at `https://github.com/itavs/SmartElevator-Ex3`; local/remote `main` were verified at initial commit `786d9b5c2f4c06e476a81fd6f11b6ff93a2fed98`. Further repository actions require their own authorization.
- Q-04: Obtain deadline, grading, submission and demo expectations; the PDF does not provide them.
- Q-05: Preserve A-01 through A-05 and approved D-15 recovery. Unspecified A-06 details, runtime values, latency, invalid-input handling, cancellation and other recovery remain open. No concrete allocation/scheduling algorithm is chosen.
- Q-06: Final contract/version/scope are settled. Source-publication permission remains unconfirmed; Task 10 C-02/C-03 remain unresolved in CONTRACT_STATUS.md.
- Q-07: External JSON/CSV structures are fixed. Task 10 must resolve every-stop/incomplete reporting; Task 11 chooses BLE or WiFi and synchronization/framing within existing payloads.

## Execution status

Tasks 1 and 2 are complete within their documented scopes and were committed and published with separate approval. Task 3 has architectural completion approval: H-01 PC simulation authority, H-02 independent local/ESP32 allocation, H-03 Architecture A with PC-owned executable stop scheduling, and the major logical component boundaries. The reviewed HLD draft was published at dae008d; final-contract alignment, architectural closure and this consistency update remain local and uncommitted. Tasks 4-12 have not started and require separate approval. Approved project recovery conventions distinguish one logical passenger trip from its Request attempts. A full-elevator failed pickup creates a new request_id; each valid allocation remains final for its own attempt. Internal PC links preserve the original passenger, call time and fixed evaluation cohort across retries. Failed attempts neither add passengers nor reset measurement. C-02 and C-03 in docs/HLD.md and docs/CONTRACT_STATUS.md remain unresolved Task 10 output-compatibility dependencies: every-stop coverage and truthful failed-attempt/incomplete-trip reporting. Tasks 4/8 must preserve complete internal evidence; internal logs alone do not fulfill Task 10. No added external fields, STOP event, columns or alternative output file are approved. A-01 through A-05 and the Task 2 objective are unchanged. No implementation, LLD, allocation method or testing strategy exists. Current authorization is documentation consistency alignment only: no staging, commit, push, implementation, dependencies or Task 4.
