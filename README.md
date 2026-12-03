# SmartElevator-Ex3

**Current gate:** Task 11D live remote ETD integration, verification and local review commits only; no push, hardware deployment or Task 12. [REMOTE_EXECUTION.md](docs/REMOTE_EXECUTION.md) documents the endpoint, measured-delay convention, observation barriers and CLI/GUI usage. [TASK11_IMPLEMENTATION_PLAN.md](docs/TASK11_IMPLEMENTATION_PLAN.md) records actual host/firmware evidence. Existing local simulation and the [restricted CSV export policy](docs/OUTPUT_CSV.md) remain available.

Assignment 3 - Introduction to Software Engineering (OOP/OOD)

## Goal and official deliverables

Design an end-to-end online destination-based smart-elevator allocation system for a building with a set of elevators. The official objective is to minimize overall waiting time, explicitly defined as the time from calling an elevator to reaching the destination.

The official deliverables cover a repository, problem definition, HLD, LLD, allocation-method design, class-agreed simulation parameters in JSON, time-based requests and a JSON-driven auto-generator, a complete simulation with an allocation GUI, a testing strategy, allocation/stop output records, an ESP allocation implementation communicating with the PC simulator via BLE or WiFi, and a short results summary. ESP32 is named in the HLD instruction.

## Status and approval boundary

The official two-page `I2SE_Exe3.docx.pdf` was supplied and reviewed on 2026-11-25. The source is kept privately outside this published project. `references/I2SE_Exe3.docx.pdf` is a portable local lookup convention only; no PDF has been copied there or tracked.

Tasks 1-10 remain complete and published within their approved scopes. Task 11A is reviewed; Task 11B/11C are independently reviewed and published, with Task 11C baseline `3b5209a204bf3494d67d6c93e537f696fba45c85`. Task 11D integrates the real PC simulator with asynchronous remote ETD and is locally implemented/tested pending independent review/publication. Official Task 11 remains in progress; Task 11E hardware deployment and Task 12 have not started. No physical wireless/device evidence is claimed; original course sources remain private.

## Sources and evidence labels

1. **Official requirement:** the assignment PDF, page 1 context/objective and page 2 numbered ToDo.
2. **Final class contract / lecturer clarification:** the owner-confirmed references/CONTRACT.md binds data and explicit behavior. See docs/CONTRACT_STATUS.md; surface conflicts with the PDF.
3. **Lecturer recommendation / transcript interpretation:** lecture summaries based on auto-generated transcripts; not verbatim verified instructions.
4. **Project decision / proposal:** owner-approved workflow choices or explicitly unapproved technical proposals.
5. **Open question:** a detail not resolved by the available sources.

Do not treat a recommendation, proposal or unspecified default as an official requirement.

## Project documents

- `AGENTS.md` - scope, authority, permissions and work-order instructions.
- `docs/ROADMAP.md` - original English summaries of official Tasks 1-12 in their exact order, planning deliverables, proposed completion gates and mapping from the old roadmap.
- `docs/REQUIREMENTS_DRAFT.md` - source-indexed requirement inventory and open questions.
- `docs/OPTIMIZATION_PROBLEM.md` - completed Task 2 problem definition: mathematical objective, request/allocation semantics, online boundary, proposed constraints and review questions.
- `docs/LECTURE_NOTES.md` - optional local-only lecture summaries, retained on the owner's machine and excluded from Git; unavailable in a public clone.
- `docs/ARCHITECTURE_PLAN.md` - historical sketch superseded by approved docs/HLD.md; its class names and optional features remain unapproved.
- `docs/HLD.md` - completed and published Task 3 architecture.
- `docs/LLD.md` - completed and published Task 4 class/interface design.
- `docs/ALLOCATION_METHOD.md` - completed and published Task 5 allocation design.
- `docs/SIMULATION_PARAMETERS.md` - completed and published Task 6 configuration inventory.
- `docs/REQUEST_GENERATOR.md` - Task 7 implementation, deterministic protocol and executed verification.
- `docs/TASK8_IMPLEMENTATION_PLAN.md` - Task 8A/8B/8C implementation and verification evidence, approved policies and remaining limitations.
- `docs/GUI_USER_GUIDE.md` - verified Qt kit, build/launch instructions, controls, comparison, deployment checks and limitations.
- `docs/TASK11_IMPLEMENTATION_PLAN.md` - isolated SDK, firmware build, shared-core inventory, actual evidence and missing hardware gates.
- `esp32/README.md` - ESP32-S3 communication-host/diagnostic build and private configuration boundary.
- `docs/TRANSPORT_PROTOCOL.md` - internal TCP carrier, strict sessions, readiness, observation barriers and failure/resource policy.
- `docs/REMOTE_EXECUTION.md` - Task 11D real simulator/remote ETD lifecycle, timing, pause/step/maintenance and opt-in headless/GUI workflow.
- `docs/OUTPUT_CSV.md` - Task 10 export conditions, deterministic output, explicit rejection and safe publication.
- `docs/TASK10_VERIFICATION.md` - Task 10 focused tests and current regression evidence.
- `docs/TEST_STRATEGY.md` - Task 9 requirements traceability, scenario oracles, regression gates and planned/blocked output/hardware checks.
- `docs/TEST_EXECUTION_REPORT.md` - complete 16-entry CTest/assertion inventory and actual Task 9 verification evidence.
- `docs/DECISIONS.md` - approved workflow choices, official constraints, technical proposals and open decisions.
- `docs/CONTRACT_STATUS.md` - final authority, binding behavior, approved conventions and open Task 10 dependencies.
- `agent/FIRST_MESSAGE.md` - read-only onboarding for a new agent.
- `references/README.md` - source location and reference-handling guidance.

