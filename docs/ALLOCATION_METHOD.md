# Task 5 - Approved Allocation Method Design

## 1. Status, scope and authority

**Status: owner-approved; Task 5 is complete at the algorithmic design/documentation level.** D-01 through D-05 and their corresponding P-01 through P-08 rules are approved project decisions. The adopted method is queue-aware nominal Estimated Time to Destination with the narrow capacity-risk preference; nearest eligible elevator to source remains the unchanged comparison baseline. Implementation, hardware behavior and later integration mechanisms are not verified by this design approval. Task 6 has not started.

**Official scope, paraphrased:** Assignment PDF page 2, Task 5 asks for the allocation method to be designed. Page 1 defines online allocation and call-to-destination time as the objective. The source remains private; see [references/README.md](../references/README.md).

| Source / decision | Authority in this document |
|---|---|
| [OPTIMIZATION_PROBLEM.md](OPTIMIZATION_PROBLEM.md) and [DECISIONS.md](DECISIONS.md) | Approved objective, A-01 through A-05, fixed original cohort and subsequent exceptional-retry conventions. |
| [HLD.md](HLD.md) | H-01 through H-04 and Architecture A: PC owns physical state, virtual time and executable scheduling; allocation selects an elevator only. |
| [LLD.md](LLD.md) | Latest approved conceptual interfaces, ownership, evidence pipeline, local/remote adapters and portable C++17 core. |
| [CONTRACT_STATUS.md](CONTRACT_STATUS.md) and local-only `references/CONTRACT.md` | Final binding structures and explicit JSON/CSV semantics; original source is unchanged and not reproduced here. |
| Owner's subsequent Task 4/5 approvals | Task 4 is complete and published at `e5a6999af6531abb38ebc488ac6ffb8240f2d101`. The owner's final Task 5 instruction approves the design and D-01 through D-05. Historical status text in earlier documents does not override these later approvals; Git publication is separate. |
| [ROADMAP.md](ROADMAP.md) | Official 12-task order and scope. Task 6 and later work is not undertaken here. |

Labels used throughout:

- **APPROVED:** the selected heuristic family, baseline, identified binding requirements and existing owner-approved project boundaries.
- **APPROVED PROJECT POLICY:** D-01 through D-05 and P-01 through P-08, explicitly adopted by the owner. These are project choices, not additional PDF or external-contract promises. Unselected alternatives would require separate approval.
- **DEFERRED IMPLEMENTATION DETAIL:** a later implementation choice constrained by approved design-level rules.
- **BLOCKER:** a specific missing essential prerequisite for the approved operating profile, not a generic label for approximation or optional tooling.

No allocation algorithm is implemented, no concrete PC scheduling policy is selected, and no measured improvement or optimality is claimed.

## 2. Objective and online information

For a completed fixed original logical-passenger cohort `V`, the unchanged Task 2 objective is:

```math
J_V=\sum_{i\in V}(c_i-t_i).
```

Here `t_i` is the original passenger call time and `c_i` is observed destination completion: the elevator is stopped and doors permit alighting under A-04. Physical exit and release of capacity occur separately. Incomplete or infeasible trips cannot be silently omitted to produce a complete finite score. Predictions in this document are not measured completions.

The allocator may use only:

- Full SimulationConfig, including seed. The allocator is initialized from it, and readiness is established before Requests.
- The current released Request and earlier released Requests, its own final assignments and permitted input-processing history.
- ElevatorState reports actually received: elevator_id, time_s, integer floor, ordered queue, and optional persons/load_kg.
- Derived estimates based only on these inputs.

It may not read unreleased rows, generator internals, private logical-passenger IDs, TripRegistry, EventJournal, evaluation results or unrestricted engine snapshots. Seed must not reconstruct future requests or actual future service draws. Metadata is not a hidden protocol; human notes are not parsed. No demand forecasting model is introduced.

Identical permitted input histories and the same approved numeric/timing conventions must produce the same decision, irrespective of unreleased future suffixes. A-05 preserves canonical time_s/request_id exposure order; exposure does not dictate service order.

Request creation, allocator decision and PC receipt are distinct. Section 7.0 defines the approved nominal common scoring label using permitted times; it does not supply the actual decision clock. The current `allocate(Request)` interface does not itself provide an authoritative current simulation clock. The nominal scoring reference and approximation for differently aged reports are approved here; actual timing integration remains later work, and neither Request.time_s nor the latest report is silently declared the actual decision time. Wall-clock-to-virtual-time mapping remains open.

## 3. Principal heuristic and baseline

### 3.1 Approved principal direction

Evaluate nominal destination-completion time using the reported queue and known issued work. Owner-approved D-03 adopts the narrow adverse-capacity preference in Section 8.1 before the ETD comparison: choose the lowest ETD within the preferred pool rather than the strict minimum across every eligible elevator. This is an approved project heuristic, not a change to the original global objective.

For a Request `r` with creation time `t_r` and candidate `e`:

```math
S_e(r)=\widehat c_{r,e}-t_r.
```

Because `t_r` is identical across candidates, ranking by `S_e` is equivalent to ranking by $`\widehat c_{r,e}`$. If a common reference $`t_{\mathrm{ref}}`$ is valid, write $`\widehat c_{r,e}=t_{\mathrm{ref}}+\widehat D_{r,e}`$ and compare residual estimates. Never compare residual durations anchored at different times without an explicit consistent conversion.

After retries, `t_r` belongs to that attempt, not the original passenger. Its subtraction is only a constant used in that allocation comparison; the score is not the original trip's measured duration. The PC evaluator keeps the original clock.

### 3.2 Approved comparison baseline

Among elevators serving both endpoints, prefer the smallest absolute distance from reported floor to source. The destination affects eligibility but not this baseline's distance score. For initialization only, the configured stationary initial floor is a known anchor.

The baseline ignores queue workload, speed differences, doors and effects on existing passengers. A stale integer floor is not guaranteed current position. Use the same input domain, exposure, assignment invariants and PC execution conditions for both methods. Any fallback/uncertainty handling must be disclosed, not hidden as a change of baseline.

### 3.3 Why this is a heuristic for the global objective

Earliest new-passenger completion does not necessarily minimize total completion time. An actual PC scheduler may delay existing passengers to accommodate an assignment. The principal score does not claim to calculate that aggregate external cost exactly.

A marginal-total-completion approach would also estimate changes for existing passengers. The final telemetry lacks a complete passenger-to-stop lifecycle mapping, and no concrete scheduler has been selected; this design does not invent that information or introduce such a second principal algorithm.

In the approved append-style prediction below, existing service is not displaced in the prediction, so its modeled additional delay is zero. That is a modeling consequence, not proof that real existing passengers are unaffected. No global-optimum, competitive-ratio or starvation guarantee follows. Quality must eventually be assessed using actual complete-cohort outcomes under common service conditions.

## 4. Candidate elevators and feasibility

**Binding candidate set:**

```math
E_r=\{e\in E:\ s_r\in F_e\ \land\ d_r\in F_e\},
```

where `F_e` is the elevator's service-floor set. Request endpoints must exist and differ, IDs and configuration must be valid, and the selected Response elevator must serve both endpoints. Retain ranges/list semantics and negative/noncontiguous floor identifiers.

Separate three questions:

| Question | Meaning and consequence |
|---|---|
| Structurally eligible? | Can this elevator serve both endpoints? An elevator missing either endpoint is not a candidate. |
| Immediately able to board? | Occupancy, physical service and earlier unloading matter. Busy or currently full is not permanent ineligibility. |
| Sufficiently observable to estimate? | Missing/stale/ambiguous information affects prediction confidence; it does not establish invalidity or permanent infeasibility. |

No elevator-health or maintenance state exists in the agreed messages. Do not infer a failure from a long queue or missing report. Empty queue is an idle service-queue indication, not proof of closed doors, completed physical exit or empty occupancy.

No eligible elevator: report a validation/feasibility issue internally; no invented elevator ID, successful completion, changed Response or silent removal. The final contract requires endpoint eligibility, but failed or unsupported inputs still need explicit reporting rather than disappearance. Remote error observability remains a later integration dependency. If candidates exist but cannot be estimated, treat this as insufficient evidence/operational difficulty, not a reason to reclassify a valid request as invalid.

