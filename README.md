# SmartElevator-Ex3

Assignment 3 - Introduction to Software Engineering (OOP/OOD)

## Goal and official deliverables

Design an end-to-end online destination-based smart-elevator allocation system for a building with a set of elevators. The official objective is to minimize overall waiting time, explicitly defined as the time from calling an elevator to reaching the destination.

The official deliverables cover a repository, problem definition, HLD, LLD, allocation-method design, class-agreed simulation parameters in JSON, time-based requests and a JSON-driven auto-generator, a complete simulation with an allocation GUI, a testing strategy, allocation/stop output records, an ESP allocation implementation communicating with the PC simulator via BLE or WiFi, and a short results summary. ESP32 is named in the HLD instruction.

## Status and approval boundary

The official two-page `I2SE_Exe3.docx.pdf` was supplied and reviewed on 2026-11-25. The source is kept privately outside this published project. `references/I2SE_Exe3.docx.pdf` is a portable local lookup convention only; no PDF has been copied there or tracked.

Tasks 1 and 2 are complete within their documented scopes and were committed and published with separate approval. Task 3 has architectural completion approval: H-01 PC simulation authority, H-02 independent local/ESP32 allocation, H-03 Architecture A with PC-owned executable stop scheduling, and the major logical component boundaries. The reviewed HLD draft was published at dae008d; final-contract alignment, architectural closure and this consistency update remain local and uncommitted. Tasks 4-12 have not started and require separate approval. The owner confirmed the supplied local references/CONTRACT.md as the final, authoritative class contract, including its schema and explicit JSON/CSV behavior. No further version confirmation is required; example values are not universal defaults. Current authorization is documentation consistency alignment only: no staging, commit, push, implementation, dependencies or Task 4. No application implementation, allocation algorithm, test suite or GUI exists.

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
- `docs/HLD.md` - architecturally completed Task 3; final closure documentation is local and uncommitted.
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
- Repository visibility is public by owner decision. Implementation language, framework and wireless transport remain undecided.

## Current review gate

Task 3 architectural completion is approved; final documentation awaits Git review. Approved project recovery conventions distinguish one logical passenger trip from its Request attempts. A full-elevator failed pickup creates a new request_id; each valid allocation remains final for its own attempt. Internal PC links preserve the original passenger, call time and fixed evaluation cohort across retries. Failed attempts neither add passengers nor reset measurement. C-02 and C-03 in docs/HLD.md and docs/CONTRACT_STATUS.md remain unresolved Task 10 output-compatibility dependencies: every-stop coverage and truthful failed-attempt/incomplete-trip reporting. Tasks 4/8 must preserve complete internal evidence; internal logs alone do not fulfill Task 10. No added external fields, STOP event, columns or alternative output file are approved. A-01 through A-05 and the Task 2 objective are unchanged. Unspecified operational details and latency remain open. Task 4 requires separate approval.

## Public repository contents

Public repository: [itavs/SmartElevator-Ex3](https://github.com/itavs/SmartElevator-Ex3).

Published history includes Tasks 1/2, their formatting correction, the earlier shared-schema approval record and reviewed HLD draft. Final-contract alignment and Task 3 closure/consistency updates remain local and uncommitted. Lecture notes and original references/CONTRACT.md remain unchanged and ignored; source-publication permission is unconfirmed. Official PDF and restricted course materials are excluded; public task summaries are original paraphrases.
