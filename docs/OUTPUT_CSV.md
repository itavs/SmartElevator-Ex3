# Task 10 - Truthful complete-run CSV export

## Status, authority and approved scope

**Task 11D provenance extension:** remote runs use an internal remote_response_received fact instead of an invented exact allocation_computed timestamp. The exporter accepts that receipt stage only with matching remote-run provenance; local evidence rules and all external columns/events/timestamps remain unchanged. ASSIGN still carries creation time. Every other complete-run/every-stop/cohort/physical-service check remains mandatory. Remote failure, timeout, cancellation or unfinished runs still fail export; C-02/C-03 are not universally resolved. See [REMOTE_EXECUTION.md](REMOTE_EXECUTION.md).

Task 10 was independently reviewed and published at `5812a67d498007a28f66a7efa9f79fb632875717` under the restricted complete-run export policy. Task 11D added the published remote receipt-provenance extension described above. [Verification](TASK10_VERIFICATION.md) preserves the original Task 10 checks and limitations.

The private PDF page 2 Task 10 requires allocation output and a record for every actual elevator stop identifying the elevator. The final private class contract Section 12 fixes the seven columns, three event values, event-time meanings and three records per Request. Neither source is changed or reproduced here. [Contract status](CONTRACT_STATUS.md) retains the original C-02/C-03 analysis.

**Owner-approved project interpretation:** successful export is restricted to fully representable, successfully completed runs. Reject any run for which truthful three-row-per-attempt and every-stop coverage cannot both be certified. This is not a new lecturer requirement, a general claim that the contract represents failures, or a claim that rejecting a run exports its missing stops. It is the explicitly approved Task 10 acceptance boundary. Do not seek a new contract version or lecturer clarification for this implementation.

C-02/C-03 are handled by eligibility rejection for this project scope; their underlying representational limitations remain. Failed pickups, retries, cancelled/incomplete service and unsupported stop coverage are not externally encoded. No STOP event, new columns, metadata, alternate format/file or fabricated success is introduced. Internal evidence/evaluation stays available and unchanged after export failure.

## Component and data boundaries

### Compatibility review with external request input

Consider a call from floor 1 to floor 4. If car A opens at floor 1 and the passenger boards, then reaches floor 4 and opens its doors, the assignment and both service rows truthfully cover the two stops. Now suppose the car is full at floor 1 and nobody boards or exits there. The PC records that stop and the failed pickup. An assignment row carries the call time and cannot identify the stop time. A pickup row would assert boarding, and a drop-off row would assert destination service. No permitted value can describe this stop truthfully (C-02).

Suppose the same passenger later succeeds on a retry with a new ID. Its three service rows describe that later attempt. They cannot supply a pickup or destination for the earlier failed ID. Likewise, a cancellation after boarding has a real pickup and no destination arrival. Requiring three rows for either unsuccessful attempt forces an invented event (C-03). Keeping only successful IDs would omit part of the run. These cases are rejected as a whole. The same eligibility and journal checks apply to imported and generated cohorts. An extension covering these outcomes requires an agreed external convention.

The PC-only `pc_output` CMake target contains [output_csv.cpp](../src/pc_adapters/output_csv.cpp) and exposes [output_csv.hpp](../include/smartelevator/output_csv.hpp):

| Operation | Result / behavior |
|---|---|
| `outputCsv(const RunResult&)` | Validate the complete registry/journal/result, then construct deterministic CSV bytes; explicit Error otherwise. No state mutation or filesystem work. |
| `writeOutputCsv(std::ostream&, const RunResult&)` | Validate/construct before writing; report write/flush failure. A failed arbitrary stream may hold a prefix, so this is not the file-publication API. |
| `publishOutputCsv(const std::filesystem::path&, const RunResult&)` | Validate first, write/flush/close a private staging payload in the destination directory, then publish atomically without replacement. |

SimulationEngine remains physical/time authority, PC ServiceScheduler retains executable ordering, and the allocator still selects only an elevator. No changes to allocation, movement, retry, GUI, configuration or original-cohort scoring are required. Export runs after the headless run has finished. There is no Qt/ESP-IDF dependency in the exporter, and no exporter dependency is added to allocation_core.

## Eligibility and evidence checks

A success requires all of the following, checked before file publication:

- Completed physical run, finite end time, no pending final Response, quiescent final elevator states and a reconciled complete-cohort evaluation.
- Every registry original has exactly one fully exited Request attempt with the original ID, endpoints and creation time and one fixed valid elevator identity. Additional/unfinished attempts are rejected; no original is filtered out.
- Recorded creation, release, computation, response receipt and plan acceptance occur in the expected causal sequence. The response supplies actual assignment evidence; an earlier Request timestamp alone does not prove allocation.
- Physical IDs are contiguous, occurrence times do not regress, observation times are valid/monotonic and all evidence falls within the finished run. All records refer to the matching original/attempt and assigned elevator.
- Each physical stop has matching door opening and exactly one truthful pickup or destination-completion record under the current approved append-pair execution policy. Boarding/exit and closing evidence must also reconcile. Movement/visits cannot overlap on one car.
- Pickup and destination rows match source/destination floors and the corresponding door-open times. Destination/exit times agree with TripRegistry; the stored evaluation agrees with an independent reevaluation of the journal against the original cohort.
- Stop count equals covered service-stop count, and exactly three export rows exist per attempt. Every record is accounted for, rather than selecting only favorable evidence.

