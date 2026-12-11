# Arduino UNO supplemental experiment results

## Objective

Establish actual device-side serial command handling, state-dependent simplified allocation and reproducible machine-readable responses. This does not run the production AllocationEngine or satisfy the official ESP32/wireless requirement.

## Hardware

Owner-reported UNO-compatible board with CH340 and USB Type-B cable; likely ATmega328P, not independently confirmed. Reported IDE 2.3.11 and Arduino AVR Boards 1.8.8. No board was accessed by the agent.

## Software

Experiment protocol/firmware version 1. Bounded ASCII lines, uint16 half-second arithmetic, two static cars and at most one replaceable stop per car. Source is firmware/uno_allocation_lab/uno_allocation_lab.ino. See [procedure](README.md).

## Method and predicted results (NOT captured hardware evidence)

Run the complete command sequence in README after boot. Predicted response sequence:

```text
READY uno-allocation-lab version=1 baud=9600
OK RESET
RESULT id=1 elevator=A etd_a=7.0 etd_b=8.0
OK QUEUE elevator=A floor=4
STATE a_floor=0 a_speed=2 a_queue=4 b_floor=10 b_speed=1 b_queue=none
RESULT id=2 elevator=B etd_a=9.0 etd_b=8.0
OK RESET
RESULT id=3 elevator=A etd_a=7.0 etd_b=8.0
ERROR code=RANGE
STATE a_floor=0 a_speed=2 a_queue=none b_floor=10 b_speed=1 b_queue=none
RESULT id=5 elevator=A etd_a=10.0 etd_b=10.0
OK QUEUE elevator=A floor=0
OK QUEUE elevator=A floor=10
STATE a_floor=0 a_speed=2 a_queue=10 b_floor=10 b_speed=1 b_queue=none
OK CLEAR elevator=A
STATE a_floor=0 a_speed=2 a_queue=none b_floor=10 b_speed=1 b_queue=none
```

A is farther from source 8 than B, but its faster complete trip wins initially. A's queued stop adds two seconds in this example and changes the choice to B. RESET restores A. The tie chooses A. Consecutive QUEUE calls replace one stop rather than grow a queue.

## Actual observations

Owner-supplied physical Serial Monitor evidence is preserved verbatim in [owner-serial-monitor.txt](evidence/owner-serial-monitor.txt), including the initial ERROR code=SYNTAX. The owner manually entered commands in Arduino IDE after successfully uploading this experimental firmware to an UNO-compatible board over CH340 USB Serial, at 9600 baud with New Line. The agent did not open a port, upload firmware or directly observe the device. Evidence was recorded on 2026-12-05; the exact execution timestamp, chip marking and active port were not supplied. Previously reported IDE 2.3.11/core 1.8.8 information remains owner-reported, not an independently re-queried toolchain inventory.

| Planned check | Actual owner-reported observation | Assessment |
|---|---|---|
| Request 1, empty queues | A, 7.0 s versus B 8.0 s | PASS |
| Request 2, A queued at 4 | B, A 9.0 s versus B 8.0 s | PASS |
| Request 3 after RESET | A, 7.0 s versus B 8.0 s | PASS |
| Request 4, floor 11 | ERROR code=RANGE; no allocation result | PASS |
| STATE after invalid input | A floor 0, B floor 10, both queues empty | PASS |
| Request 5, exact tie | A, both 10.0 s | PASS |
| Queue replacement | QUEUE A 10 replaces floor 0; STATE shows only 10 | PASS |
| CLEAR A | STATE shows A queue none | PASS |

All eight planned checks match the model. This does not classify the preliminary SYNTAX error as an intended successful case. Its triggering input and cause are unknown. It remains visible in the original transcript. The owner also reported an earlier unsuccessful upload with a serial synchronization error, followed by successful upload/execution; no raw upload diagnostic or definitive cause was supplied, so none is inferred.

No physical LED observation or code-execution/communication latency measurement was supplied. Reported ETDs are predicted passenger-trip times, not measured MCU execution time. Historical elementary-sketch observations are excluded.

## Verification

Offline verification on 2026-12-05: six Python standard-library tests PASS. The actual sketch was compiled for the host with existing GCC 16.2, C++11, -Wall -Wextra -Werror and an explicitly host-only Arduino shim. All 17,424 combinations of request floors and optional A/B stops matched an independently calculated exact Fraction oracle. Tests also cover the manual response sequence, parser/overflow/line recovery, state and LED preservation after errors, RESET, and rejection of altered transcripts.

Five existing focused CTest entries PASS: allocation_tests, embedded_fixture_tests, output_csv_tests, incremental_tests and remote_run_tests. Production source/build files and old test bodies remain unchanged. These results are host-only evidence, not AVR or physical execution. No Arduino CLI was located on PATH or in the checked standard IDE bundle locations; IDE Verify is the owner-operated compilation gate. No software was installed.

Closure verification on 2026-12-05: the unchanged transcript CLI was run with the documented capture and --origin owner-serial-monitor arguments. It returned exit 1:

```text
FAIL Line 2: expected 'OK RESET'; received 'ERROR code=SYNTAX'
```

This is a strict whole-capture mismatch, not a failure of the planned allocation sequence. The validator assumes READY immediately followed by RESET and has no mechanism for a preliminary rejection. No validator, firmware or test code was changed to hide the discrepancy.

An explicitly scoped in-memory analytical view kept READY and compared the remaining planned sequence after the single preliminary SYNTAX line against the existing validator: PASS. The file itself was not filtered, rewritten or replaced, and no alternative supposedly captured log was generated. Independent Fraction-oracle checks confirmed the four RESULT lines; explicit checks confirmed range rejection/state preservation, queue replacement and clearing. All eight planned observations are PASS based on the owner-supplied evidence, while the unexplained preliminary rejection remains unresolved.

The six existing offline tests were repeated successfully, including 17,424 host-sketch decisions checked against the independent oracle. These remain host tests, separate from physical evidence. The content checker cannot authenticate hardware origin; provenance is the owner's explicit report.

The supplemental physical experiment is complete with the documented anomaly and validation limitation. This does not establish production-core or official ESP32/wireless execution.

## Resource usage

Owner-supplied Arduino IDE compiler figures:

| Resource | Reported use | Reported maximum |
|---|---:|---:|
| Program storage | 3,824 bytes | 32,256 bytes |
| Global SRAM | 295 bytes | 2,048 bytes |

These are compiler-reported resource estimates, not agent-reproduced AVR compilation, runtime peak memory, free-stack measurements or latency measurements. The owner reported successful flashing after the initial synchronization failure. No compiler/upload log beyond the supplied figures and account was provided.

## Limitations and relevance

Two elevators; one optional stop each; static observed positions; simplified travel/stop times; no acceleration/full passenger physics, capacity or production allocation engine. USB Serial only; no classroom JSON/TCP on UNO, no ESP32 or wireless execution. The narrow concepts are command delivery, device computation, response, state-dependent selection and deterministic experimental verification. At the time of the UNO experiment, Task 11 was in progress. The owner subsequently closed it based on the separate [ESP32-S3 wireless evidence](../../docs/TASK11E_CLOSURE.md).
