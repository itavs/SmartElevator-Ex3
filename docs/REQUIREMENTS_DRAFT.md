# Requirements Inventory - Official Source Reviewed

## Status and purpose

**Current scope:** The twelve assignment deliverables are published. The [requirements crosswalk](REQUIREMENTS_TRACEABILITY.md) links O-01 through O-12 to their implementations and evidence. O-13 is the original-call-to-destination objective. The subsequent PC request importer supports class file exchange. The Task 10 output qualification remains in effect.

This inventory distinguishes the official handout, final class contract and project decisions. The [problem definition](OPTIMIZATION_PROBLEM.md) preserves A-01 through A-05 and the exceptional full-elevator retry convention.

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

The owner reported lecturer approval on 2026-11-29. The owner confirmed the supplied local references/CONTRACT.md as the final, authoritative class contract, including its schema and explicit JSON/CSV behavior. No further version confirmation is required; example values are not universal defaults. The published [parameter inventory](SIMULATION_PARAMETERS.md) records O-06 and the class agreement. The PDF governs the objective, deliverables and task order.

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

Approved workflow choices include English artifacts, Hebrew owner communication, sequential task approval and public repository visibility.

The project implements queue-aware ETD, nearest-source comparison, a CLI and a Qt GUI. The PC owns simulation and scheduling. Wi-Fi/TCP connects the shared allocation core on ESP32-S3. See the [design and implementation mapping](REQUIREMENTS_TRACEABILITY.md).

## Open questions requiring clarification or later approved work

- Contract/version/scope are settled; source-publication permission remains unconfirmed.
- The [physical policy register](TASK8_IMPLEMENTATION_PLAN.md) defines implemented event ordering, occupancy and retries. Scenarios supply their own values.
- A-03 approves the unweighted fixed-cohort objective and explicit reporting of incomplete requests in `OPTIMIZATION_PROBLEM.md`. The remote transport has bounded deadlines. Incomplete cohorts receive a partial subtotal and no complete objective.
- C-02/C-03 remain limitations for failed or incomplete service under the approved [restricted export policy](OUTPUT_CSV.md).
- Deployment beyond the verified ESP32-S3, named Wi-Fi network profile and tested SDK requires separate verification.
- See the [input compatibility review](REQUIREMENTS_TRACEABILITY.md#compatibility-and-evidence-limits) for request-list interoperability.
- What are the deadline, grading rubric, submission channel and demonstration format? Repository visibility has been approved as public.

The PDF specifies no mandated implementation language, numerical defaults, particular testing framework or coverage threshold. Its Q&A points to supplementary class resources. Resolve these questions only within the relevant approved task; do not invent answers.
