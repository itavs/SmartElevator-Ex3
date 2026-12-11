# Supplemental Arduino UNO allocation lab

## Scope and evidence boundary

Owner-approved supplemental experiment, independent of the production C++ allocator, simulator, Qt GUI and JSON/TCP/CSV contracts. Official Task 11 was in progress at the time of the UNO experiment. This is USB Serial, not ESP32 or wireless integration. Task 11E and Task 12 are not started by this experiment. No hardware upload or serial access by the agent is authorized.

The owner reports an UNO-compatible board, CH340 USB interface, Arduino IDE 2.3.11 and AVR Boards 1.8.8. ATmega328P is a hypothesis until the chip/board selection is verified. Historical elementary-sketch results are not evidence for this firmware. No additional components are required.

## Physical experiment closure

The owner reports successful upload and physical execution of protocol version 1 on the UNO-compatible board. The [unaltered owner-supplied transcript](evidence/owner-serial-monitor.txt) and [results report](RESULTS.md) record all eight planned checks as PASS, with an unexplained preliminary SYNTAX rejection preserved. Evidence was recorded in the project on 2026-12-05; the exact execution timestamp was not supplied. This is owner-reported physical evidence, not an agent-operated serial capture.

The strict transcript CLI returns exit 1 on this raw capture because of its extra preliminary error. Only the explicitly disclosed planned-sequence comparison passes; do not trim the evidence or claim a strict whole-file pass. Compiler-reported flash/global SRAM figures are separate from runtime measurements. Physical LED behavior and execution latency were not verified. The supplemental experiment is complete with these qualifications; the owner subsequently closed official Task 11 based on the separate [ESP32-S3 wireless evidence](../../docs/TASK11E_CLOSURE.md).

## Bounded static model

A starts at floor 0, speed 2 floors/s; B at floor 10, speed 1 floor/s. Floors are integers 0..10. Each car has zero or one existing stop. QUEUE replaces that one stop; it never appends. Positions are static operator-controlled observations. Neither REQ nor QUEUE moves a car, consumes a stop or adds the new passenger to its queue.

Let p be the observed floor, q the optional stop, s the source and d the destination. Cost in half-second units is:

- Without q: (abs(p-s) + abs(s-d)) * k.
- With q: (abs(p-q) + abs(q-s) + abs(s-d)) * k + 4.

k is 1 for A and 2 for B; four units represent the existing stop's two-second overhead. Maximum supported score is 64 units (32.0 s), fitting uint16_t. Compare exact integers; ties choose A. Source=destination is allowed in this supplemental model. No acceleration, capacity, real movement or boarding model is implied.

## Serial protocol version 1

9600 baud, New Line; CRLF is also accepted. ASCII commands are case sensitive, separated by spaces/tabs. Maximum payload is 63 characters excluding optional trailing CR and LF. One bounded response per complete line; oversized lines are discarded through LF and rejected once. An unterminated line has no response and never overflows the buffer.

| Command | Meaning / exact response shape |
|---|---|
| RESET | Restore positions, speeds, empty queues and LED off; OK RESET |
| STATE | STATE a_floor=0 a_speed=2 a_queue=none b_floor=10 b_speed=1 b_queue=none |
| QUEUE A 4 | Set/replace A's single stop; OK QUEUE elevator=A floor=4 |
| CLEAR A | Remove the stop; OK CLEAR elevator=A |
| REQ 1 8 2 | RESULT id=1 elevator=A etd_a=7.0 etd_b=8.0 |

B is accepted wherever A appears as an argument. Request IDs are decimal 1..65535, leading zeros accepted and normalized in output; IDs are labels, not a retained deduplication history. Floors are unsigned decimal 0..10. REQ does not mutate controlled elevator state. On a valid choice, built-in LED is on for A, off for B; RESET/boot initializes it off. Errors leave state and LED unchanged.

Boot prints READY uno-allocation-lab version=1 baud=9600. Errors have exactly ERROR code=CODE, where CODE is EMPTY, SYNTAX, NUMBER, RANGE, ID, ELEVATOR, CHARACTER or LINE_LONG. NUMBER covers nondigits or uint16 overflow, RANGE covers numeric floors outside 0..10, ID covers zero; malformed arity/unknown commands use SYNTAX. Control/non-ASCII characters use CHARACTER. Long-line rejection takes precedence. Only complete validated commands mutate state.

## Owner-operated build and physical gate

1. Open firmware/uno_allocation_lab/uno_allocation_lab.ino in Arduino IDE 2.3.11.
2. Verify the actual board/chip. Select Tools > Board > Arduino AVR Boards > Arduino Uno only if appropriate for this UNO/ATmega328P-compatible board. Reuse the installed AVR Boards 1.8.8; do not install/upgrade for this experiment.
3. Use Verify first. Copy the full compiler flash/global-SRAM figures and board/core version. Do not confuse compilation with hardware execution.
4. The agent stops here. The owner selects the currently attached board's port under Tools > Port; do not assume COM5. Close other serial tools before Upload.
5. Owner uploads, then opens Serial Monitor at 9600 baud, New Line. Expect READY after reset/open. IDE Monitor and external serial tools must never own the port simultaneously.
6. Run the sequence below once after boot. Copy all actual responses, preserving order, to a UTF-8 text file. Do not substitute predicted values. Record board marking, core/IDE versions, baud/line ending, operator/date and any reset or missing output separately. Review private paths/screenshots before sharing.

```text
RESET
REQ 1 8 2
QUEUE A 4
STATE
REQ 2 8 2
RESET
REQ 3 8 2
REQ 4 11 2
STATE
REQ 5 10 0
QUEUE A 0
QUEUE A 10
STATE
CLEAR A
STATE
```

Expected responses are in [RESULTS.md](RESULTS.md). Missing READY/output suggests wrong port/baud, busy monitor, failed upload or reset; ERROR is a protocol rejection, not an upload failure. A mismatched RESULT is a failed experiment to preserve and investigate. Do not alter drivers or scan/open ports automatically.

## Offline verification

Run from the repository root using an existing Python 3:

```text
python experiments/arduino-uno/tests/test_reference.py
python experiments/arduino-uno/tools/check_transcript.py ACTUAL_CAPTURE.txt --origin owner-serial-monitor
```

The tests use only Python's standard library. If g++ is available, they compile and exercise the actual sketch with a host Arduino shim, comparing it with an independent oracle. This is host testing, not AVR compilation or hardware execution. No dependency installation is required. The transcript checker requires the complete ordered response sequence (including READY); it validates content, not physical origin. The origin argument is an operator assertion, not authentication. Expected examples and unit-test data must never be labeled hardware evidence.

If an existing arduino-cli is available, from this experiment directory, offline compile only with the already installed core: arduino-cli compile --fqbn arduino:avr:uno --build-path BUILD_DIRECTORY firmware/uno_allocation_lab. Do not upload or download cores. Otherwise use IDE Verify above.

See [evidence handling](evidence/README.md). This experiment is not a dependency of the production build.