## Working conventions

- Documentation, code, comments, filenames and commit messages are English; communication with the owner is Hebrew.
- Keep this project independent of other assignments and preserve existing useful work.
- Follow official Tasks 1-12 in order. Obtain owner approval before starting each task.
- Use a top-down approach: problem definition, HLD, LLD and allocation design precede implementation.
- Git initialization, external repository creation, commits, pushes, dependency installation and hardware connection require explicit authorization for the action.
- Repository visibility is public by owner decision. C++17/CMake and the matching Windows Qt 6 Widgets/QGraphicsView kit are implemented and verified for host work. ESP-IDF v5.5.6 with ESP32-S3 is compile-verified in Task 11B; actual board deployment, resources and BLE versus WiFi integration remain later work.

## Current review gate

Tasks 1-10 are independently reviewed and published. Task 11B is locally compile-verified with the approved ESP32-S3/ESP-IDF v5.5.6 target; review [TASK11_IMPLEMENTATION_PLAN.md](docs/TASK11_IMPLEMENTATION_PLAN.md) and [esp32/README.md](esp32/README.md). Only local build/test/documentation commits are authorized. No push, flashing, wireless/remote/timing integration or Task 12. B-01 through B-05 remain unchanged; the older 1 ms delay/periodic retry/100-attempt proposals were not adopted.

Approved project recovery conventions distinguish one logical passenger trip from its Request attempts. A full-elevator failed pickup creates a new request_id; each valid allocation remains final for its own attempt. Internal PC links preserve the original passenger, call time and fixed evaluation cohort across retries. Failed attempts neither add passengers nor reset measurement. C-02 and C-03 in docs/HLD.md and docs/CONTRACT_STATUS.md retain every-stop and failed/incomplete-service representation limitations, handled within Task 10 by the approved restricted export/rejection policy in docs/OUTPUT_CSV.md. Tasks 4/8 must preserve complete internal evidence; internal logs alone do not fulfill Task 10. No added external fields, STOP event, columns or alternative output file are approved. A-01 through A-05 and the Task 2 objective are unchanged. Unspecified operational details and latency remain open.

## Public repository contents

Public repository: [itavs/SmartElevator-Ex3](https://github.com/itavs/SmartElevator-Ex3).

Published history includes Tasks 1-8, the Task 5 mathematical-rendering repair and Task 8C trace-portability follow-up. Tasks 9/10 are published; Task 11B build-integration changes remain local pending review and push approval. The original contract, PDF and lecture notes remain unchanged and ignored; no private source-publication permission is implied.

## Headless build and run (Tasks 7, 8A and 8B)

Requires a C++17 compiler, CMake >= 3.20 and a compatible generator. The version-pinned MIT JSON parser is vendored; no dependency download, Qt or ESP32 SDK is needed.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/generate_requests.exe examples/simulation-config.example.json 200 1.003 build/requests.csv
Get-Content build/requests.csv -TotalCount 8
./build/allocation_harness.exe examples/simulation-config.example.json
./build/simulate.exe examples/simulation-config.example.json 20 30 70 both
```

Supply COUNT and HORIZON_SECONDS explicitly; these are separate preparation inputs, never additional JSON fields. Existing output paths are refused. Choose a fresh path for another run. See [REQUEST_GENERATOR.md](docs/REQUEST_GENERATOR.md) for the exact random protocol, validation, supported numeric/resource domain and test evidence. CMake compiler/generator options may be needed when tools are not on PATH.

The older allocation harness remains nonphysical. The new simulate executable executes real virtual-time movement, doors and passenger service, with full internal evidence. Its explicit inputs are CONFIG, COUNT, HORIZON_SECONDS, PASSENGER_KG and etd/nearest/both; 70 kg above is an example, not a default. Both comparisons reuse the same originals and private passenger attributes. Console diagnostics do not implement output.csv; incomplete service returns a non-success status and cannot supply a misleading full-cohort total.

Fifteen headless CTest entries cover all 13 previous Task 7/8A/8B checks plus incremental equivalence and snapshot ownership. The optional GUI build adds a sixteenth Qt Test entry. Finite numeric/resource boundaries and the generated-time conversion limit are explicit in the [Task 8 plan](docs/TASK8_IMPLEMENTATION_PLAN.md). The allocator cannot inspect future Requests or private passenger weights. No Qt/ESP-IDF dependency is needed for headless builds. C-02/C-03 remain open Task 10 output dependencies.

## Live Qt GUI

The optional `SMART_ELEVATOR_BUILD_GUI` switch is OFF by default. The verified Windows kit is MSYS2 UCRT64 Qt 6.11.2-2 with GCC 16.2.0-4, CMake 4.3.1 and Ninja 1.13.2. With those tools selected (see the [exact setup and commands](docs/GUI_USER_GUIDE.md)):

```powershell
$env:PATH = "C:/msys64/ucrt64/bin;$env:PATH"
cmake -S . -B build/qt-gui -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 -DSMART_ELEVATOR_BUILD_GUI=ON
cmake --build build/qt-gui
ctest --test-dir build/qt-gui --output-on-failure
./build/qt-gui/elevator_gui.exe
```

Select the configuration, count, horizon, weight and ETD/nearest/both. Start, pause, single-step, resume, cancel and reset operate on live worker-owned sessions. Speed changes presentation pacing only. The GUI displays authoritative movement/doors, capacity, pending stops, bounded recent events and fixed-original-cohort evaluation. An incomplete cohort shows a labeled partial subtotal, never a false complete objective. The same example produces ETD `1224.5798534073192` s and nearest `1451.8569231836666` s, with 20 completed originals and 40 stops each; full event/lifecycle traces match headless execution. These are measured regression results, not application constants or a universal policy ranking.
