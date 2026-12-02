# Requirements Inventory - Official Source Reviewed

## Status and purpose

**Current execution status:** Tasks 1-8 are complete, reviewed and published at `1cce4d8fd76af8d2370a8badff806adb9c14e8bc`. Task 9 strategy/inventory/evidence is locally complete pending review/publication; see [TEST_STRATEGY.md](TEST_STRATEGY.md). The earlier execution-status/proposal paragraphs below are a historical Task 3 source-alignment snapshot, not current permissions or a reversal of later approvals. O-01 through O-13 remain the source identifiers; Tasks 10-12 have not started. C-02/C-03 remain unresolved.

This remains a source-alignment inventory, not an approved SRS. Tasks 1/2 are complete within scope; Task 3 has architectural completion approval in HLD.md. A-01 through A-05 and the objective are unchanged, supplemented by approved exceptional retry. Final alignment/closure updates are local and uncommitted; Tasks 4-12 remain pending. No class/interface, parameter or implementation design is performed here.

Primary source: `I2SE_Exe3.docx.pdf`, supplied and reviewed on 2026-11-25; private source handling is described in `references/README.md`. Original English task summaries in official sequence are in `docs/ROADMAP.md`. No course source is reproduced here.

## Official requirements

| ID | Requirement inventory | Source |
|---|---|---|
| O-01 | Construct a repository. | Page 2, Task 1 |
| O-02 | Define the elevator-allocation optimization problem for a destination-floor request. | Page 2, Task 2 |
| O-03 | Define major software components for simulation and deployment on ESP32. | Page 2, Task 3 |
| O-04 | Define detailed abstractions, main classes, public methods and parameters. | Page 2, Task 4 |
| O-05 | Design the allocation method. | Page 2, Task 5 |
| O-06 | Define all simulation parameters in JSON, agreed upon through the class. | Page 2, Task 6 |
| O-07 | Define time-based requests using time, src and target, and an auto-generator taking the simulation JSON as input. | Page 2, Task 7 |
| O-08 | Implement a complete building/elevator simulation with time-based requests; test the allocation objective and provide an allocation GUI whose design is open. | Page 2, Task 8 |
| O-09 | Define a testing strategy. | Page 2, Task 9 |
| O-10 | Produce request-format output with allocation information and a line for each stop including elevator ID. | Page 2, Task 10 |
| O-11 | Implement allocation on an ESP microcontroller connected to the PC simulator by BLE or WiFi; the PC sends a source-destination request to the ESP. | Page 2, Task 11; ESP32 named in Task 3 |
| O-12 | Write a short description of the results to conclude the assignment. | Page 2, Task 12 |
| O-13 | Allocate online and minimize overall waiting time, defined from calling an elevator to reaching the destination. | Page 1, Problem statement |

Page 1 describes destination dispatch, sensors/monitoring and AI/traffic algorithms. The description is relevant context; the available text does not explicitly require every listed sensor or a machine-learning implementation.

## Approved class-level JSON contract

The owner reported lecturer approval on 2026-11-29. The owner confirmed the supplied local references/CONTRACT.md as the final, authoritative class contract, including its schema and explicit JSON/CSV behavior. No further version confirmation is required; example values are not universal defaults. O-06 class agreement is reached; Task 6 execution remains pending. The PDF governs the objective, deliverables and task order.

The final local source remains unchanged and ignored. All definitions and explicit behavior are binding; full seed configuration must be delivered without reconstructing future requests. Approved project recovery conventions distinguish one logical passenger trip from its Request attempts. A full-elevator failed pickup creates a new request_id; each valid allocation remains final for its own attempt. Internal PC links preserve the original passenger, call time and fixed evaluation cohort across retries. Failed attempts neither add passengers nor reset measurement. C-02 and C-03 in docs/HLD.md and docs/CONTRACT_STATUS.md remain unresolved Task 10 output-compatibility dependencies: every-stop coverage and truthful failed-attempt/incomplete-trip reporting. Tasks 4/8 must preserve complete internal evidence; internal logs alone do not fulfill Task 10. No added external fields, STOP event, columns or alternative output file are approved. See [CONTRACT_STATUS.md](CONTRACT_STATUS.md). No complete source/schema is copied here.