## 5. Permitted internal prediction state

**APPROVED (D-01): minimal prediction-state separation.**

| Internal record | Reliable content | Limit |
|---|---|---|
| Configuration values | Full validated static specification and configured initial position/motion/door conditions | Not evidence of current state after execution begins. |
| Last accepted raw report per elevator | Exact received floor, time, queue order and any reported occupancy | Observation at its own timestamp, not a continuously known physical world. |
| Final allocation ledger per Request attempt | Released Request, chosen elevator and local processing order; same-attempt assignment remains fixed | Issued allocation is not proof of pickup, completion or physical exit. |
| Shadow prediction queue / workload summary | Hypothetical outstanding service derived from reports and issued allocations | Not authoritative execution and not a passenger manifest. |
| Uncertainty annotations | Unknown coverage of assignments, motion/door phase, service counts, occupancy and freshness | Internal flags only; no JSON/CSV fields. |

The core may retain derived travel costs and service estimates, but not private evaluation/cohort data. It does not create physical events, actual occupancy changes, retries or successful completion records. No new classes, external structures or revised LLD signatures are required by these conceptual records.

### 5.1 Operation/input audit

| Operation | Required input and source | Evidence / freshness | Missing or contradictory information / portable behavior |
|---|---|---|---|
| Validate candidates | Released Request and full static configuration | Observed input / immutable specification | Explicit domain or resource error; no guessed elevator. Pure C++17 values. |
| Accept a state | Exact ElevatorState and prior accepted report | Observed at report.time_s, with local receipt order | Reject invalid/regressing input; same-time changes require the approved project delivery profile. No physical extrapolation. |
| Account for new assignments | Core's released Request and fixed Response | Previously decided; not observed service | Add one shadow obligation once; replay never adds it again. |
| Refresh prediction workload | Raw queue, pending shadow record and received-record order | Coverage is a sender/adapter precondition, not observed per-attempt service | P-02 requires fresh, ordered single-delivery snapshots; without it the same payload cannot establish coverage. |
| Estimate motion | Static speed/acceleration, reported floor and ordered modeled endpoints | Predicted from an old integer anchor | Use the declared nominal rest-start approximation, flag unknown phase/age; never report true speed or position. |
| Estimate service | Door parameters, clamped-duration parameters, counts justified by permitted input | Parameters are facts; realized durations and anonymous-stop counts are unknown | Use Section 7's explicit nominal component accounting; no invented passenger manifest. |
| Check capacity context | Static two-dimensional limits; optional reported persons/load_kg | Aggregate observation at report time | Unknown remains unknown; current full/busy is not permanent ineligibility. |
| Compare scores | Finite nominal ETD, reported no-headroom evidence, prefix lengths and IDs | Predictions plus historical aggregate observations | P-05 selects a preferred risk pool, then ETD; all eligible cars remain available if no unmarked one exists. Unknown capacity is not empty. |
| Replay an ID | Locally retained parsed Request/assignment | Previously received/decided history | Identical assigned replay returns same Response; conflicting content fails; pending Request is not another obligation. |
| Handle pickup failure | Only a new released Request attempt reaches allocator | No parent identity or actual failure is disclosed to core | PC owns trip linkage, new ID and original clocks; do not infer relationship. |
| Handle response delivery | Core's stored assignment plus PC adapter receipt | Receipt is causally after computation; clock domains are not silently equated, and ASSIGN.time_s is not either event | Preserve final assignment across loss/delay; exact remote failure/replay integration is later work. |

All rows can be expressed using the same portable logic. The queue-coverage guarantee is an approved project operating precondition, not information secretly available to the ESP32. No component is authorized to send private lifecycle evidence to make the table work.

## 6. Commitment reconciliation without request IDs in the queue

### 6.1 What is knowable

A final Response establishes the allocator's chosen elevator for that attempt. ElevatorState establishes a floor, ordered floor queue and optional aggregate load **at its capture time**. Neither gives a Request-to-stop identity map or confirms pickup, completion or physical exit. Floor disappearance, repeated floors, aggregate persons changes and a new retry ID cannot supply that map.

**BLOCKER for exact passenger-level reconstruction:** two physical histories can produce the same permitted reports but differ in whether a pickup succeeded. No algorithm can distinguish those histories from these reports alone. Exact reconstruction is not required by the approved approximate ETD method and is not claimed.

### 6.2 One minimal model

**APPROVED (D-01 / P-02):** keep only these separate roles inside the existing AllocationEngine:

| Role | Content | Authority |
|---|---|---|
| Confirmed input | Last accepted raw report for each elevator, including its capture time and queue repetitions | A historical observation; never a claim of continuous current physical state. |
| Pending prediction | One shadow source/entry/destination/exit action sequence per issued assignment not yet absorbed by a qualifying snapshot | Hypothetical workload in local decision order, not proof of boarding. |
| Final-choice history | Parsed Request and its fixed Response, or a retained still-pending entry | Idempotent decision history, not a passenger manifest or a workload list to rescan. |
| Unresolved annotation | Coverage, freshness, phase and capacity uncertainty that cannot be established from messages | Internal diagnostic state only; no new wire fields or private trip links. |

Predict from the raw queue plus the pending shadow suffix. Add an issued attempt once, even if its floors occur elsewhere; do not merge logical requests by floor equality. A physical shared stop remains one raw queue entry. Hypothetical separate shadow visits may overestimate shared service but are not duplicate ledger insertion for the same attempt.

A qualifying snapshot replaces the raw base and absorbs that elevator's earlier shadow suffix **as a representation change for prediction only**. The remaining execution work is then represented by the snapshot, not by adding old assignment history on top of it. Keep all final choices for replay. Do not mark any passenger picked up/completed/exited, erase PC obligations or change the evaluation cohort.

Absorption may lower nominal cost because raw queue entries lack the hypothetical passenger counts carried by shadow actions. That is the explicit anonymous-service approximation in P-03, not evidence that service occurred. No perfect remaining-passenger inventory is maintained.

### 6.3 Case A: controlled integration and the required delivery convention

**APPROVED PROJECT OPERATING PRECONDITION (D-01 / P-02), not a guarantee supplied by the JSON contract:**

1. Initialize from full configuration including seed and establish readiness under the approved LLD. Obtain an initial valid ElevatorState for every elevator before the first Request.
2. RunCoordinator allows one outstanding new allocation decision. Before submitting the next Request, it validates/records the previous Response, obtains a scheduler plan and has SimulationEngine accept it. Failures retain that final assignment and stop normal progression for explicit handling.
3. After the accepted plan, capture a fresh authoritative queue snapshot for every elevator. The reported queue represents all remaining accepted executable stop work, possibly with shared stops. It must not hide other accepted commitments behind a lazy next-stop-only representation.
4. Forward this batch of existing ElevatorState records before the next Request. All allocator-visible records use ordered, single-delivery logical dispatch in a healthy session; every forwarded state is a newly captured qualifying observation, not an application replay or an old periodic snapshot buffered before plan acceptance.
5. An intentional duplicate Request is permitted for lost-Response recovery and uses its existing ID. State frames have no replay IDs: adapters must not perform application-level state replays or pass transport duplicates to observe. A broken/disconnected session has no automatic resume/replay guarantee.

These are invocation/order/completeness properties of RunCoordinator, existing adapters and ESP32AllocationHost. They add no JSON field, acknowledgement message, passenger ID, sequence number, LLD method or chosen transport protocol. They can be enforced as direct local call order. Task 8 must implement the sender/queue behavior; Task 11 must demonstrate equivalent ordered dispatch or declare the profile unsupported. Required framing, link properties, startup readiness and failure detection remain implementation work, not an invented wire design.

The adapter is responsible for admitting observe/allocate calls under this precondition; the core cannot verify snapshot freshness or sender plan acceptance from field contents alone. The core's checks can detect invalid data or timestamp regression, but not every hidden violation. No extra "qualifying" bit is passed in the external structures.

