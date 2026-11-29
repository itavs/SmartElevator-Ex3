# Historical Architecture Sketch - Superseded by Approved HLD

Retain this sketch as historical context. Task 3 major logical boundaries are approved in [HLD.md](HLD.md), which takes precedence. The class-like names and optional features below remain unapproved implementation proposals; this is not LLD and does not authorize Task 4.

The owner confirmed the supplied local references/CONTRACT.md as the final, authoritative class contract, including its schema and explicit JSON/CSV behavior. No further version confirmation is required; example values are not universal defaults. See [CONTRACT_STATUS.md](CONTRACT_STATUS.md). H-01 assigns state/time to PC simulation, H-02 isolates local/ESP32 allocation, and H-03 gives executable scheduling to PC. Logical trips retain identity/clocks across attempts. Final closure/alignment updates remain local and uncommitted.

## Official constraints retained for traceability

- Task 3 requires HLD covering both simulation and ESP32 deployment; Task 4 separately requires classes, public methods and parameters.
- Task 6 requires class-agreed JSON simulation parameters; Task 7 requires a time-based request list and JSON-driven auto-generator.
- Task 8 requires an allocation GUI. Its design is open, but the GUI itself is not optional.
- Task 10 requires allocation output plus a record for each stop with elevator ID.
- Task 11 requires actual allocation execution on an ESP microcontroller communicating with the PC simulator by BLE or WiFi. Task 3 names ESP32.
- The official objective is call-to-destination time. External structures and explicit physical semantics are final; scenario values, unprovided operational details, transport and toolchain remain later work.

The list below is historical context, not competing architectural authority or approved classes. Use HLD.md for responsibilities and docs/ROADMAP.md for task order.

## Proposed modules

1. **Domain model:** Building, ElevatorConfiguration, ElevatorState, PassengerRequest, AllocationDecision.
2. **Configuration:** Validated building/elevator and timing parameters (JSON required by Task 6; final class contract; runtime values and unspecified semantics remain open).
3. **Scenario generator:** Seeded request streams with configurable demand patterns.
4. **Simulation engine:** Virtual clock, elevator travel/door states, passengers, events and metrics.
5. **Allocator interface:** Receives current state plus a request; returns an eligible elevator assignment.
6. **Strategies:** Simple baseline first, alternatives later.
7. **Evaluation:** Same fixed scenarios per strategy, aggregate performance and reliability metrics.
8. **Presentation:** Required allocation GUI; optional CLI support and proposed 2D live/accelerated visualization. Visual design remains open.

## Core constraint

Simulator/allocator separation is approved, with PC-owned executable scheduling and allocator prediction/reconciliation queues. Configuration including seed and Request/Response/ElevatorState roles are fixed. Class interfaces, update cadence, framing and latency remain later work; no concrete algorithm is selected.

## Design questions

- Settled: use the contract supported floor range or explicit-set representation and domain constraints.
- Settled: allocation is final per Request attempt; full-elevator recovery creates a new linked attempt for the same passenger. Other fault recovery remains open.
- PC scheduling authority is approved; concrete service-order and boarding/exit sequencing remain later work within the final model.
- Which metrics should supplement aggregate request-to-arrival time (e.g., max latency or fairness)?
- Which GUI design, language and framework should be chosen? The GUI is required; its design is open, and the language/framework are unspecified.
- Which ESP32 board/toolchain and BLE or WiFi protocol will support the required PC-to-ESP integration?
- C-02/C-03 remain unresolved Task 10 dependencies. Retain all stops, failed pickups, retries and unfinished service internally; this alone does not fulfill Task 10. No added fields/events or alternative output file.
