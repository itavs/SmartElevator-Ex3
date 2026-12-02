# SmartElevator-Ex3

Assignment 3 - Introduction to Software Engineering (OOP/OOD)

## Goal and official deliverables

Design an end-to-end online destination-based smart-elevator allocation system for a building with a set of elevators. The official objective is to minimize overall waiting time, explicitly defined as the time from calling an elevator to reaching the destination.

The official deliverables cover a repository, problem definition, HLD, LLD, allocation-method design, class-agreed simulation parameters in JSON, time-based requests and a JSON-driven auto-generator, a complete simulation with an allocation GUI, a testing strategy, allocation/stop output records, an ESP allocation implementation communicating with the PC simulator via BLE or WiFi, and a short results summary. ESP32 is named in the HLD instruction.

## Status and approval boundary

The official two-page `I2SE_Exe3.docx.pdf` was supplied and reviewed on 2026-11-25. The source is kept privately outside this published project. `references/I2SE_Exe3.docx.pdf` is a portable local lookup convention only; no PDF has been copied there or tracked.

Tasks 1-7 and internal milestone 8A are complete and published at `5184882cc0800d01e4f2ffe3cd03ff7c8d5c3200`. Task 8 remains IN PROGRESS. Task 8B now supplies a tested headless physical simulator with append-only scheduling, lifecycle/retry evidence and original-cohort evaluation; local commits await independent review and separate push approval. Task 8C GUI, Task 9 and hardware integration have not started. The final local contract remains authoritative and original sources stay private.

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
- `docs/TASK8_IMPLEMENTATION_PLAN.md` - Task 8A/8B implementation/test evidence, approved B-01 through B-05 policies, limitations and Task 8C readiness.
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
- Repository visibility is public by owner decision. C++17, CMake, Qt 6 Widgets/QGraphicsView and ESP-IDF are approved directions; Task 7 implements only PC preparation. Exact deployment/toolchain choices and BLE versus WiFi remain later work.

## Current review gate

Task 8A is published. Task 8B is implemented and verified locally, ready for independent review; see [TASK8_IMPLEMENTATION_PLAN.md](docs/TASK8_IMPLEMENTATION_PLAN.md). The owner approved B-01 through B-05; the older 1 ms delay/periodic retry/100-attempt proposals were not adopted. Task 8 remains incomplete; push and Task 8C require separate authorization. Routine verification does not begin Task 9.

Approved project recovery conventions distinguish one logical passenger trip from its Request attempts. A full-elevator failed pickup creates a new request_id; each valid allocation remains final for its own attempt. Internal PC links preserve the original passenger, call time and fixed evaluation cohort across retries. Failed attempts neither add passengers nor reset measurement. C-02 and C-03 in docs/HLD.md and docs/CONTRACT_STATUS.md remain unresolved Task 10 output-compatibility dependencies: every-stop coverage and truthful failed-attempt/incomplete-trip reporting. Tasks 4/8 must preserve complete internal evidence; internal logs alone do not fulfill Task 10. No added external fields, STOP event, columns or alternative output file are approved. A-01 through A-05 and the Task 2 objective are unchanged. Unspecified operational details and latency remain open.

## Public repository contents

Public repository: [itavs/SmartElevator-Ex3](https://github.com/itavs/SmartElevator-Ex3).

Published history includes Tasks 1-7, the Task 5 mathematical-rendering repair and Task 8A. Task 8B is local pending review and push approval. The original contract, PDF and lecture notes remain unchanged and ignored; no private source-publication permission is implied.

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

Thirteen CTest entries cover Task 7/8A regressions and physical/evidence/coordinator/CLI checks. Finite numeric/resource boundaries and the generated-time conversion limit are explicit in the [Task 8 plan](docs/TASK8_IMPLEMENTATION_PLAN.md). The allocator cannot inspect future Requests or private passenger weights. No Qt/ESP-IDF dependency is needed for headless builds. Task 8C needs a separately approved compatible Qt kit; C-02/C-03 remain open Task 10 output dependencies.