Physical execution may advance while a response is in flight. Fresh snapshots can already be delayed when received; they remain observations of their capture time. This profile does not freeze virtual time, assign zero latency, decide release timestamps or select executable stop ordering. Snapshot capture and delivery are observation-only: they must not themselves advance virtual simulation time, create physical events or change the stable A-05 exposure order of simultaneous Requests. Physical progression belongs exclusively to SimulationEngine. The delivery profile's effect on throughput and release/receipt delays must later be declared consistently for ETD and baseline comparisons.

### 6.4 Equal-time and identical snapshots

The previous draft treated equal-time identical payloads as automatically idempotent and retained the shadow suffix. Adversarial review found that this can accumulate phantom work when a legitimate new allocation shares existing stops without changing the floor queue.

**APPROVED RULE (D-01):** under P-02, each newly dispatched state is a fresh post-acceptance snapshot. Accept it and absorb shadow work even if timestamp and values equal the last report. Its coverage comes from the controlled invocation sequence, not from a guessed payload identity or a timestamp advance. No epsilon-time increment is needed.

A replayed old snapshot with identical values is indistinguishable from a fresh one using fields alone. Therefore outside the single-delivery profile this replacement is not justified. This is handled as an unsupported/unresolved session, not by pretending equality proves duplication or freshness. Exact Request replay remains independently supported by request_id.

### 6.5 Case B: stale, delayed, reordered or missing observations

| Condition | State still reliable | Recommended behavior / limitation |
|---|---|---|
| Delayed snapshot in an otherwise healthy ordered session | Capture-time queue and final choices | Accept the historical base; use the declared nominal score and age annotation. Do not extrapolate actual motion or subtract elapsed service. |
| Newer capture time followed by an older one | Last accepted newer raw report and unchanged decision ledger | Do not roll back. Flag a session/order violation and stop new choices pending compatible recovery; do not infer missing service. |
| Missing required initial report or post-acceptance refresh | Configuration, final choices and unabsorbed shadow work | Retain them, but do not claim the fresh-batch precondition is met or silently substitute empty state. Report an internal pending/error condition. |
| Equal-time changed snapshot under the healthy profile | Ordered observation sequence | Accept as a new observation. Equal timestamps do not determine physical event priority. |
| Old replay, unverified sender or unknown snapshot coverage | Received payload and final choices, but not its coverage of shadow work | Do not absorb based on maximum timestamp, timeout or floor matching. Normal profile-based allocation is unsupported until an explicitly approved alternative/recovery is used. |

No numeric stale-age limit is invented. Adapters must not conceal loss by substituting a cached record as a newly captured snapshot. There is no claim of liveness through missing reports or failed communication.

### 6.6 Case C: overlapping floors, failed pickups and comparison with observation-only

Two attempts can share one raw stop; a stop can disappear after success or failure; the same floor can be visited repeatedly. Preserve distinct IDs in decision history and exact order/repetitions in raw observations. Never use a queue set-difference as a service-event detector. The PC alone knows physical outcomes and original-trip links.

A new assignment not yet reflected in a snapshot stays in the shadow suffix. After a genuine complete post-acceptance snapshot, remove its extra prediction contribution even if it failed or shares stops: remaining work is now represented by the actual queue. That action does not assert *which* outcome occurred. Failed attempts and original clocks remain recorded on PC.

| Model | Advantage | Tradeoff / recommendation |
|---|---|---|
| Raw queue plus shadow suffix under P-02 | Accounts for issued but unreported choices without keeping historical phantom work; uses actual queue summaries once refreshed | Approved project profile; its delivery/completeness preconditions must be enforced and verified during later integration. |
| Observation-only workload | Smaller prediction state; no attempt-to-stop matching required | Can miss newly accepted unreported work and underprice a busy car. Unselected approximate alternative; changing to it requires separate owner approval and is not an automatic runtime fallback. |
| Keep every ambiguous old assignment as extra workload | Never discards assignment history from the prediction by assumption | Not recommended: double counting, phantom stops and history growth can dominate decisions. |
| Infer per-attempt success from floors/occupancy | Appears to provide precise lifecycle | Not justified by available data; not an allowed solution. |

With this strict profile, shadow work is absorbed before each next new decision. An observation-only scorer given the same complete fresh batches would then compute the same base workload; shadow bookkeeping mainly preserves the required immediate post-decision prediction update and pending-choice accounting. It does not claim an extra prediction-quality gain under that identical delivery pattern. Without that pattern, observation-only can undercount issued work.

The class contract does not guarantee P-02 for arbitrary third-party simulators. Do not claim unrestricted interoperability with every valid message history. If that operating scope is required or Tasks 8/11 cannot maintain P-02, stop the affected integration and request an explicit alternative reconciliation-policy decision. Do not silently switch to observation-only or another policy. The supplied contract's final authority is settled; this is an operational compatibility choice.

With qualifying refreshes the shadow suffix does not grow from old acknowledged workload; replay history still grows separately. Missing refreshes stop new allocation progression rather than silently accumulating indefinitely. Exact retention/resource boundaries are in Section 11.

## 7. Queue-aware conservative prediction

**APPROVED (D-02 / P-01): internal prediction rule, not PC scheduling policy.**

- Begin from the accepted observation and its explicitly stated phase/time approximation.
- Preserve the reported order for estimating known stops; do not sort it by distance, deduplicate repeated visits or reinterpret it as passenger-specific pickup/drop-off records.
- Include unrepresented modeled commitments only under Section 6's accounting convention; preserve ambiguity rather than silently dropping or double counting them.
- Predict the new Request's source and then destination after that modeled workload. This is a deliberately simple append-style approximation. Special merging with an existing stop is not selected here.
- Account for estimated motion, door service and passenger service. Stop service multiplicity that is not inferable remains unknown; one floor entry is not automatically one passenger.
- Measure the new predicted completion at destination door opening, before physical alighting ends.

For fully specified prediction inputs:

```math
\widehat D_{r,e}
=
\widehat W_e
+T_e(|f_e^{\mathrm{tail}}-s_r|)
+o_e+\widehat b_e+k_e
+T_e(|s_r-d_r|)
+o_e.
```

Here $`\widehat W_e`$ is estimated time to finish the modeled existing workload, including its necessary final service/closure; $`f_e^{\mathrm{tail}}`$ is the modeled position afterward; `o_e` and `k_e` are door-opening and door-closing times; and $`\widehat b_e`$ is estimated entry duration for one passenger. For a known stationary, doors-closed, idle start, workload is zero and the tail is that starting floor. This is not a default for every empty queue. Necessary current door/motion residuals belong in the initial-state approximation, not an unexplained extra constant.

An existing passenger's exit duration matters before subsequent movement and for capacity, even though their measured completion happened earlier. The new passenger's own destination exit duration is not added to their completion score, but remains relevant to predicted subsequent workload.

When existing stop passenger counts, current phase or occupancy cannot be inferred, the formula is conditional on declared approximation choices; it is not an exact expected finish time. No arbitrary per-stop passenger count, blanket time penalty or all-empty assumption is approved.

### 7.0 Approved nominal estimation profile

**APPROVED (D-02 / P-03/P-04):** use this reproducible nominal approximation; it is not an actual-state reconstruction.

- Use the latest accepted floor/queue for each elevator; at initialization use its known configured floor. Treat the reported integer floor as a **rest-start calculation anchor**, not as true current position or velocity. Unknown motion and door phase remain annotated.
- For each anonymous reported stop, include rest-to-rest travel plus its configured opening and closing times. Omit unobservable passenger-service multiplicity from this nominal component sum and explicitly flag it as omitted. Zero *modeled contribution* is not a claim of zero passengers, zero actual service or empty capacity. No "one passenger per floor entry" default is made.
- For each unabsorbed shadow Request, predict a separate source visit and destination visit after previous modeled work. Its one hypothetical passenger contributes one expected entry and one expected physical exit. This is conditional service of that attempt, not proof of boarding. These known fictional action counts are used once; shared-stop optimization is not attempted.
- Predict the incoming Request after this prefix with one expected entry, ending at destination door opening. Its own physical exit is excluded from its score and included only if that assignment later forms shadow prefix work for another decision.
- No automatic elapsed-time subtraction, inferred direction, velocity, residual door time, passenger weight or stale-time penalty is used. Repeated identical floor entries may incur nominal service repeatedly because the report preserves separate visits; actual phase/merging can differ.
- A reported queue can contain the current reported floor. The model may charge opening/closing again although the doors are already open. This approximation is explicit rather than hidden as actual state.

