# Assignment 3 - Official Work Order (12 Tasks)

## Authority and current authorization

Source: `I2SE_Exe3.docx.pdf`, page 2, ToDo; supplied and reviewed on 2026-11-25. The source is kept privately outside the published repository. `references/I2SE_Exe3.docx.pdf` is a portable local lookup convention, not a claim that the file is currently present there; no source file has been copied or moved. Page 1 defines the online allocation objective and system context.

This roadmap supersedes the former eight-stage lecture-summary plan. Tasks below are original English paraphrases preserving the official numbering, sequence and meaning. They are not quotations or a substitute for the private handout. Stage N means official Task N; source review is preparatory work, not an additional assignment task.

**Current milestone:** All twelve task deliverables are complete within their documented scopes. Read the [final results](RESULTS_AND_CONCLUSION.md) and the [task-to-evidence index](../README.md#assignment-deliverables).

**Workflow:** follow Tasks 1-12 in numerical order, with owner approval before starting each task. Work top-down through problem definition, HLD, LLD and allocation design before implementation. The official order places the testing-strategy deliverable at Task 9; routine verification of an approved earlier task does not advance or complete Task 9.

**Status:** Task 12 was published in `5d878c2`. The later [ESP32 trace enhancement](ESP32_LIVE_TRACE.md) is outside the twelve assignment tasks. See the [requirements crosswalk](REQUIREMENTS_TRACEABILITY.md) for current evidence and class-contract qualifications.

## Reading the task entries

- **Official requirement (paraphrased):** an original summary of the numbered source item, without added requirements.
- **Deliverables:** our planning interpretation of the output needed to address the instruction.
- **Completion criteria:** proposed project review gates, not an official grading rubric. These remain subject to owner review and clarification.
- File names, languages, frameworks, numeric defaults and acceptance thresholds are not prescribed unless the source explicitly says so.

## Task 1 - Construct a repo

**Official requirement, paraphrased (page 2, item 1):**

Establish a repository dedicated to this assignment.

**Deliverables:** An independent local Git repository for this project, preserving the existing directory structure and documentation.

**Completion criteria (proposed project gate):** After separate authorization: the repository root resolves to this directory; existing files remain intact; repository status is inspected and reported. No commit, remote or publication is required by this local completion gate.

**Status:** Completed - public repository `https://github.com/itavs/SmartElevator-Ex3`, initial commit `786d9b5c2f4c06e476a81fd6f11b6ff93a2fed98`, local/remote `main` verified equal and working tree clean at the Task 1 handoff. Private course sources remain excluded.

## Task 2 - Define the optimization problem

**Official requirement, paraphrased (page 2, item 2):**

Formulate the optimization problem for choosing an elevator when a passenger supplies a destination-floor request.

**Deliverables:** A reviewed problem-definition document describing the allocation input/output, online information boundary, objective, scope, assumptions and unresolved constraints.

**Completion criteria (proposed project gate):** The owner can review the problem, intended metric and assumptions without implementation. Unspecified rules are identified rather than invented.

**Status:** Completed - docs/OPTIMIZATION_PROBLEM.md defines the objective, online boundary and A-01 through A-05. Its documentation and formatting correction were published. Task 3 subsequently approved exceptional-retry conventions preserving original passenger clocks/cohort; unspecified details remain open.

## Task 3 - High-level design

**Official requirement, paraphrased (page 2, item 3):**

Identify the major software components at HLD level, accounting for both simulation of the chosen approach and its execution on an ESP32 microcontroller.

**Deliverables:** An HLD document describing the major components and their responsibilities, covering both PC simulation and ESP32 allocation deployment.

**Completion criteria (proposed project gate):** The owner has reviewed the component boundaries and PC/ESP32 responsibilities; unresolved transport details remain explicit. No class-level design is required here.

**Status:** Architecturally completed and published at `6940f54a9a0ea0ed9bc40db0ad46edba21a2c601`; see [HLD.md](HLD.md). H-01 through H-04, Architecture A and trip/attempt conventions remain approved. C-02/C-03 remain unresolved Task 10 dependencies.

## Task 4 - Low-level design

**Official requirement, paraphrased (page 2, item 4):**

Develop the LLD abstraction and identify the principal classes, including their public operations and associated parameters.

**Deliverables:** An LLD document describing the main classes, public methods and parameters, consistent with the reviewed HLD.

**Completion criteria (proposed project gate):** The main class contracts are reviewable and traceable to the HLD; unresolved signatures or semantics are marked. No implementation is required.

**Status:** Design/documentation completed with owner approval and published at `e5a6999af6531abb38ebc488ac6ffb8240f2d101`; see [LLD.md](LLD.md). The [design-to-source crosswalk](REQUIREMENTS_TRACEABILITY.md#design-roles-and-implemented-boundaries) identifies the realized interfaces.

## Task 5 - Design the allocation method

**Official requirement, paraphrased (page 2, item 5):**

Specify the approach that will make elevator-allocation decisions.

**Deliverables:** A documented allocation method with decision rules, required state and illustrative decision traces.

**Completion criteria (proposed project gate):** The owner can follow an allocation decision from a request and current state; tradeoffs and assumptions are explicit. No optimality claim is made without evidence.

**Status:** Algorithmic design/documentation completed with owner approval and published at `78e0f7d6c93ba21b77e4024a97a4878e486508fc`; see [ALLOCATION_METHOD.md](ALLOCATION_METHOD.md). The later presentational repair was published at `054642144fd12eb39fd224cd0d5ce9a2c53d2d07`; algorithm rules are unchanged.

## Task 6 - Simulation parameters in JSON

**Official requirement, paraphrased (page 2, item 6):**

Enumerate the simulation settings in a JSON representation and coordinate agreement on those settings with the class.

**Deliverables:** A parameter list consistent with the final supplied contract, recording applicable parameters, authority evidence and genuinely unspecified operational details.

**Completion criteria (proposed project gate):** Document parameters and check configurations against the final supplied schema and explicit semantic/CSV rules. Class agreement and exact artifact identification are settled. No competing schema, incompatible fields or invented defaults.

**Status:** Specification completed under the owner's Task 6 authorization; see [SIMULATION_PARAMETERS.md](SIMULATION_PARAMETERS.md) and the [original JSON instance](../examples/simulation-config.example.json). Class agreement/final contract identification were already settled. Schema/semantic and documentation verification passed; published at `b582e4bfd5b9714b0cb5c505cac332bb19b2a925`. Task 7 subsequently received separate authorization.

## Task 7 - Time-based requests and auto-generator

**Official requirement, paraphrased (page 2, item 7):**

Describe requests as a chronological list containing time, src and target, and define an automatic request generator driven by the simulation JSON.

**Deliverables:** A time-based request-list definition using time, src and target, and an auto-generator that accepts the simulation JSON.

**Completion criteria (proposed project gate):** The generator accepts the agreed JSON and produces requests in the defined format. Checks against the agreed configuration and actual execution results are recorded.

**Status:** Completed and published within the authorized generator scope at `c15ee62ab6ce535aa7b122824f9afc0214632db8`; see [REQUEST_GENERATOR.md](REQUEST_GENERATOR.md). C++17 JSON input, explicit count/horizon settings, deterministic original Requests and canonical requests.csv are implemented. Compiled configuration/generator and separate-process CLI verification passed. Task 8A subsequently received separate authorization.

## Task 8 - Complete simulation and allocation GUI

**Official requirement, paraphrased (page 2, item 8):**

Build the full building-and-elevator simulation using timestamped passenger requests. Use it to evaluate the allocation approach against total call-to-destination time, and provide a graphical allocation interface with a freely chosen visual design.

**Deliverables:** A complete building/elevator simulation accepting time-based requests, evaluating the allocation method against total request-to-destination time, with an allocation GUI.

**Completion criteria (proposed project gate):** A documented scenario runs through the simulation and GUI; allocation behavior and total request-to-destination measurements are demonstrated. Any limitations are reported. This evidence does not mark Task 9 complete.

**Status:** COMPLETE, independently reviewed and published at `1cce4d8fd76af8d2370a8badff806adb9c14e8bc`. Milestone 8C supplies live Qt 6 Widgets/QGraphicsView, worker-owned incremental sessions, bounded immutable presentation, playback controls and fair ETD/baseline comparison, including the reviewed trace-portability correction. Headless/GUI suites have 15/16 entries; actual Windows GUI evidence and same-build full-trace equality support completion. See [TASK8_IMPLEMENTATION_PLAN.md](TASK8_IMPLEMENTATION_PLAN.md) and [GUI_USER_GUIDE.md](GUI_USER_GUIDE.md) for evidence/limits. Internal milestones do not change official task numbering. Approved policies remain intact; C-02/C-03 remain unresolved Task 10 dependencies. Task 9 subsequently received separate authorization.

## Task 9 - Testing strategy

**Official requirement, paraphrased (page 2, item 9):**

Document how the system will be tested.

**Deliverables:** A documented testing strategy describing what will be checked, how it will be checked and how evidence will be recorded.

**Completion criteria (proposed project gate):** The owner has reviewed coverage, test inputs, expected outcomes and the evidence/reporting approach. The PDF specifies no particular framework or coverage threshold.

**Status:** Complete, independently reviewed and published at `91448fce378ce8178659790733b80d1475161f80` for strategy, actual test inventory, traceability and evidence. The original session is historical; Task 10 follow-up evidence is separate. See [TEST_STRATEGY.md](TEST_STRATEGY.md) and [TEST_EXECUTION_REPORT.md](TEST_EXECUTION_REPORT.md). Fresh host builds passed 15/15 headless and 16/16 GUI-enabled entries. No numerical code-coverage percentage is claimed. C-02/C-03 were BLOCKED at Task 9 closure; the later owner-approved eligibility/rejection policy is in [OUTPUT_CSV.md](OUTPUT_CSV.md). Hardware and final results were verified in Tasks 11 and 12.

## Task 10 - Simulator output format

**Official requirement, paraphrased (page 2, item 10):**

Extend the request-list output structure with allocation information, and emit a separate entry for every elevator stop that identifies the elevator.

**Deliverables:** Simulator output using the request-list format with allocation information, plus a line for every stop including the elevator ID.

**Completion criteria (proposed project gate):** Check allocation information and every actual stop with elevator ID. Apply the owner-approved restricted export gate: certify full truthful every-stop/three-row coverage for eligible successful runs; reject nonrepresentable failures/incomplete service explicitly. This handles C-02/C-03 within project scope without claiming general failure representation; internal evidence alone is insufficient. No extra events, columns or alternative output file.

**Status:** Complete within the approved project interpretation, independently reviewed and published at `5812a67d498007a28f66a7efa9f79fb632875717`. See [OUTPUT_CSV.md](OUTPUT_CSV.md) and [TASK10_VERIFICATION.md](TASK10_VERIFICATION.md). Unsupported outcomes are explicitly rejected, not represented as success.

## Task 11 - ESP32 implementation and BLE/WiFi integration

**Official requirement, paraphrased (page 2, item 11):**

Run the allocation approach on an ESP device and link it wirelessly to the PC simulation using either BLE or WiFi. The PC must transmit an origin-and-destination request to that device.

**Deliverables:** The allocation method running on an ESP microcontroller (ESP32 is specified in Task 3), connected to the PC simulator using BLE or WiFi.

**Completion criteria (proposed project gate):** An end-to-end run demonstrates the allocation method executing on the ESP and a source-destination request sent by the PC over the selected wireless link; observed communication and allocation behavior are recorded.

**Status:** COMPLETE within the official assignment scope, approved by the owner on 2026-12-11. The physical ESP32-S3 served multiple passengers in the full simulator. The [closure review](TASK11E_CLOSURE.md) records decision conformance, history admission, peer loss and wireless measurements.

## Task 12 - Results and conclusion

**Official requirement, paraphrased (page 2, item 12):**

Finish the assignment with a brief written account of the results.

**Deliverables:** A short written description of results, including the observed outcomes and relevant limitations.

**Completion criteria (proposed project gate):** The written summary reports actual results and limitations and checks the deliverables against Tasks 1-11. Unknown submission rules are flagged, not asserted.

**Status:** COMPLETE and published. The [short results report](RESULTS_AND_CONCLUSION.md) records a reproduced paired comparison, verified ESP32 results, regression counts and engineering limits. The [twelve-task index](../README.md#assignment-deliverables) was checked against page 2 of the private assignment.

## Mapping from the superseded lecture-summary roadmap

This table preserves useful context without retaining the former execution order.

| Former stage | Official tasks | Change required by the handout |
|---|---|---|
| 0 - Source/setup | Preparatory review | Source has now been reviewed; it is not an official numbered task. |
| 1 - Repository, scope and specification | 1, then 2 | Repository work is separate from problem definition. |
| 2 - Formal problem | 2 | Retain problem-model questions for Task 2; do not execute them during Task 1. |
| 3 - HLD and LLD | 3, then 4 | Separate the two design deliverables; include ESP32 deployment in HLD. |
| 4 - Minimal simulation | 8 | Do not begin simulation ahead of official Tasks 5-7. |
| 5 - Baseline and checks | 5, 8, 9 | Separate allocation design, implementation and testing strategy. A baseline is a lecture recommendation. |
| 6 - Scenarios, logs and evaluation | 6, 7, 8, 10 | Define JSON and requests before the simulation; explicitly address output records. |
| 7 - Alternative strategy | Optional recommendation | The official ToDo does not explicitly require a second strategy. |
| 8 - Visualization and handoff | 8, 11, 12 | GUI and ESP implementation are required; hardware is not merely a possible extension. |

## Requirement boundaries and open questions

- JSON configuration and class agreement are explicit in Task 6. The supplied references/CONTRACT.md is final and binding, including explicit surrounding behavior. Example values are not universal defaults; the Task 6 specification is recorded in [SIMULATION_PARAMETERS.md](SIMULATION_PARAMETERS.md). Task 6 was subsequently published at `b582e4bfd5b9714b0cb5c505cac332bb19b2a925`.
- Time-based requests and their JSON-driven auto-generator are explicit in Task 7.
- An allocation GUI is required in Task 8; its design is open. A 2D view and speed controls are lecture recommendations, not mandated designs.
- Task 3 names ESP32. Task 11 requires an ESP allocation implementation and BLE or WiFi communication. The project demonstrated its Wi-Fi/TCP implementation on ESP32-S3 hardware.
- Page 1 defines call-to-destination time. Task 2 defines the approved A-03 fixed-cohort sum. Approved trip/attempt links preserve original passenger clocks through retries; other scoped exceptions and unspecified parameters remain open.
- The page-1 discussion of sensors and AI provides context; it does not establish an explicit obligation to implement all sensors or machine learning.
- Language, deadline, grading rubric, submission format and demonstration format are not specified. The Q&A points to supplementary class resources. It gives no submission channel or packaging instructions.

## Contract constraints on the delivered system

The [final class contract](CONTRACT_STATUS.md) governs configuration, requests, state and output. The [HLD](HLD.md) assigns physical simulation and stop scheduling to the PC. The allocator receives the full configuration and uses only released demand. The [remote execution guide](REMOTE_EXECUTION.md) documents timing and recovery. The [restricted CSV policy](OUTPUT_CSV.md) retains C-02/C-03 as limitations for runs whose events cannot be represented truthfully.

## End-of-task report

For each separately approved task, report the source instruction, files changed, decisions/proposals, checks actually run and their results, remaining questions and the next approval gate. Never claim an unexecuted test or later task is complete.
