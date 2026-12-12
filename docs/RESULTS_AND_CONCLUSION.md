# Results and conclusion

The simulator assigns an elevator as each origin–destination request is released. Its objective is to minimize the sum of the times from each original passenger's call until the car reaches the destination and its doors open for alighting. A retry preserves the original clock. An unfinished cohort has no complete score. [Problem definition](OPTIMIZATION_PROBLEM.md)

## What the simulation showed

Queue-aware estimated time to destination (ETD) considers reported stops, outstanding work, travel and door times, and observed capacity risk. Nearest-source chooses an eligible car by its distance from the pickup floor. ETD can therefore prefer a farther car that is likely to deliver the passenger sooner. Both policies operate online, without access to future demand. [Allocation method](ALLOCATION_METHOD.md)

Both policies served the same 20 original passengers with the same service draws, PC scheduler and [example configuration](../examples/simulation-config.example.json). Requests arrived over a 30-second generation horizon, with seed 73129 and 70 kg per passenger. [Simulation evidence](TASK8_IMPLEMENTATION_PLAN.md)

| Local policy | Completed / original | Stops | Failed pickups | Total call-to-destination time (s) |
|---|---:|---:|---:|---:|
| Queue-aware ETD | 20 / 20 | 40 | 0 | 1,224.580 |
| Nearest-source | 20 / 20 | 40 | 0 | 1,451.857 |

ETD saved **227.277 passenger-seconds (15.65%)** on this scenario with the same number of stops. The audit also found lower ETD totals for a simultaneous burst, a longer release horizon and a larger short burst at the same seed. A separate infeasible cohort completed under neither policy. These comparisons do not establish a general win rate. [Paired runs and hardware verification](FINAL_TEST_REPORT.md)

## What ran end to end

The class-agreed JSON describes the building and elevators. The PC now accepts timed requests from the seeded generator or an external CSV. The shared C++17 allocator sees each released call and selects a car. The PC orders and executes stops, owns virtual time and records service. The Qt GUI displays car movement, doors, occupancy and passenger outcomes, with side-by-side local comparison and live remote operation. Export writes assignment, pickup and drop-off records for fully representable completed runs. Failed pickups, retries or unfinished service can prevent truthful export under the class contract (C-02/C-03). [Architecture](HLD.md) · [Request inputs](REQUEST_GENERATOR.md) · [GUI](GUI_USER_GUIDE.md) · [CSV scope](OUTPUT_CSV.md)

The physical ESP32-S3 ran the shared allocator over Wi-Fi/TCP. Both eight-passenger CLI runs completed 8/8. Replaying the captured inputs on the PC reproduced all eight board choices. An earlier physical GUI run completed 1/1. A deliberate board reset produced an explicit failure without local fallback. Separate Windows regression builds passed all 22 headless and all 24 Qt-enabled CTest entries. [Physical closure and measurements](TASK11E_CLOSURE.md) · [GUI hardware evidence](TASK11_IMPLEMENTATION_PLAN.md#physical-validation)

Across eight requests in the captured run, wireless round-trip latency measured at the PC had a median of **20.730 ms** and a range of **18.008–28.514 ms**. That campaign did not isolate allocator computation time. A separate instrumented run observed just **480 bytes** of minimum remaining main-task stack on an 8,192-byte stack. Recheck that margin under heavier workloads or SDK changes before extending deployment. These measurements characterize the tested board, workload and network. [Measurement methods and limits](TASK11E_CLOSURE.md)

After the assignment, a trace-capable image measured a median of **1,346.5 µs** around ten allocation calls in a controlled fixture, including instrumentation and possible preemption. Its 12,288-byte main stack retained at least **4,464 bytes** in that fixture. A separate GUI run completed **8/8** passengers and received **190** device records with no observed gaps. Uninstrumented allocator CPU time remains unmeasured. [Post-assignment evidence](ESP32_LIVE_TRACE.md)

In the later compatibility check, the physical board served an externally authored eight-request CSV through both CLI and GUI. All eight passengers completed in each run. The final GUI report contained all 190 device records, with the original calls and the board's choices independently matched to PC evidence. [Import verification](FINAL_TEST_REPORT.md#external-request-file-remediation)