The numerical estimate is therefore a **conditional nominal ETD**, not an exact expectation or a guaranteed capacity-feasible arrival. In particular, an anonymous stop serving several passengers can be underestimated. Complete service-cost prediction cannot be derived from these fields alone; this coarse component sum is the recommended minimal approximation rather than an invented manifest or calibrated penalty.

For precision, the nominal cost of one anonymous raw-queue visit from modeled floor $`x`$ to $`y`$ is $`T_e(|x-y|)+o_e+k_e`$. The cost of a complete older shadow trip $`(s,d)`$ from a modeled tail $`x`$ is:

```math
T_e(|x-s|)+o_e+\widehat b_e+k_e
+T_e(|s-d|)+o_e+\widehat b_e+k_e.
```

The second service-duration term represents that hypothetical passenger's physical exit before later modeled work; it is not added to their own destination-completion metric. Sum these prefix components once to obtain $`\widehat W_e`$. The incoming Request then uses the earlier completion formula. Neither source nor destination is omitted when distance is zero; necessary nominal door/service components remain.

The approved common nominal scoring origin is:

```math
t_{\ast}=\max\!\left(\{t_j:j\in\mathcal H_r\}\cup\{h_e:e\in E_{obs}\}\right),
\qquad
\widehat c^{\,nom}_{r,e}=t_{\ast}+\widehat D^{\,nom}_{r,e}.
```

Here $`\mathcal H_r`$ indexes Requests already released to this core, including the current attempt; $`E_{obs}`$ contains elevators with accepted reports, $`h_e`$ are their report times and $`t_j`$ are released attempt creation times. Track this maximum incrementally; do not inspect unreleased Requests. This is a common **nominal reference label**, not actual decision time, PC receipt time or an estimate of communication delay. Restarting all workload estimates from their report anchors at that label deliberately ignores differing elapsed ages; retain $`t_{\ast}-h_e`$ as diagnostic age, not a penalty. Creation time may be older than some observed state after delayed release.

Compare residual nominal durations to avoid precision loss from adding a large common time. Use $`\widehat c^{\,nom}-t_r`$ only as the equivalent conceptual score. This defines an implementable ranking without claiming to know a hidden current clock. It does not solve evaluation-time/receipt-time mapping in LLD; later actual completions remain authoritative.

Use the required qualifying snapshots at decision boundaries under P-02 rather than inventing a universal staleness threshold. If older but valid reports are intentionally used, score all candidates with the declared nominal approximation and flag age; missing freshness cannot be renamed "accurate". Missing/corrupt initialization or broken ordering is an explicit failure, not a new eligible-floor filter.

### 7.1 Movement time and its limits

For distance $`d\ge0`$, maximum speed `v_e>0` and equal acceleration/deceleration magnitude `a_e>0`, motion **starting and ending at rest** gives:

```math
T_e(d)=
\begin{cases}
2\sqrt{d/a_e}, & 0\le d\le v_e^2/a_e,\\
d/v_e+v_e/a_e, & d>v_e^2/a_e.
\end{cases}
```

The branches agree at the threshold and `T_e(0)=0`. Units are floors, seconds and floors/second, as defined in the contract. Door times are separate. Passing a non-service floor does not create a stop.

**Independent derivation:** accelerating to speed $`v_e`$ takes $`v_e/a_e`$ seconds and distance $`v_e^2/(2a_e)`$. Equal braking consumes the same distance, so the threshold is $`v_e^2/a_e`$. Below it, peak speed is $`\sqrt{a_e d}`$ and the two acceleration phases take $`2\sqrt{d/a_e}`$. Above it, two acceleration phases plus cruise give $`2v_e/a_e+(d-v_e^2/a_e)/v_e=d/v_e+v_e/a_e`$.

Both terms have seconds as units; times are nonnegative and increasing, the boundary value is $`2v_e/a_e`$, and the first derivatives also agree at the boundary. Each intermediate *stop* ends one leg and starts another; simply applying T to total traveled distance loses acceleration and stop-service costs. For finite representable inputs, avoid overflow/underflow in squared-speed thresholds and intermediate arithmetic; a nonfinite result is an explicit resource/numeric error, not a cheap score. Exact robust arithmetic details belong to implementation.

The formula is derived from the binding acceleration/cruise/deceleration model; applying it to the first leg from an integer report is an additional approximation if motion/phase is unknown. The last floor passed is not exact position or zero velocity. Apply the approved nominal rest-anchor approximation and the capture-time/freshness rules in Sections 6 and 7.0; do not replace them with an unapproved physical extrapolation. This formula is not a selected reversal/braking/scheduling policy.

### 7.2 Passenger-service estimates

The contract uses a normal draw clamped below by a minimum, with its stated entry/exit relation. The allocator must not reproduce actual future draws using seed.

**APPROVED (D-02 / P-03), expectation estimator:** if `X` has mean $`\mu`$ and standard deviation $`\sigma`$, and minimum $`m\le\mu`$, estimate service duration by $`E[\max(m,X)]`$. For $`\sigma>0`$, with $`z=(m-\mu)/\sigma`$:

```math
\widehat b
=
\mu+(m-\mu)\Phi(z)+\sigma\phi(z).
```

Here $`\Phi`$ and $`\phi`$ are the standard normal cumulative distribution and density. For $`\sigma=0`$, use $`\widehat b=\mu`$. The estimator is approved; its exact numeric realization and special-function implementation are deferred implementation details.

This is an expectation of one service duration, not the realized sample or an exact expected total completion time. Known service multiplicities may be aggregated linearly; unknown multiplicities cannot be manufactured. Shared entry/exit timing dependence does not authorize knowledge of actual draws.

### 7.3 Relationship to actual execution

ServiceScheduler on PC may choose a different valid order. The allocator does not return its predicted route, dictate append-only execution or call scheduler methods across the contract boundary. Prediction can under- or overestimate actual completion; append-style prediction is not a proven upper bound, especially with new future demand, full pickups or phase uncertainty.

Different prediction errors across elevators can reverse the ranking. A changed actual order or new report should update prediction inputs without overwriting final assignments or creating physical truth. Later comparison must use a common PC scheduling policy and disclosed timing conditions.

## 8. Capacity, uncertainty and deterministic handling

### 8.1 Capacity alternatives and adopted evidence-based preference

**APPROVED (D-03 / P-05).** Capacity-neutral ranking can repeatedly select a full car although another elevator is available. The owner adopted the narrow deterministic adverse-evidence preference, with ETD remaining the ranking inside the preferred pool.

| Approach | Benefit | Limitation / selection |
|---|---|---|
| Capacity-neutral ETD | Pure nominal time ordering; no guessed weights or failure penalties | Can repeat a known-full failed pickup. Keep as the comparison alternative, not the recommended capacity rule. |
| Narrow adverse-evidence preference, then ETD | Uses actual reported no-headroom evidence without arbitrary seconds; improves the no-prior-unload-opportunity counterexample | Adopted explicitly in D-03. Can favor a slower car; it is not implied merely by the ETD family. |
| Capacity only classifies uncertainty or breaks exact ETD ties | Smaller effect on time ranking | Does not fix repeated full-car selection when that car has a strictly lower ETD score. |
| Fail whenever future capacity is uncertain | Avoids claiming a reliable capacity estimate | Excessively rejects normal inputs with optional observations/unknown weight. Not recommended; failure is reserved for broken prerequisites or invalid calculations. |

Define an observed no-headroom flag:

```math
\mathrm{FullObs}_e=
[\mathrm{persons}_e\text{ reported}\land\mathrm{persons}_e\ge K_e]
\lor
[\mathrm{load}_e\text{ reported}\land\mathrm{load}_e\ge M_e],
```

where $`K_e`$ is max_persons and $`M_e`$ is max_weight_kg. This uses the last accepted report, not current hidden occupancy. A missing dimension is unknown; an absent comparison is not affirmative evidence of fullness. Missing both dimensions produces no adverse evidence, **not** a conclusion of spare capacity. Impossible aggregates are a consistency error, not silently clamped.

