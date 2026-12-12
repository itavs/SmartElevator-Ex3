# Requirements and implementation traceability

The private assignment sets the online call-to-destination objective on page 1 and orders the twelve deliverables on page 2. The final class contract adds concrete data and event conventions. This review uses the published assignment and subsequent diagnostic enhancement at `f0c270d` as its baseline. The Task 10 qualification and the file-input gap below matter when demonstrating interoperability.

## Official deliverables

Against the PDF itself, Tasks 1–9, 11 and 12 are supported in full within the documented operating assumptions. Task 10 is partial against the unrestricted every-stop requirement. Its narrower, formally approved project deliverable is complete. No numbered task is wholly unsupported. The class-contract input limitation below applies independently to the Task 7/8 handoff.

| Task | Requirement in brief | Delivered artifact and verification |
|---:|---|---|
| 1 | Establish a project repository | The public repository contains source, build definitions and history. The [roadmap](ROADMAP.md) identifies the initial commit and ordered milestones. |
| 2 | Define online destination allocation | The [problem definition](OPTIMIZATION_PROBLEM.md) measures each original call to destination arrival with doors open. [Evaluation](../src/pc_simulation/evidence.cpp) withholds the complete-cohort total when a passenger remains unfinished. |
| 3 | Design the PC and embedded system | The [HLD](HLD.md) assigns time, physical service and scheduling to the PC. The portable engine chooses the elevator. The physical [closure record](TASK11E_CLOSURE.md) verifies this separation on an ESP32-S3. |
| 4 | Specify classes, operations and parameters | The [LLD](LLD.md) defines responsibilities, ownership and conceptual public contracts. The table below identifies the corresponding implementation entry points. |
| 5 | Design an allocation method | [Queue-aware ETD](ALLOCATION_METHOD.md) ranks eligible cars using the approved capacity-risk preference. [Allocation tests](../tests/allocation_tests.cpp) cover scoring, eligibility, ties, retained decisions and rejection. |
| 6 | Agree on simulation parameters in JSON | The [parameter inventory](SIMULATION_PARAMETERS.md), [public example](../examples/simulation-config.example.json) and [configuration tests](../tests/config_tests.cpp) cover the final contract and project admission limits. Original course sources remain private. |
| 7 | Generate timed origin/destination requests from the configuration | The [generator](../src/pc_simulation/generator.cpp) accepts the configuration and explicit demand settings. It produces a canonical request list and a CSV representation. [Generator tests](../tests/generator_tests.cpp) exercise repeatability and ordering. |
| 8 | Simulate a building and show allocation in a GUI | The CLI and Qt GUI exercise actual movement, doors, capacity and passenger service. The [GUI guide](GUI_USER_GUIDE.md) and [simulation tests](../tests/simulation_run_tests.cpp) cover completed and incomplete outcomes. See the class-contract input qualification below. |
| 9 | Define a testing strategy | The [test strategy](TEST_STRATEGY.md) describes oracles, fault cases and evidence boundaries. The [Task 9 inventory](TEST_EXECUTION_REPORT.md) records its historical suite. |
| 10 | Report allocations and identify elevators at stops | The [exporter](../src/pc_adapters/output_csv.cpp) verifies recorded service before publication. Complete, representable runs produce the class CSV. Other outcomes can be rejected even when simulation itself ran correctly. [Eligibility and limitations](OUTPUT_CSV.md) |
| 11 | Run allocation on an ESP and exchange requests with the PC wirelessly | The PC sends actual requests and observations over Wi-Fi/TCP. The [physical results](TASK11E_CLOSURE.md) cover multi-passenger service, decision replay, communication loss and resource measurements. The [GUI demonstration](TASK11_IMPLEMENTATION_PLAN.md#physical-validation) is separate evidence. |
| 12 | Give a short account of results | The [results and conclusion](RESULTS_AND_CONCLUSION.md) compare completed runs on the same original cohort and identify measurement limits. |

## Design roles and implemented boundaries

These entries also map implementation modules back to the design and numbered tasks. The approved LLD describes roles and conceptual methods. The compiled interfaces split or combine some of those roles.

| Design responsibility | Actual source and ownership | Tasks |
|---|---|---|
| Configuration and demand generation | [Configuration decoder](../src/pc_adapters/config.cpp) constructs typed domain values. The generator is a set of [functions](../include/smartelevator/generator.hpp). [ScenarioSource](../include/smartelevator/scenario_source.hpp) owns the original timed cohort on the PC. | 2, 6, 7, 8 |
| Choose a car, maintain predictions | [AllocationEngine](../src/allocation_core/engine.cpp) consumes the configuration, a released request and reported observations. It uses no Qt or ESP-IDF and cannot access the full demand list. | 3, 4, 5, 11 |
| Separate the allocation call from its deployment | [AllocationEndpoint](../include/smartelevator/allocation_endpoint.hpp) exposes configuration, observation, submission and polling. Its local implementation wraps the core. The [PC remote endpoint](../src/pc_adapters/remote_allocation.cpp) runs I/O on a worker. The [ESP host](../esp32/main/communication_host.cpp) uses the same [allocator session](../src/transport/session.cpp), acknowledges configuration readiness and enforces the all-car observation barrier. | 3, 4, 8, 11 |
| Coordinate, schedule and execute | [RunSession and RunCoordinator](../src/pc_simulation/run_coordinator.cpp) coordinate release, retries and evidence. [ServiceScheduler and SimulationEngine](../include/smartelevator/simulation_engine.hpp) separate append-only executable stop planning from physical execution. The engine owns the clock and car state. | 3, 4, 8 |
| Correlate attempts, evaluate and export | [TripRegistry, EventJournal and Evaluator](../include/smartelevator/evidence.hpp) preserve the original passenger and clock across attempts. The exporter projects supported service from completed run evidence. | 2, 4, 8, 10 |
| Present a running simulation | The [simulation worker](../src/pc_gui/simulation_worker.cpp) drives incremental execution. The [Qt window](../src/pc_gui/main_window.cpp) reads owned snapshots. In remote mode the PC uses an actual reply and measured elapsed time according to the [remote timing convention](REMOTE_EXECUTION.md). | 3, 4, 8, 11 |

The post-assignment [live trace](ESP32_LIVE_TRACE.md) adds device-side observation of the existing computation and a best-effort UDP evidence channel. The PC correlates those records with actual TCP responses and outputs a local diagnostic report. Physical execution, allocation authority and the class JSON/CSV formats still have the owners listed above.

## Compatibility and evidence limits

- **Request file input.** Class contract §11 describes `requests.csv` as input to the simulator. At the reviewed baseline the demonstration entry points generate the list in memory and the generator can export it. They cannot read a separately prepared request CSV. This limits exchanging an existing cohort with another class implementation.
- **Output coverage.** The PDF calls for stop coverage. Class contract §12 has three success-event types and describes three rows per request. A failed pickup at a real stop or an unfinished request can lack the events needed for those rows. The owner approved explicit export rejection for such runs. General representation remains unresolved under C-02/C-03.
- **Comparability.** The private contract specifies seeded randomness. Exact cross-project runs also depend on a common generator, draw ordering, event semantics and numeric conventions. The project demonstrates paired local runs and matching decisions from replaying identical observations. Independently timed wireless runs can deliver different observation histories.
- **Scope of measurements.** The assignment firmware and trace-capable firmware have separate hardware records. Captured wireless round trips include network and host time. Timed calls on the trace build include instrumentation and any preemption. Neither establishes uninstrumented allocator CPU time or worst-case stack demand.
