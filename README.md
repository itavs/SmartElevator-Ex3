# SmartElevator-Ex3

Assignment 3 - Introduction to Software Engineering (OOP/OOD)

## Goal and official deliverables

Design an end-to-end online destination-based smart-elevator allocation system for a building with a set of elevators. The official objective is to minimize overall waiting time, explicitly defined as the time from calling an elevator to reaching the destination.

The official deliverables cover a repository, problem definition, HLD, LLD, allocation-method design, class-agreed simulation parameters in JSON, time-based requests and a JSON-driven auto-generator, a complete simulation with an allocation GUI, a testing strategy, allocation/stop output records, an ESP allocation implementation communicating with the PC simulator via BLE or WiFi, and a short results summary. ESP32 is named in the HLD instruction.

## Status and approval boundary

The official two-page `I2SE_Exe3.docx.pdf` was supplied and reviewed on 2026-11-25. The source is kept privately outside this published project. `references/I2SE_Exe3.docx.pdf` is a portable local lookup convention only; no PDF has been copied there or tracked.

Task 1 is complete: the public repository is [itavs/SmartElevator-Ex3](https://github.com/itavs/SmartElevator-Ex3), and local/remote `main` were verified at initial commit `786d9b5c2f4c06e476a81fd6f11b6ff93a2fed98`. Task 2 is complete within its documented problem-definition scope and was committed and published with owner approval; its formatting correction is commit `7da22fd`. On 2026-11-29 the owner reported lecturer approval of the shared JSON schema: class agreement is reached, subject to confirming the exact approved version. Only documentation maintenance is currently authorized, with no staging, commit or push. There is no application implementation, algorithm, test suite or GUI. Tasks 3-12, including HLD, remain pending and require separate approval.

## Sources and evidence labels

1. **Official requirement:** the assignment PDF, page 1 context/objective and page 2 numbered ToDo.
2. **Verified lecturer clarification:** record its date and source; surface any conflict with the handout for review.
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
- `docs/ARCHITECTURE_PLAN.md` - pre-existing, unapproved architecture sketch; not completed HLD or LLD.
- `docs/DECISIONS.md` - approved workflow choices, official constraints, technical proposals and open decisions.
- `docs/CONTRACT_STATUS.md` - lecturer-reported schema approval, exact-version confirmation, CSV/prose boundaries and reclassified compatibility questions.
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

Task 2 is completed within its documented scope, preserving approved project conventions A-01 through A-05 separately from PDF requirements. A-06, physical parameters, latency and exceptional handling remain open. The approved class JSON schema constrains later work, subject to version confirmation; accompanying CSV/prose is not automatically approved. The current documentation update authorizes no staging, commit, push or schema changes. Task 3 HLD has not started and requires separate approval.

## Public repository contents

The published history includes Task 1 and Task 2 documentation and the mathematical-formatting correction. This contract-status documentation update remains local and uncommitted. `docs/LECTURE_NOTES.md` and the unchanged original `references/CONTRACT.md` remain ignored; publication permission for the class contract has not been confirmed. The assignment PDF, raw transcripts, course reference files, personal filesystem paths and credentials are excluded. Public task descriptions are original paraphrases rather than copied handout text.