Define a coarse prior-service-opportunity flag $`U_e`$ to be true when the modeled prefix before the incoming source contains at least one raw stop or shadow trip. In this append predictor that is $`q_e+p_e>0`$. A stop can permit unloading, but it does not prove it; no passenger identity is inferred. A raw stop at the same floor or a hypothetical shadow destination is only an opportunity within this model.

Set the adverse-risk marker and preferred pool to:

```math
R_e=
\begin{cases}
1,&\mathrm{FullObs}_e\land\neg U_e,\\
0,&\text{otherwise},
\end{cases}
\qquad
E_r^{pref}=
\begin{cases}
\{e\in E_r:R_e=0\},&\text{if nonempty},\\
E_r,&\text{otherwise}.
\end{cases}
```

Choose minimum nominal ETD within $`E_r^{pref}`$, then exact-score ID tie-break. All structurally eligible elevators remain valid candidates; a marked car can still be chosen when no unmarked one exists. A full car with modeled prior stops is not demoted merely for current fullness because it may unload before pickup.

This is an **approved project preference before ETD**, not a fabricated estimate of retry delay, a proven capacity check, or an unchanged strict ETD argmin across the entire fleet. It can prefer an unknown-load car to a reported-full one without asserting that the unknown car is empty. A full car with no reported prior stop could physically be finishing an unobserved exit and become available shortly; the preference may then be unnecessarily conservative. Conversely a busy full car may never unload as hoped. These limitations are explicitly accepted modeling tradeoffs under D-03, not guarantees of later effectiveness.

Unknown new passenger weight prevents guaranteed kilogram feasibility even when some headroom is observed. The engine enforces both actual capacity limits and physical exit-based release. No invented weight, capacity reservation, hidden failure history or logical-trip ID enters the allocator.

For the approved nearest-eligible-source baseline, keep its original full candidate pool and distance score; do not silently apply the capacity preference to redefine that baseline. The comparison must disclose that approved ETD has this capacity policy as well as a different time predictor. Session, input, assignment and duplicate rules are otherwise common.

### 8.2 Deterministic observation, request and score rules

**APPROVED (D-01/D-02/D-04/D-05 and corresponding P rules):**

| Situation | Recommended rule | Meaning / limit |
|---|---|---|
| Valid newer capture-time report | Replace raw base and absorb the shadow suffix under P-02 | Observation at capture time, not proof of current position or successful service. |
| Equal-time changed or identical fresh report | Accept each logical fresh snapshot under P-02 | Do not infer identity from equality. Single-delivery dispatch is an adapter precondition, not a new field. |
| Older timestamp, invalid record or contradictory physical aggregate | Keep the prior raw record for diagnosis, flag error and stop new choices pending recovery | No rollback, silent repair, guessed healthy status or continuing on a failed session as if valid. |
| Stale but valid delayed report | Use nominal anchors and retain age/phase uncertainty | No invented time penalty, velocity, door phase, timeout or clock freeze. |
| Missing persons/load_kg | Preserve each unknown and use P-05's evidence rule | Unknown is not zero and is not a reason to silently exclude the candidate. |
| Exactly equal finite ETD inside preferred pool | Fixed unsigned UTF-8 byte ordering of exact elevator IDs | No locale or random tie-break; this is separate from the requests.csv comparator. |
| Unequal finite near-tie | Compare computed values normally; normalize signed zero for equality | No epsilon. Cross-toolchain math differences can perturb near-ties and need later validation. |
| Identical Request replay | Return stored final Response once assigned, with no extra shadow entry; otherwise retain/re-evaluate that same unassigned Request | Compare parsed domain fields, not incidental JSON numeric spelling. |
| Same ID, different parsed fields | Explicit conflict; preserve prior pending/final record | Never overwrite a final assignment or create another passenger. |
| New unique retry ID | Handle a new attempt, not an inferred parent link | PC owns the original passenger and clock. |
| No endpoint-eligible elevator | Explicit input/feasibility error, no Response with a guessed ID | The request/report remains visible under policy-independent validation/evaluation rules. |
| Any required candidate score is invalid/nonfinite or coverage is unsupported | Explicit unresolved/error; do not drop that candidate, invent infinity, or switch algorithms | Valid pending Request remains on PC. Uncertain but finite nominal estimates are handled by the declared approximation. |
| Insufficient storage | Fail before fixing a new assignment | No silent eviction, truncation or changing an earlier choice. |

### 8.3 Response, errors and fallback

**APPROVED (D-05 / P-07):** no automatic nearest-source fallback. Routine unknown phase/occupancy is covered by the approved nominal/evidence rules; malformed input, broken delivery/completeness, unsupported numbers or exhausted resources cause explicit failure instead of a hidden algorithm switch.

Before returning a new Response, reserve storage and store its Request, fixed choice and one shadow commitment as one local logical operation. A failure must not leave an orphan shadow entry or an untracked final choice. The C++ container/error representation is a **DEFERRED IMPLEMENTATION DETAIL**, not a change to this invariant.

A lost/delayed Response does not revoke its allocation. Intentional replay of the same Request ID returns that fixed choice. The PC retains the pending Request, validates a received Response and preserves the assignment through any plan rejection. It must not silently switch to another elevator or local allocator after a timeout.

Local Result handling exists in the approved LLD. ESP32 readiness, fault observability, bounded waiting and compatible reconnect/recovery remain **DEFERRED IMPLEMENTATION DETAIL** in Tasks 8/11, with the design-level rule "no new allocation while the profile is unsupported". No JSON error message, acknowledgement field, deadline, release delay or virtual-time convention is introduced.

## 9. Final per-attempt allocations and retries

Each valid allocation remains final for that Request attempt. A later state report, prediction error, scheduling rejection or tie-breaking change cannot silently reassign it. Plan application failures preserve the PC's recorded service obligation and must be reported as in the approved LLD.

A full-elevator failed pickup produces a new Request ID through RunCoordinator. TripRegistry links it internally to the original logical passenger and original call time. The allocator sees a new released attempt, not its private parent identity. It must not infer that relationship from timestamps, endpoint equality, ID formatting or seed.

A historical final-choice record remains when a new retry appears, but under P-02 it is not added as extra workload after a qualifying queue refresh. Do not count those records as independent original passengers in evaluation, or claim both remain physically aboard. Outside the required delivery profile, coverage remains unresolved; neither endless duplicate workload nor silent deletion is a justified reconciliation rule.

A-01 through A-05 remain unchanged: one ordinary same-elevator passenger with intermediate stops; final ordinary/per-attempt assignment; fixed original cohort and continued service; destination measurement distinct from physical exit; stable equal-time exposure. All additional recovery, ordering and latency conventions remain open where not fixed by the final contract.

ASSIGN.time_s remains attempt creation time, not actual decision/receipt time. Time-bounded evaluation uses actual internally observed evidence timing. The allocator never receives that evaluation evidence. No parent field, route field, new JSON message, CSV column, STOP event or alternative output file is introduced. C-02 and C-03 remain **unresolved Task 10 output-compatibility dependencies**; prediction records do not solve them.

## 10. Consolidated high-level pseudocode

**APPROVED CONCEPTUAL ALGORITHM:** this specifies the adopted D-01 through D-05 / P-01 through P-08 rules, not implemented C++. Validating capture-after-plan and single-delivery are sender/adapter responsibilities; no hidden queue-coverage token is given to the core.

