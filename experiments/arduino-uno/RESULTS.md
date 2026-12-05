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

PENDING. No observations from this firmware on physical hardware have been supplied. Historical elementary sketches are excluded. Do not read the predicted block as a captured transcript.

## Verification

Offline validation pending implementation. Hardware pass/fail remains PENDING until owner-supplied evidence is checked against the independent oracle.

## Resource usage

No AVR flash/SRAM measurement available yet. Record actual IDE Verify/compiler output when supplied; a host executable size is not an AVR memory measurement.

## Limitations and relevance

Two elevators; one optional stop each; static observed positions; simplified travel/stop times; no acceleration/full passenger physics, capacity or production allocation engine. USB Serial only; no classroom JSON/TCP on UNO, no ESP32 or wireless execution. The narrow concepts are command delivery, device computation, response, state-dependent selection and deterministic experimental verification. Official Task 11 remains IN PROGRESS. Task 11E and Task 12 are not started.