Any pickup_failed, infeasible original, unsupported/extra visit, lifecycle inconsistency, lost evidence or mismatched identity fails explicitly. Completed-only subtotals cannot satisfy eligibility. A cutoff after destination arrival but before physical exit still fails this export gate even when the objective itself is already measurable: the gate deliberately requires a completed physical run.

This is an integrity check of supplied engine evidence, not cryptographic authentication or a second physics simulator. It does not reconstruct travel from configuration, prove a deliberately fabricated but internally coherent journal authentic, or support arbitrary third-party schedules. If future scheduling groups several passengers in one visit, that evidence representation needs an authorized refinement; the current exporter fails rather than guessing.

## Exact external projection

Header: `request_id,time_s,src,dst,elevator_id,event,floor`.

| Event | Evidence required | Exported time / floor |
|---|---|---|
| ASSIGN | Correlated response/registry final assignment, preceded by creation/release/computation and followed by accepted plan | The Request's creation time; source floor. Never response receipt or stop time. |
| PICKUP | Authoritative successful pickup at its source-door opening | Actual source-door opening time; source floor. Not completed boarding or a failed pickup. |
| DROPOFF | Authoritative measured destination completion at its destination-door opening | Actual destination-door opening time; destination floor. Not finished physical exit. |

Rows sort by exported time ascending, then unsigned UTF-8 Request ID bytes, then ASSIGN/PICKUP/DROPOFF rank. The rank handles legitimate equal-time events without changing causal evidence or simulation execution order. This output ordering is a project serialization choice, not a newly attributed contract rule. Never infer separate actual visits merely from identical `(elevator_id, floor, time_s)` values; evidence identity and visit sequencing provide coverage checks.

UTF-8 strings are preserved, identifiers are quoted with doubled embedded quotes, and embedded commas/CR/LF stay inside quoted fields. Numeric formatting uses the classic locale and binary64 `max_digits10` precision; LF line endings, no BOM. Numeric lexical spellings need not match input spellings. Complete empty cohorts produce just the exact header, with zero rows/stops, because neither the contract CSV definitions nor original-cohort model requires a nonempty request list.

Supported exports contain no failed retry history. Therefore the successful Request clock equals its original logical-passenger clock. Internal evaluation always retains the original cohort/clock even for rejected retry runs; no parent identifier is added and no claim of externally reconstructing failed retry histories is made.

## Headless integration

The existing six-argument invocation and its console/exit behavior remain unchanged:

```powershell
./build/task9-headless/simulate.exe examples/simulation-config.example.json 20 30 70 both
```

Optional single-policy export (destination is explicit; no default file is created):

```powershell
./build/task9-headless/simulate.exe examples/simulation-config.example.json 20 30 70 etd --output build/etd-output.csv
./build/task9-headless/simulate.exe examples/simulation-config.example.json 20 30 70 nearest --output build/nearest-output.csv
```

Choose fresh destinations. `both --output ...` is rejected before running: two policies cannot share one authoritative output. Run each policy separately under the same configuration/demand settings to export both. GUI export is not implemented in this task.

With export requested, a serialization/eligibility/publication failure reports its specific diagnostic on stderr and returns exit 2, while already computed simulation evidence/console results are not rewritten. An incomplete run without export retains existing exit 1 behavior. Successful export returns 0 and reports byte count. Output path arguments are interpreted as UTF-8; native Windows shell argument-encoding differences outside the verified environment remain a portability consideration.

## Safe publication and resource limits

Eligibility/construction happens before staging. An exclusively created temporary directory in the destination's parent holds the payload. The writer checks write, flush and close before atomically creating a hard link at the final destination. This operation refuses existing regular files, directories and symlinks, including races; no remove/replace/truncate of a previous target occurs. There is no unsafe rename fallback on filesystems without hard-link support.

On ordinary failure/success, RAII attempts to remove only this call's temporary payload and empty staging directory. A crash or cleanup permission failure can leave a staging directory; it cannot publish a partial payload under the final requested name. This is atomic publication, not a power-loss durability guarantee: fsync/FlushFileBuffers and distributed/network filesystem semantics are not certified. Hard-link support was verified on the current local Windows filesystem only. Unsupported paths/filesystems fail explicitly.

Construction retains rows and CSV in memory. For A attempts, J evidence records and C elevators, ordered-map validation is O(J log(A+C) + A log A + C log C), sorting is O(A log A), and space is O(A+C+output bytes), excluding input evidence. Retained records remain bounded by existing run admission. Allocation failure returns a resource error; no streaming partial-file workaround is used. No actual exhausted-disk, power-loss or exhausted-heap campaign is claimed.

## Published scope

Task 10 was published under the owner-approved complete-run acceptance/rejection policy. C-02/C-03 still limit external representation of failed stops and incomplete trips. The [architecture crosswalk](REQUIREMENTS_TRACEABILITY.md) distinguishes the fixed classroom output from later diagnostic reports.