```text
INITIALIZE(configuration):
    validate/store full configuration including seed; do not predict future demand
    prepare per-elevator service estimates and empty shadow state
    require readiness and an initial valid report per elevator before new choices
    retain final-choice history for this run once decisions begin

ON_STATE(report):
    validate fields and physical consistency
    if capture time regresses for this elevator:
        retain previous raw report for diagnosis
        report profile violation; do not make new choices
    else:
        under the healthy-session precondition, treat this as a fresh snapshot
        replace raw state even if time and payload equal the previous state
        absorb that elevator's shadow suffix for prediction only
        mark this elevator refreshed since the last new choice
        never infer attempt pickup, completion or exit

ALLOCATE(released_request):
    require initialized core and validate the parsed Request
    if request_id has different retained fields:
        return explicit conflict
    if request_id already has a final choice:
        return that same Response, without appending work or resetting refresh flags
    require healthy profile and all-elevator refresh flags for a new choice
    candidates = elevators serving both endpoints
    if candidates is empty:
        return explicit internal failure; PC retains report/cohort evidence

    for each candidate, streaming over its own queue and shadow suffix:
        calculate declared finite nominal completion duration
        record unknown motion, dwell, occupancy and observation age
        risk = observed_no_headroom AND no_modeled_prior_service_opportunity
        retain best candidate by (risk, nominal_duration, exact_ID_byte_order)
    if any required state or candidate calculation is invalid:
        fail explicitly; do not silently drop that candidate or switch to baseline

    reserve exact replay-ledger and shadow storage
    store one final Request/Response and one shadow commitment together
    clear refresh flags for all elevators
    return only the existing Response fields
```

Refresh flags are internal bookkeeping over received existing records, not JSON fields or proof of sender honesty. They can check that a report for each elevator was dispatched since the last new choice; they cannot certify snapshot capture order, completeness or absence of replay. Require P-02 rather than concealing that limitation behind the word "validate".

The tuple implements the preferred-pool rule: if any risk-0 candidate exists it wins over risk-1 candidates; within one class compare ETD, and use IDs only on equal computed scores. If all candidates have risk 1, choose their minimum ETD rather than eliminating the entire fleet. The risk preference is explicitly owner-approved in D-03; it is not applied to the comparison baseline.

A pending, unassigned Request may be re-evaluated after new information without creating another passenger or changing a final assignment. A failure before storing a choice must leave no orphan shadow record. A failure after storing it preserves/replays that choice.

Baseline execution shares validation, session, duplicate and final-assignment invariants but chooses by source distance over all structurally eligible elevators. It does not inherit the ETD capacity-risk preference or become a runtime fallback. PC service scheduling, physical capacity and actual timestamps remain outside both allocation algorithms.

## 11. Complexity and ESP32 practicality

Let:

- $`E`$ be fleet size.
- $`q_e`$ be accepted raw queue length for elevator $`e`$, including repetitions; $`Q=\max_e q_e`$.
- $`P=\sum_e p_e`$ be total **unabsorbed shadow Request records** examined for a decision. Replay-ledger history is not included in this active prediction scan.
- $`D`$ be retained Request/Response replay entries, including any retained pending-ID records. For exact replay of all prior IDs in a finite run, $`D`$ grows with the number of seen distinct attempts, including full-pickup retries.
- $`F`$ be configuration/floor-index storage. ID lengths and numeric representation sizes are additional real costs.

**Prediction and candidate-scan cost:**

```math
O\!\left(E+\sum_e q_e+P\right)
\subseteq O\!\left(E(1+Q)+P\right).
```

The older $`O(EQ+P)`$ shorthand omits fleet iteration when $`Q=0`$; use the expression above. It requires a single pass per queue and shadow suffix, no full-history scan inside a candidate loop, and no route-insertion search. Grouping shadow work once costs $`O(E+P)`$; per-elevator storage avoids that regrouping. A nested scan of every shadow record for every elevator would instead add $`O(EP)`$.

**Lookup costs are separate assumptions.** With expected constant-time hash lookup for IDs and floor membership, the displayed bound describes expected per-allocation work under fixed-size key arithmetic. This is not a collision-independent worst-case guarantee. Ordered replay maps add $`O(\log(D+1))`$ comparisons; sorted explicit floor lists add up to $`O(E\log(L+1))`$ membership work for maximum list length $`L`$. Strings and arbitrarily large contract numbers are not unit-cost in reality. Retain only one best candidate while scanning; no $`O(E\log E)`$ full-score sort is needed.

Clamped service expectation can be precomputed per elevator at configuration time. Each leg then uses bounded arithmetic/square-root work at the selected numeric precision. No Monte Carlo, generator calls, hidden future demand or exponential ambiguity search is present. Numerical overflow or unsupported representation is explicit failure.

**State updates:** accepting/validating one fresh report costs $`O(q_e^{old}+q_e^{new}+p_e)`$ in a simple implementation, including replacing queue storage and releasing absorbed shadow work; none of that proves passenger completion. There is no field-based state replay detector under P-02; the adapter must supply single-delivery logical dispatch. Timestamp/ID lookups and input validation costs are additional as stated above.

| Resource category | Conditional cost / limitation |
|---|---|
| Persistent prediction state | $`O(E+\sum_e q_e+P)`$, separate from static configuration and replay ledger. |
| Persistent whole core state | $`O(F+E+\sum_e q_e+P+D)`$ under bounded-size values. |
| Temporary scoring memory | Constant scalar accumulator/tail position per candidate can stream over stored queues/suffixes; no full history copy is required. A copied single-candidate work buffer would instead need $`O(Q+\max_e p_e)`$. |
| Duplicate-request history | Exact full-run replay requires $`O(D)`$ storage, even after shadow work is absorbed. Keeping only hashes is insufficient for guaranteed conflict detection. |
| Outside allocation_core | JSON/CSV parsing, encoding, transport buffering, PC simulation, GUI and event evidence have their own costs; they are not included in the allocation bound. |

**APPROVED (D-05 / P-08), resource policy:** retain complete parsed Request and final Response entries for a finite supported run, with an explicit internal memory/entry budget to be verified for the selected board before supported execution. Do not silently evict old IDs or final choices. If capacity cannot be reserved for a new entry, return explicit resource failure before fixing that new assignment. The budget is a platform resource limit, not the actual future scenario length and not a new SimulationConfig field. The PC may validate scenario support privately, but must not send actual future demand/count as allocator knowledge.

Under the approved healthy-session profile, $`P\le1`$: one newly fixed choice can add one shadow record; every required refresh is consumed before a second new choice, while Request replay adds none. At the next new decision $`P=0`$. Missing refreshes prevent another new choice, and identical *fresh* snapshots absorb work normally. This bound is conditional on P-02, not a property promised by the class contract alone. The active model can use one pending record/reference to replay history rather than a new queue framework. Full history still has $`D`$ growing with distinct attempts/retries, so an unlimited-run memory guarantee is false. Resource failure cannot erase cohort members or imply complete service.

All prediction/ranking and replay rules use portable C++17 values, without Qt, ESP-IDF, FreeRTOS, sockets, file access or platform clocks. LocalAllocationAdapter and ESP32AllocationHost invoke the same core behavior. Transport ordering/readiness is enforced outside the core; it cannot become a hidden alternate allocator.

The approved PC GUI direction remains Qt 6 Widgets with QGraphicsView, and hardware deployment remains ESP-IDF with C++. Neither dependency enters the allocation core. Different math-library results are not permission to waive the same-behavior requirement: later local/ESP32 verification must establish the same choice for identical declared inputs and numeric conventions, including near-tie cases. Exact numeric realization is deferred, not silently assumed compatible because both targets compile C++17.

Prefer pre-reserved reusable containers and configuration-time service estimates over per-candidate cloning or repeated dynamic allocations. Board/SDK/compiler/math-library compatibility, stack/heap peak, resource error observability and allocation latency still require later measurement. No ESP32 memory or timing target has been achieved or invented.

## 12. Reviewed illustrative decisions

**Invented example assumptions, not universal defaults or additional contract requirements:** all relevant endpoints are served, sufficient capacity is stipulated, the evaluated motion segments begin/end at rest, and doors are closed at the stated starting instant. Door opening/closing each take 1 second. Passenger entry and exit each take 1 second, represented by mean 1, standard deviation 0 and an allowed minimum. The examples ignore no extra residual phase because it is expressly absent here. Displayed values are residual service times at one common decision reference, not a project-wide zero-latency convention.

For these examples only, use the approved append-style predictor. Existing stop passenger multiplicity is stipulated, not inferred from queue entries.

### 12.1 Nearer elevator with an existing commitment

New Request: source 5, destination 0. Elevator A is stationary at 4 with one existing passenger to deliver at 10; elevator B is stationary and idle at 0. Both have maximum speed 1 and acceleration 1.

