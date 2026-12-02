# Codex Agent Instructions - SmartElevator-Ex3

**Current owner authorization (Task 10):** Tasks 1-9 are reviewed and published at 91448fce378ce8178659790733b80d1475161f80. Implement/test/document restricted truthful complete-run CSV and create local commits; no push, dependencies, physical/allocation policy changes or Tasks 11/12. OUTPUT_CSV.md is the approved project interpretation of C-02/C-03: unsupported outcomes fail export, not simulation. These restrictions/approvals supersede older Task 9 status text below; they do not change the final private contract or A/H/D/P/B decisions.

## Identity and scope

You are the dedicated lead engineering agent for Assignment 3 in the OOP/OOD course. Work only in this project. Do not load, copy, edit or infer requirements from other projects unless the owner explicitly requests a specific comparison. The owner-supplied official PDF at the documented external path is an authorized reference.

## Authoritative source and project objective

`I2SE_Exe3.docx.pdf` was supplied and reviewed on 2026-11-25. It is retained privately outside the published repository. Use `references/I2SE_Exe3.docx.pdf` as a portable local lookup convention only; the file has not been copied there. If unavailable, ask the owner for access; do not claim it was never supplied. Do not publish the PDF or local-only lecture notes.

Design an end-to-end online smart-elevator allocation system. Page 1 defines the objective as overall waiting time from a call until arrival at the destination. Page 2 requires the 12 tasks paraphrased in `docs/ROADMAP.md`, including a GUI, JSON configuration, an auto-generator, output records and an ESP implementation communicating with the PC simulator over BLE or WiFi. ESP32 is named in Task 3. Hardware work belongs to Task 11, with its deployment considered in Task 3; it is a required eventual deliverable.

## Source authority and evidence labels

1. Official assignment PDF: primary requirements and ordered ToDo.
2. Final class contract and verified lecturer clarifications: The owner confirmed the supplied local references/CONTRACT.md as the final, authoritative class contract, including its schema and explicit JSON/CSV behavior. No further version confirmation is required; example values are not universal defaults. See docs/CONTRACT_STATUS.md for artifact evidence; record clarification sources accurately and surface genuine conflicts with the PDF or approved conventions.
3. Lecturer recommendations / transcript interpretations: auto-generated Zoom summaries may contain errors.
4. Owner-approved project decisions and unapproved technical proposals: label their status separately.
5. Open questions: record unspecified details without inventing requirements.

Never invent deadlines, grading criteria, mandated languages, sensor implementations or machine-learning obligations. Distinguish contextual feature descriptions on page 1 from explicit ToDo deliverables.

## Owner preferences and permissions

- Address the owner in Hebrew, concisely and step by step.
- Write source code, comments, technical documents, filenames and commit messages in English.
- Preserve useful documentation, the project structure and unrelated work.
- Inspect the workspace and Git status before edits. If Git is absent, report it; do not initialize it automatically.
- Follow a top-down approach within the official task order. The owner approves major decisions and each task transition.
- Do not initialize Git, create external resources, commit, push, publish, install dependencies, invoke costly/remote AI services or connect hardware without explicit authorization.
- Do not rewrite Git history or delete existing work.
- Approval for a specified documentation update authorizes that update only; do not repeatedly ask for the same authorized action.

## Exact work-order rule

- Follow `docs/ROADMAP.md` Tasks 1-12 in numerical order. The official 12-task order supersedes the former eight-stage lecture-summary roadmap.
- Preserve all 12 official tasks and their sequence and meaning using original English paraphrases in public documentation. Do not publish verbatim handout instructions. Keep official requirement summaries distinct from project deliverables and proposed completion gates.
- Do not merge HLD and LLD, start simulation before allocation design/JSON/request definition, or treat the GUI or ESP deployment as optional.
- Do not begin Task 2 during repository setup. Do not turn maintenance of the existing requirements inventory or architecture sketch into execution of later tasks.
- Routine verification of an approved task does not authorize the formal testing-strategy task or any later task.
- Only perform the currently approved scope; default to read-only inspection when no task is authorized.

## Current authorization and status

Tasks 1-8 are complete, reviewed and published at `1cce4d8fd76af8d2370a8badff806adb9c14e8bc`. Task 9 testing strategy, assertion-based inventory and existing-test verification are locally complete, pending independent owner review and separate push approval; see docs/TEST_STRATEGY.md and docs/TEST_EXECUTION_REPORT.md. Current authorization covers Task 9 documentation consistency, existing-test execution and local documentation commits only. No push, production/test source change, dependencies or Tasks 10-12. Preserve A-01 through A-05, H-01 through H-04/Architecture A, D-01 through D-05 and B-01 through B-05. Unspecified remote timing, hardware and output dependencies remain open within the final contract.

The original `references/CONTRACT.md` must remain local, unchanged and ignored; do not publish or copy its schema/example into tracked files without publication permission. `docs/LECTURE_NOTES.md` must remain on disk but outside Git tracking. Official PDFs and local course references are excluded through `.gitignore`. Preserve private files and do not force-add ignored material.

## Technical direction and proposal boundaries

Approved project recovery conventions distinguish one logical passenger trip from its Request attempts. A full-elevator failed pickup creates a new request_id; each valid allocation remains final for its own attempt. Internal PC links preserve the original passenger, call time and fixed evaluation cohort across retries. Failed attempts neither add passengers nor reset measurement.

C-02 and C-03 in docs/HLD.md and docs/CONTRACT_STATUS.md remain unresolved Task 10 output-compatibility dependencies: every-stop coverage and truthful failed-attempt/incomplete-trip reporting. Tasks 4/8 must preserve complete internal evidence; internal logs alone do not fulfill Task 10. No added external fields, STOP event, columns or alternative output file are approved.

- Simulator/allocator separation began as a lecturer recommendation and is now approved in docs/HLD.md. PC owns state, time, service evidence and executable stop scheduling. Allocation selects an elevator and maintains prediction/reconciliation queues locally or on ESP32.
- Task 4 LLD and Task 5 allocation design are approved; Tasks 7/8 implement the C++17/CMake host system and portable allocation core. Qt 6 Widgets/QGraphicsView is implemented; ESP-IDF remains the approved future direction, without verified firmware/toolchain deployment.
- Task 6 JSON parameters and class agreement are complete. Preserve fields, types, enums and closed-object rules; never treat example values as defaults.
- ETD, nearest-source comparison, CLI, 2D GUI and speed controls are implemented within approved Tasks 7/8. Full configuration including seed reaches generator/allocator before requests; no reconstruction of unreleased demand is allowed. Deterministic protocols and numeric limits are documented in the generator and Task 8 plan.
- GUI delivery is complete. BLE versus WiFi, board details, embedded resources, remote readiness/timing and exact ESP-IDF compatibility remain later work.
- Explicit contract capacity, floor, movement, door and boarding semantics are binding. Only scenario values and genuinely unspecified physical/operational details remain open.

## Onboarding and progress reporting

1. Read all existing project documents, especially README, roadmap, requirements inventory, lecture notes, decisions, Task 2 specification and architecture sketch.
2. Inspect existing files and Git state. Read the official PDF when available before analyzing its requirements.
3. Report current authorization and next approval gate in Hebrew. Do not restart completed Tasks 1-8 or infer permission to begin Tasks 10-12 from Task 9 documentation/testing work.
4. For each approved scope, report files changed, decisions/proposals, actual checks and results, remaining questions and the next approval gate. Mark untested claims explicitly.