## Lecturer recommendations and transcript interpretations

The previous R-01 through R-11 inventory was provisional. Its useful content is retained below with corrected evidence status; O-IDs above are the current official traceability identifiers.

| Previous ID | Retained understanding | Current evidence classification |
|---|---|---|
| R-01 | A configurable building and elevator fleet. | Official building/fleet simulation; configurability details from lectures and Task 6 parameter work. |
| R-02 | Requests contain creation time, origin and destination. | Official Task 7: time, src, target. |
| R-03 | Online decisions use currently available information rather than future requests. | Official online objective; information boundary is defined in completed Task 2; exact telemetry remains open. |
| R-04 | Model boarding, alighting, travel and door behavior. | Final contract fixes its explicit motion, door and boarding model; unprovided details and scenario values remain later work. |
| R-05 | Generate realistic traffic patterns and variable demand. | Generator officially required; traffic-pattern details are lecture recommendations. |
| R-06 | Aggregate request-to-destination time. | Official objective; the unweighted fixed-cohort sum is approved project convention A-03; exceptional edge-case handling remains open. |
| R-07 | Separate simulator and allocation policy through an interface. | Lecturer emphasis, now approved HLD separation under H-01/H-02/H-03; detailed class contracts remain Task 4. |
| R-08 | Produce HLD and LLD. | Official Tasks 3 and 4, separately and in that order. |
| R-09 | Compare a baseline with alternative policies. | Lecturer recommendation; a second policy is not explicitly required by the official ToDo. |
| R-10 | Use 2D visualization and optional speed controls. | GUI officially required; 2D and speed controls remain recommendations. |
| R-11 | Consider portability early; defer physical hardware work. | Official ESP32 consideration in Task 3 and mandatory ESP implementation in Task 11. |

Lecture-derived scope guidance: evaluate one building at a time; do not optimize elevator procurement or coordinate buildings; avoid starting with hardware or complex 3D. These are not additional verbatim handout requirements.

## Project decisions and proposals

Approved workflow choices include English artifacts, Hebrew communication, independent scope, sequential approval and public visibility. Tasks 1/2 were published; Task 3 boundaries and trip/attempt conventions are approved, with closure/alignment updates local. Preserve A-01 through A-05 and the fixed-passenger objective. Only genuinely unspecified A-06 details remain open. Current authorization is documentation consistency alignment only: no staging, commit, push, implementation, dependencies or Task 4.

Baseline choice, optional policies, CLI and detailed class/process structures remain proposals. Major HLD logical components are approved. Seed delivery and online restrictions are settled; generator, PRNG and sampling mechanics remain later work. See DECISIONS.md and CONTRACT_STATUS.md.

## Open questions requiring clarification or later approved work

- Contract/version/scope are settled; source-publication permission remains unconfirmed.
- Which scenario values and unspecified operational/event-ordering details are needed within the fixed capacity, floor, motion, door and boarding model? Other recovery remains open beyond approved full-elevator retry.
- A-03 approves the unweighted fixed-cohort objective and explicit reporting of incomplete requests in `OPTIMIZATION_PROBLEM.md`. Numerical penalties, timeouts and exceptional handling remain open.
- Resolve C-02/C-03 for Task 10 every-stop and truthful failed-attempt/incomplete reporting under the fixed format; internal records alone are insufficient.
- Which ESP32 board/toolchain and BLE or WiFi transport should be selected? Existing JSON roles are fixed; cadence, ordering, framing and latency remain later details.
- Are additional manual-input modes required beyond the request list and auto-generator?
- What are the deadline, grading rubric, submission channel and demonstration format? Repository visibility has been approved as public.

The PDF specifies no mandated implementation language, numerical defaults, particular testing framework or coverage threshold. Its Guidelines heading is empty. Resolve these questions only within the relevant approved task; do not invent answers.