| Stipulated reference component | A | B |
|---|---:|---:|
| Existing trip 4 to 10 | 7 | 0 |
| Existing destination opening, physical exit, closing | 3 | 0 |
| Tail to new source 5 | 6 | 6 |
| New source opening, entry, closing | 3 | 3 |
| New trip 5 to 0 | 6 | 6 |
| New destination opening | 1 | 1 |
| **Reference new completion duration** | **26** | **16** |

The baseline chooses A because source distances are 1 versus 5. The fully stipulated reference predicts B. Under the approved runtime nominal profile, that anonymous existing stop has no observable per-passenger service count: its one second of exit service is omitted and flagged, giving A a nominal score of 25 versus B's 16. Both calculations choose B, but 26 is not falsely presented as recoverable from the raw queue alone. The reference trace remains useful for checking the physical-component arithmetic; it supplies no privileged passenger identity to the allocator. Neither value proves realized performance under an unspecified actual scheduler.

### 12.2 Destination and speed change the decision

A is stationary/idle at source floor 2, with maximum speed 1 and acceleration 1. B is stationary/idle at 0, with maximum speed 2 and acceleration 2.

| New destination | A: travel to source + source service + trip + destination opening | B: same components | Principal prediction |
|---|---|---|---|
| 10 | `0+3+9+1=13` | `2+3+5+1=11` | B |
| 3 | `0+3+2+1=6` | $`2+3+\sqrt{2}+1\approx7.414`$ | A |

The baseline chooses A for both because it is at the source. Considering destination travel makes the faster, more distant B preferable for the longer trip. The new passenger's own physical exit is excluded from these completion durations.

### 12.3 Checked capacity-preference decisions (approved design, not executed outcomes)

Use the same invented speed/acceleration, door and one-person service values as the first example, with no other shadow work. These are nominal calculations from stipulated reports, not actual pickup outcomes or evidence that every full car can unload.

| Case | Nominal ETD inputs / scores | Risk markers | Approved-rule choice and limit |
|---|---|---|---|
| Full A at source 0, empty queue; B at 3 with no positive fullness evidence; Request 0 to 1 | A: `0+3+2+1=6`; B: `4+3+2+1=10` | A=1, B=0 | Prefer B despite larger ETD; neutral ETD would choose A. This mitigates the repeat-full/no-prior-stop pattern, not every capacity failure. |
| Full A at 0 with prior raw stop [1]; B at 8 idle; Request 2 to 3 | A: `2+2+2+3+2+1=12`; B: `7+3+2+1=13` | Both 0: A has a possible prior service opportunity | A may win. The stop does not prove unloading; no currently full car is automatically ruled out. |
| Both dimensions absent for both cars in the first row | Same nominal 6 versus 10 | Both 0 | A wins; unmarked means no adverse evidence, not empty capacity. |
| A reports full persons but no load, or full load but no persons; no prefix | First-row scores | A remains 1 from the one observed adverse dimension | Missing the other dimension does not erase adverse evidence or create a guessed passenger weight. |
| Both cars have observed no headroom and no prefix | Same nominal 6 versus 10 | Both 1 | Choose A by ETD; do not declare the structural candidate set empty. Eventual success is not guaranteed. |

For a new unique retry ID under unchanged first-row reports, the same deterministic preference selects B without knowing that it is a retry. If both reports remain unmarked but actually full, or a marked car has a modeled earlier stop that never frees capacity, repeated failures can still occur. Original-trip linkage and actual completion remain PC responsibilities.

## 13. Structured edge-case and counterexample review

These are manual design traces under the **owner-approved project rules**, not executed simulator tests. "Determined" means determined by those design rules, not guaranteed physical service or an additional promise in the class contract.

| # | Case / known information | Needed internal state and expected behavior | Status / remaining dependency |
|---|---|---|---|
| 1 | One elevator, one valid Request; known stationary closed-door start | Config and initial raw report; append source/target and calculate ETD; choose the sole eligible elevator. | Determined nominal choice; actual duration/capacity remain physical outcomes. |
| 2 | Two idle elevators, identical speeds/services, different source distances | Raw anchors and endpoint eligibility; smaller source travel time gives smaller ETD if destination leg is identical. | Determined under example conditions; ties use P-06. |
| 3 | Two different speeds | Source and destination plus per-elevator motion parameters; use both travel legs. | Checked Example 12.2 chooses B for destination 10, A for 3. |
| 4 | Nearby long queue versus farther idle | Raw ordered queue and shadow suffix; include existing workload rather than distance alone. | Example 12.1: B wins in both the 26-second stipulated trace and 25-second nominal variant. |
| 5 | Elevator actually moving toward source; only last-passed floor reported | Nominal anchor and phase flag; do not infer speed/direction from privileged simulation state. | Nominal choice determined by P-03; it may miss a beneficial approaching car. Exact arrival is unobservable. |
| 6 | Elevator actually moving away | Same permitted inputs can resemble case 5; no sign/direction field is invented. | Nominal estimates can rank this car too favorably; the approved approximation remains in force; a material future refinement requires separate approval. |
| 7 | Full elevator with a possible earlier drop-off | Keep raw capacity evidence and prior-prefix-stop opportunity; do not infer which passenger leaves. | Under approved P-05, full with a modeled earlier stop is unmarked, so ETD may select it. Actual capacity is still uncertain. |
| 8 | persons/load_kg missing independently | Missing comparisons supply no positive fullness evidence; a reported full dimension can still mark risk. | Missing both leaves the candidate unmarked, not proven empty. No weight guess, infinite penalty or guaranteed boarding. |
| 9 | R1 and R2 both involve floor 5, same elevator | Retain two fixed choices; shadow each once; raw shared stop is one queue entry, not proof of two pickups. | Absorb only under P-02. Unknown raw service counts remain omitted/flagged under P-03. |
| 10 | Full pickup failed; R3 is a new retry ID | PC links original trip; allocator handles R3 as a distinct attempt. Raw snapshot can replace workload without declaring R1 successful. | No parent inference. Original objective clock and one-person cohort membership stay on PC. Retry timing remains later work. |
| 11 | Two Requests share time_s | Canonical A-05 exposure; first final choice and shadow state exist before processing the second. | P-02 delivery can make a new snapshot visible first; same-time ordering/latency must be declared, not assumed zero. |
| 12 | Newer report time 20 arrives before older time 18 | Keep accepted time-20 raw state; never roll back or infer missed service. | Approved regression handling signals an ordered-profile violation; no normal allocation until compatible recovery. |
| 13 | Identical replay of assigned Request | Replay ledger stores parsed Request/fixed Response; return that Response with zero new shadow work. | Determined under P-06 and available full-run replay storage. |
| 14 | Same ID, changed destination/time/source | Compare parsed fields and preserve prior assignment; explicit conflict. | Determined under P-06; no overwrite, second passenger or replacement Response. |
| 15 | No elevator serves both endpoints | Static service sets and Request; no valid Response elevator exists. | Explicit input/feasibility failure; keep report/cohort evidence under policy-independent validation rules. |
| 16 | R1 predicted stops overlap raw [0,5]; one floor later disappears | Raw report alone cannot identify attempt or outcome. Never infer pickup/drop-off from set difference. | P-02 permits replacing workload summary, not lifecycle proof; without it return unresolved coverage. |
| 17 | A new allocation is not yet in the PC execution queue | Maintain its one shadow record until an accepted plan and qualifying snapshot; block next submission under approved P-02. | No absorption of a prematurely generated report; plan-application failure preserves the final allocation. |
| 18 | Same-time identical raw snapshot after new shadow work | Under controlled P-02 it is a fresh post-acceptance observation: absorb prediction work and preserve final choices. | Outside single-delivery dispatch it is indistinguishable from replay; profile unsupported. No epsilon-time advance or guessed identity. |
| 19 | Response delayed/lost | Stored fixed Response and one PC pending Request; any replay uses same ID/choice. | Remote error/recovery and measured latency remain Task 11/8 details; no silent fallback/reassignment. |
| 20 | Full short-ETD car with no prior modeled stop, and an unmarked alternative | Approved P-05 prefers the alternative even if slower; full car remains usable if all candidates are marked. | This mitigates the neutral-policy counterexample, not every repeated failure. Full with possible earlier unload or hidden unknown fullness can still fail repeatedly. |

