# Results and conclusion

The simulator assigns an elevator as each origin–destination request is released. Its objective is to minimize the sum of the times from each original passenger's call until the car reaches the destination and its doors open for alighting. A retry preserves the original clock. An unfinished cohort has no complete score. [Problem definition](OPTIMIZATION_PROBLEM.md)

## What the simulation showed

Queue-aware estimated time to destination (ETD) considers reported stops, outstanding work, travel and door times, and observed capacity risk. Nearest-source chooses an eligible car by its distance from the pickup floor. ETD can therefore prefer a farther car that is likely to deliver the passenger sooner. Both policies operate online, without access to future demand. [Allocation method](ALLOCATION_METHOD.md)

Both policies served the same 20 original passengers with the same service draws, PC scheduler and [example configuration](../examples/simulation-config.example.json). Requests arrived over a 30-second generation horizon, with seed 73129 and 70 kg per passenger. [Simulation evidence](TASK8_IMPLEMENTATION_PLAN.md)

| Local policy | Completed / original | Stops | Failed pickups | Total call-to-destination time (s) |
|---|---:|---:|---:|---:|
| Queue-aware ETD | 20 / 20 | 40 | 0 | 1,224.580 |
| Nearest-source | 20 / 20 | 40 | 0 | 1,451.857 |

ETD saved **227.277 passenger-seconds (15.65%)** on this scenario with the same number of stops. The improvement was in when passengers reached their destinations. Establishing how often ETD wins would require paired runs across more demand patterns, with incomplete cohorts reported separately.

## What ran end to end

The class-agreed JSON describes the building and elevators. A seeded generator creates timed requests using a separate count and horizon. The shared C++17 allocator chooses a car. The PC orders and executes stops, owns virtual time and records service. The Qt GUI displays car movement, doors, occupancy and passenger outcomes, with side-by-side local comparison and live remote operation. CSV export writes assignment, pickup and drop-off records for fully representable completed runs. Failed pickups, retries or unfinished service can prevent truthful export under the class contract (C-02/C-03). [Architecture](HLD.md) · [Generator](REQUEST_GENERATOR.md) · [GUI](GUI_USER_GUIDE.md) · [CSV scope](OUTPUT_CSV.md)

The physical ESP32-S3 ran the shared allocator over Wi-Fi/TCP. Both eight-passenger CLI runs completed 8/8. Replaying the captured inputs on the PC reproduced all eight board choices. An earlier physical GUI run completed 1/1. A deliberate board reset produced an explicit failure without local fallback. Separate Windows regression builds passed all 22 headless and all 24 Qt-enabled CTest entries. [Physical closure and measurements](TASK11E_CLOSURE.md) · [GUI hardware evidence](TASK11_IMPLEMENTATION_PLAN.md#physical-validation)

Across eight requests in the captured run, wireless round-trip latency measured at the PC had a median of **20.730 ms** and a range of **18.008–28.514 ms**. Allocator-only computation time remains unmeasured. A separate instrumented run observed just **480 bytes** of minimum remaining main-task stack on an 8,192-byte stack. Recheck that margin under heavier workloads or SDK changes before extending deployment. These measurements characterize the tested board, workload and network. [Measurement methods and limits](TASK11E_CLOSURE.md)