**Global-objective counterexample:** suppose two choices produce new-passenger durations 30 versus 40, but an existing passenger's realized durations are 100 versus 70. A new-passenger-only ranking prefers 30, while sums are 130 versus 110. These are stipulated retrospective outcomes, not inputs to the live allocator. They show why ETD remains a heuristic and why future evaluation must retain the original fixed cohort.

**Observability counterexample:** queue [5,9] becomes [9], with no per-attempt identity or measured outcome. One possible execution boarded the waiting passenger; another visited full and failed to board. The same report change cannot prove which occurred. Likewise queue [5] may represent several logical obligations. Snapshot completeness can support workload replacement without resolving either passenger history.

## 14. Approved owner-decision register and later implementation dependencies

**APPROVED:** the owner explicitly approved D-01 through D-05 and all corresponding P-01 through P-08 rules in the final Task 5 instruction. The D labels in this section identify this Task 5 register; they do not rewrite the separate historical register in DECISIONS.md. These are project decisions, not additional official-PDF requirements or promises made by the final class contract.

| Decision | Adopted rule | Preserved limitations / unselected alternatives | Status | Later implementation |
|---|---|---|---|---|
| D-01: prediction coverage (P-02) | Fresh complete snapshots after PC plan acceptance, one new decision in flight, ordered single-delivery state dispatch; absorb shadow work even for identical fresh snapshots | Core cannot establish freshness/completeness from fields alone. Observation-only is not selected; a different policy needs separate approval if this operating precondition cannot be maintained. No unrestricted third-party-delivery compatibility claim. | APPROVED PROJECT OPERATING PRECONDITION | Task 8 sender/scheduler-state exposure and Task 11 adapters/session enforcement and verification. |
| D-02: nominal estimator and time label (P-01/P-03/P-04) | Preserve raw order; append modeled unrepresented/new work; nominal rest-start anchors, door costs, expected known one-person service; flag omitted anonymous service and use the common causal nominal reference | Unknown phase/dwell/age remains uncertain. No exact physical reconstruction, upper bound, true decision-time claim or selected executable schedule. | APPROVED | Tasks 6-8 numeric/scenario implementation and Task 11 input timing verification. Actual latency/receipt/virtual-time mapping remains separate. |
| D-03: capacity-risk preference (P-05) | Prefer unmarked candidates over reported-no-headroom/no-prior-opportunity candidates, then minimum ETD; if all are marked use the full eligible set | Can choose a slower car. Missing dimensions stay unknown, prior stops do not prove unloading and weight feasibility is not guaranteed. The baseline does not inherit this rule. Effectiveness needs actual later evaluation. | APPROVED | Task 8 core/engine integration and comparative evaluation; same behavior on Task 11. |
| D-04: replay and deterministic comparisons (P-06) | Exact parsed-field replay/conflict checks; fixed per-attempt choice, no extra shadow insertion, normal finite-value comparisons and exact-score unsigned UTF-8 ID tie-break | No arbitrary epsilon. Numeric representations, parser/container details and local/ESP32 near-tie conformance still require implementation and verification. | APPROVED | Task 8 portable core and Task 11 cross-toolchain verification. |
| D-05: failure and finite-run resources (P-07/P-08) | Explicit failure on invalid input, broken prerequisites, unsupported/nonfinite scoring, conflicting IDs or storage limits; no baseline fallback; full-run replay history with admission before fixing a new choice | No guessed Response/ID, silent request removal/history eviction, orphan shadow record or reassignment after plan failure. Finite resource support is not an unlimited-run guarantee. No automatic healthy-session recovery. | APPROVED | Task 8 resource/error integration and Task 11 compatible readiness, fault observability and recovery. |

**DEFERRED IMPLEMENTATION DETAIL:** exact board/toolchain, containers, numeric types/CDF realization, finite-run memory/entry budgets, framing, BLE/WiFi selection, readiness/error observability and actual release/receipt/virtual-time mapping. Concrete mechanisms remain for the relevant later tasks; design approval does not verify them or permit incompatible JSON/CSV changes.

**BLOCKER FOR AFFECTED INTEGRATION:** if Task 8 or Task 11 cannot maintain the approved delivery/completeness/single-delivery profile, stop that integration and request an explicit alternative reconciliation-policy decision. Do not assume the profile from queue contents, silently switch to observation-only, resume a broken session as healthy or introduce private outcomes/new wire fields to repair it. Exact passenger reconstruction remains unobservable and is not needed by the approved heuristic.

C-02 and C-03 remain **unresolved Task 10 output-compatibility dependencies**. Every-stop/failed/incomplete evidence and original clocks remain on PC; no output solution, extra event or Task 10 completion is implied.

## 15. Adversarial self-review, verification and final gate

| Challenge | What breaks / consolidated response |
|---|---|
| Phantom commitments after shared stops | Historical assignments cannot be re-added forever. P-02 replaces prediction representation with a fresh complete queue; history stays only for final-choice replay. |
| Identical same-time snapshots | Payload equality cannot distinguish replay from genuine freshness. Single-delivery dispatch supplies the precondition; the core accepts each fresh invocation instead of retaining phantom shadow work. Outside that profile there is no inferred identity. |
| Two attempts served by one stop | Raw queue is not a manifest. Preserve two final IDs but charge the raw stop once after refresh; unknown service multiplicity stays omitted/flagged. |
| Repeated full pickups | Capacity-neutral ETD has a concrete counterexample. Narrow risk preference mitigates the no-prior-opportunity case, but a raw stop might not unload and unknown load may still be full. No liveness or fairness guarantee follows. |
| Reordered/stale/missing snapshots | Queue values remain historical. Detected regression or unmet refresh gate prevents new choices; no physical extrapolation or hidden cached-snapshot substitution. |
| Lost/delayed Response or plan rejection | Fixed choice remains in history and PC pending evidence. Replay does not allocate again; no next new choice before compatible handling/refresh. |
| Inconsistent clock assumptions | Common label uses released/received timestamps only. It is not physical current time, actual computation time or PC receipt time; no zero latency or freeze is chosen. |
| Long runs / memory growth | Healthy-session shadow suffix is bounded, but full replay history grows with distinct attempts. Resource admission/failure prevents silent eviction; no unlimited-run memory guarantee. |
| Local versus ESP32 near-tie divergence | Same source/inputs are necessary but not sufficient for bit-identical math. Specify numeric conventions and verify later; do not invent epsilon or benchmark evidence. |
| Incorrect destination estimates | Score ends at destination door opening, not own exit completion. Unknown phase/dwell, scheduler reorderings and capacity failures can reverse rankings; predictions remain approximate. |
| Hidden-information temptation | No private trip identity, actual failure outcome, future rows, generator state or seed-based reconstruction is used. Internal flags record received-message history only. |

**Independent review:** algorithm rules/pseudocode, HLD/LLD ownership, final contract and ESP32 resource considerations were reviewed separately. No new classes, transport protocol or executable scheduling policy were introduced. D-01 through D-05 / P-01 through P-08 are explicitly owner-approved. Unverified implementation and hardware behavior remain separate from that approval.

The original numerical reference traces are preserved, including 26 versus 16 and the distinct nominal 25 versus 16 interpretation. Movement, clamped service expectation and new capacity-preference counterexamples are arithmetic/manual design checks; they are not simulator runs, benchmarks, compiled tests or execution of Task 9. Static Markdown/link/table/math/whitespace and final Git-scope checks are reported in the handoff with renderer limitations.

**Design approval recorded:** the owner approved the complete Task 5 algorithmic design, including D-01 through D-05 and their stated qualifications. Final documentation consistency and static verification support that closure; they are not proof of global optimality, unrestricted third-party interoperability or tested implementation/hardware performance. The approved operating precondition remains mandatory during later integration.

**Task 5 is complete at the algorithmic design/documentation level. Task 6 has not started.** Physical truth, executable scheduling, original passenger identity/clocks, the final external contract and restricted-source handling remain unchanged. Git publication is a separate authorization from design approval.
