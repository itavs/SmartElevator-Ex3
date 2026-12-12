# Task 7 - Deterministic Original Request Generator

## Status and authority

Task 7 is complete for its defined request-list, executable generator and verification scope. The implementation was published at `c15ee62`. Tasks 8 and 11 subsequently integrated this generator with the PC simulator and remote allocator.

The official PDF, page 2 Task 7, requires chronological requests and an automatic generator accepting simulation JSON. This document paraphrases that requirement. Exact external fields and CSV conventions come from the final local class contract identified in [CONTRACT_STATUS.md](CONTRACT_STATUS.md). The demand model and deterministic protocol below are owner-authorized project choices, not lecturer-mandated distributions or additional configuration fields.

Sources: [simulation parameters](SIMULATION_PARAMETERS.md), [HLD](HLD.md), [LLD](LLD.md), [problem definition](OPTIMIZATION_PROBLEM.md), [allocation design](ALLOCATION_METHOD.md) and [roadmap](ROADMAP.md). Later owner authorizations supersede historical status statements in earlier documents. The original PDF, contract/schema and lecture notes remain private and unmodified.

## Modules and ownership

| Module / files | Responsibility | Boundary |
|---|---|---|
| `include/smartelevator/domain.hpp`, `src/domain.cpp` | Plain full configuration values, floor sets, Request and explicit Result/Error values | C++17 only; no JSON, Qt, SDK or scenario service. |
| `src/pc_adapters/config.cpp` | PC JSON decoding, structural and relational validation | Vendored JSON parser stays private to this adapter. |
| `src/pc_simulation/generator.cpp` | Private PC scenario preparation, deterministic sampling and canonical CSV | Depends only on plain shared values; not allocation_core. |
| `tools/generate_requests.cpp` | Read JSON and explicit demand arguments, produce an original request file | No simulator or runtime release/response handling. |
| `tests/` | Compiled configuration/generator checks and separate-process CLI checks | Routine Task 7 verification, not completion of Task 9. |

The initial free-function interface refines the LLD's non-final RequestGenerator placeholder without adding a class hierarchy. `generateRequests(const SimulationConfig&, GenerationSettings)` receives the full validated configuration. `GenerationSettings` contains `count` and `horizon_ms` only; these are internal preparation inputs, not SimulationConfig keys or a new public schema. The caller must obtain configuration through decoding/validation before generation. Generator entry also checks floor-domain/service relationships relevant to its sampling.

`Request` stores exactly the request's identity/endpoints and an integer millisecond representation of external `time_s`; the internal member `time_ms` is never an extra CSV/JSON field. This generator supports a millisecond time domain, not every future runtime time representation. A later runtime must map these values explicitly without changing the external contract.

Complete original scenarios stay on the PC preparation side. No AllocationEngine is implemented or linked; shared headers provide no future-scenario, registry, evaluator or generator-state access. Creating a Request does not release it to an allocator, create an actual service event or establish receipt timing. Runtime full-elevator retries remain RunCoordinator work and never add original passengers to this generated cohort.

## Input and validation

The CLI reads the actual approved JSON configuration; the Task 6 example is not hardcoded. The full seed, building label/address, optional metadata, both floor representations and every static elevator field are decoded into plain values. Unknown keys at every closed object, missing required fields, wrong types, invalid enums, null substitutes and invalid numeric ranges fail explicitly. Optional absence remains absence.

Separate semantic checks cover ID uniqueness, ordered inclusive ranges, unique list floors, elevator subset relationships, initial-floor membership, lobby membership and boarding min <= mean. Sparse lists are sorted into ascending numeric order internally; this preserves their set meaning and makes index sampling unambiguous. Range/list relationships are checked without expanding enormous ranges. Boarding min/mean are compared using exact decimal lexemes before rounding to binary64.

Duplicate JSON object keys are rejected as ambiguous input rather than silently taking the last occurrence. UTF-8/JSON syntax is checked by the parser. Timezone remains a display string with the contract's IANA intent; no timezone database validator is implemented and it has no demand/clock effect. Metadata is neither a demand model nor a machine-readable notes protocol.

### Supported implementation domain, not additional contract rules

- Configuration input: at most 1 MiB, 100000 parsed value nodes and nesting depth 32. These are explicit resource budgets; larger contract-valid inputs are not silently truncated.
- Floor IDs: signed 64-bit integers. Range cardinality must fit positive signed 64-bit; explicit lists are bounded by input resources. Ranges remain two endpoints rather than expanded arrays.
- Person capacities/occupants: unsigned 64-bit integers subject to their contract minimums. Larger valid integers produce an unsupported-domain error.
- Physical real parameters: finite binary64 after conversion, with explicit nonzero-underflow/overflow rejection. Ordinary rounding within this supported representation is not a claim of exact physical arithmetic.
- Seed: retained as a canonical exact signed decimal integer, including values larger than 64 bits. SAX supplies raw decimal lexemes for floating/exponent or oversized integer tokens; no rounded floating seed is used. Mathematical integer spellings such as `12300e-2` normalize to `123`, and negative zero normalizes to `0`.
- The vendored parser rejects numeric magnitudes outside its binary64 parsing envelope before SAX delivery (for example `1e400`); normalization additionally bounds exponent magnitude to 4096 and expanded digits to 4096. Such valid-but-unrepresentable inputs return explicit unsupported/resource errors, not wrapped/truncated seeds. The class contract remains unbounded; this tool does not claim support for every valid numeric spelling.
- Demand count: 0 through 1000000. Horizon: 0 through UINT64_MAX-1 milliseconds, inclusive. No arbitrary PRNG, time or demand default is substituted.

`ErrorCode` distinguishes invalid input, unsupported representation, resource exhaustion, generation infeasibility and I/O failure. These are local Result values/CLI diagnostics, not added external message fields. Expected configuration and generation failures return Error. Internal PC adapter/parser allocation handling may use exceptions; this is not an exception-free ESP32 implementation. CLI catches unexpected standard exceptions and exits unsuccessfully. The stream API can report a short write. The CLI publishes the final filename only after all bytes have been written, flushed and closed.

## Demand and deterministic protocol v1

### Settings and timestamps

The caller supplies a number of ORIGINAL requests N and finite horizon H. CLI horizon syntax is unsigned decimal seconds with zero to three fractional digits; no exponent, sign, locale comma, rounding or sub-millisecond fraction is accepted. Checked base-10 arithmetic converts it exactly to integer milliseconds. These CLI syntax limits do not redefine the external contract's numeric syntax.

For each original request, sample time uniformly from the inclusive integer grid `{0, 1, ..., H_ms}`. Thus both endpoints are possible, N may exceed the grid size, and simultaneous timestamps are allowed. A zero horizon places every call at time zero. These are planned call timestamps, not proof of physical arrival, runtime release or zero communication delay.

### Exact seed mapping and PRNG

1. Canonicalize the validated seed to signed decimal integer text: no plus sign/leading zeros; zero has no negative sign.
2. Initialize unsigned 64-bit FNV-1a to `14695981039346656037`. Feed ASCII bytes of `SmartElevator-Task7-v1:` followed by the canonical seed. For each byte: XOR it into state, then multiply by `1099511628211` modulo 2^64. This explicitly maps arbitrary accepted seed text into bounded PRNG state; it is not unchecked numeric truncation. Collisions are possible and different seeds are not guaranteed to produce different scenarios.
3. Each SplitMix64 draw increments state by `0x9e3779b97f4a7c15` modulo 2^64; set z to state, then apply `(z XOR (z >> 30)) * 0xbf58476d1ce4e5b9`, `(z XOR (z >> 27)) * 0x94d049bb133111eb`, and `z XOR (z >> 31)`, with all arithmetic unsigned 64-bit modulo 2^64.
4. For a uniform integer in `[0,n)`, require n > 0. Compute threshold `(2^64 - n) mod n`, draw until x >= threshold, and return x mod n. The acceptance interval has a length divisible by n, avoiding modulo bias. Even n=1 consumes a draw. Rejection adds draws before proceeding; no standard-library distribution is used.

Draw order for EACH pre-sort request is: **time, eligible sampling elevator index, source index, distinct destination index**. No GUI, service, scheduling or allocation draws enter this stream. Future physical service randomness needs a separate explicit downstream convention; this generator does not establish the cross-simulator physical draw protocol or permit the allocator to reconstruct unreleased demand from seed.

### Endpoint selection

Keep elevators with at least two service floors in their configuration array order. Choose one uniformly, then choose source index uniformly from its ascending floor set of size F. Choose destination index from `[0,F-1)` and increment it when it is at least the source index. This creates two distinct, building-valid endpoints served by at least one elevator.

The sampled elevator is only a preparation device. Its ID is NOT emitted as an assignment, and the later allocator remains free to choose any eligible elevator. This distribution is not uniform over all building floor pairs: overlapping sets, different service-set sizes and fleet ordering affect sampling. Repeated journeys with different IDs are legitimate independent original passengers. Metadata, building type, lobby and occupants do not change this baseline.

If N > 0 and no elevator serves two floors, return explicit generation infeasibility. A valid single-floor/no-journey configuration may still generate an empty cohort when N=0. Endpoint serviceability does not guarantee boarding capacity or actual completion; those are later physical outcomes.

### Identity, sorting and serialization

Pre-sort request i (one-based) gets `G` plus i padded with leading zeros to the decimal width of N. IDs are unique, ASCII and independent of allocation. Later retry handling must reserve run-wide uniqueness against these original IDs; no retry prefix is selected here.

Sort by integer milliseconds ascending, then exact request-ID unsigned UTF-8 byte lexicographic order. For these generated padded ASCII IDs, equal-time order also follows generation index. This explicitly selects the comparator left open by the class agreement without changing the required time_s/request_id sort keys. Exposure of this canonical collection remains A-05; it is not a PC service-order policy.

CSV is UTF-8 (generated content is ASCII), without BOM, comma-separated, with exact header `request_id,time_s,src,dst` and LF line endings. Write time as integer seconds plus exactly three decimal digits using `.`; no floating-point timestamp conversion occurs. IDs are always CSV-quoted and embedded quotes doubled; quoting does not change their logical field value. The writer checks canonical order, valid UTF-8, nonempty/unique IDs and distinct endpoints. Global endpoint membership was checked by configuration/generation, not by a writer lacking configuration.

`requestsCsv` serializes the collection, `writeRequestsCsv` supports stream output, and the CLI writes binary bytes. The CLI stages beside the destination and publishes without replacement, including when the requested target is the input path. Windows uses a same-volume move, while POSIX uses a hard link and requires filesystem support. A crash can leave an unpublished staging directory. No overwrite/force flag is provided. Output does not contain elevator IDs, allocations, parent IDs, output.csv events or generator settings.

## Build and execution

### External request CSV input

The PC can also load a previously prepared cohort. Use `simulate CONFIG --requests FILE WEIGHT etd|nearest|both` or `simulate_remote CONFIG --requests FILE WEIGHT PORT` with the usual remote options. The GUI uses the same importer. [Public example](../examples/requests.example.csv)

Supply UTF-8 comma-delimited records with the exact header `request_id,time_s,src,dst`. Quoted identifiers can contain delimiters and doubled quotes. Each original ID must be unique. The source and destination must be different building floors served by at least one common elevator. Passenger weight is a run setting, so a structurally valid request can still be physically infeasible in a particular run.

Rows must already be in ascending creation time, then unsigned UTF-8 ID byte order for ties. The importer preserves them and rejects an out-of-order list. A header-only file represents an empty cohort. The simulator represents original times in integer milliseconds. A value requiring finer precision is unsupported and rejected without rounding. The class contract itself specifies nonnegative decimal seconds. Execution also has the existing physical clock and resource limits. No file path or unreleased cohort is sent to the allocator. Changing the demand source changes neither scoring nor retry identity.

The reader accepts LF or CRLF, an optional leading UTF-8 BOM, and quoted fields with embedded quotes or line breaks. Time values such as `0.125`, `0.125000` and `125e-3` describe the same arrival. `0.0005` cannot be represented. Source and destination use signed decimal integers. An unreadable file, malformed record, invalid UTF-8 identifier, duplicate ID, inconsistent order or unserviceable floor pair rejects the entire input.

| Implementation limit | Applied at admission |
|---|---|
| Input file and time | At most 32 MiB. An original call must fit the physical clock horizon of 1,000,000,000 seconds. Subsequent service must also fit the run's existing limits. |
| Local simulation | The CLI admits up to 100,000 originals and the GUI up to 5,000. An accepted original does not reserve unlimited space for retries. |
| Remote ETD | Up to four cars, 64 original requests and 128 UTF-8 bytes per request ID. Retained attempts, including retries, consume the existing history and text budgets. An exhausted session reports failure without evicting a decision or switching to a local policy. |

Requirements: C++17 compiler, CMake >= 3.20 and a compatible build generator. The pinned MIT JSON dependency is vendored with provenance in [third_party/nlohmann_json/README.md](../third_party/nlohmann_json/README.md); configure/build need no dependency downloads. It is a parser dependency, not a full JSON Schema validator: the adapter implements the configuration-specific checks above without publishing the original schema.

Typical commands from the repository root, with compiler/CMake/Ninja on PATH:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/generate_requests.exe examples/simulation-config.example.json 200 1.003 build/requests.csv
Get-Content build/requests.csv -TotalCount 8
```

Choose a new output path on subsequent runs. Build artifacts and demo CSV stay in ignored `build/`. For a multi-configuration generator, supply its configuration option and use the corresponding executable subdirectory. No Qt/ESP SDK is required.

On the verified Windows host, GCC 16.2.0 came from the existing MSYS2 UCRT64 toolchain. Existing CLion bundled CMake/CTest and Ninja were used through their executable paths because they were absent from PATH. CMake's `CMAKE_CXX_COMPILER` and `CMAKE_MAKE_PROGRAM` options select those existing tools; no toolchain was installed. Exact local absolute paths are intentionally absent from this portable document.

## Verification evidence (2026-12-02)

Compiled and executed in a Debug C++17 CMake build:

| Check | Actual evidence |
|---|---|
| `config_tests` | 58 configuration mutation cases plus exact seed, exponent/integral spelling, precision-sensitive clamp, missing-file and resource-bound checks passed. Required/closed fields, types, floor relationships, optional absence and constraints are exercised. |
| `generator_tests` | Repeated input/CSV equality, representative changed seed, zero/one/many requests, simultaneous exposure order, unique IDs, endpoint eligibility, negative/sparse/range/overlapping sets, huge unexpanded ranges and signed-floor boundary passed. Invalid demand, count/horizon overflow, infeasible positive demand, CSV ordering/duplicates, quoting/UTF-8, locale decimal independence and failed output stream passed. |
| `cli_reproducibility` | Two separate processes generated 200 requests with horizon 1.003. Byte-identical SHA-256: `77640892263d4423d4caeab36ed43fc3d68213ea1cff7bffbe27b255da2008c7`. Zero cohort gives header only; invalid demand creates no output; existing output is refused and remains unchanged. |
| `generator_boundary` | A separate compiled executable links only request_generator/elevator_domain, constructs plain values and generates requests without JSON adapter, Qt or SDK dependencies. This is not a test of future AllocationEngine APIs, which do not exist yet. |
| Independent deterministic trace | A temporary Python reference, outside tracked artifacts, independently reproduced the six-request seed-73129/horizon-10ms golden trace in generator_tests. |
| Independent CSV validation | A temporary Python check parsed 200 actual CLI rows, compared the keys with the private final Request definition, and checked UTF-8/header, exact millisecond times, endpoint eligibility, unique IDs, canonical order and the same byte hash. No original schema was published. |
| Contract and module review | Configuration checks traced to Task 6/final local contract; CSV fields/ordering match it. Reusable generator includes only plain domain values. No allocator, registry, simulation engine, SDK or GUI dependency exists. |

These are actual compiled-code/CLI checks, not simulator runs, ESP32 tests, statistical proof or performance benchmarks. Repeatability was exercised on this host and compared with an independent reference; no claim of empirically tested cross-compiler/platform equivalence is made. Exhaustion checks exercise declared input/count budgets; allocation-failure fault injection is not claimed.

### Complexity and resources

Let N be request count, E fleet size, B the explicit building-list length (zero for a range), and L total explicit elevator-list length. Valid configuration decoding/storage follows input size, with list sorting bounded by O((B+L) log(B+L+1)). Range-against-range checks are constant time; list membership uses binary search. A range checked against a sparse building list is scanned only after its cardinality is bounded by B. A conservative relationship-check bound is O(E + L log(B+2) + E B log(B+2)); no enormous range is materialized. Generator preparation also builds O(E) eligible references. Each sample uses constant expected PRNG draws and O(1) floor indexing; rejection sampling has no finite worst-case draw bound. Request sorting is O(N log N) comparisons, with ID byte lengths counted separately. Requests occupy O(N) records plus ID bytes and configuration storage.

CSV adds O(N log N) ID-set checks/comparisons plus output byte cost. Current CLI holds requests and serialized bytes in memory; it is not an unlimited-memory streaming generator. Explicit one-million-row admission can still exceed a particular host's available memory; allocation failure is reported. It is PC preparation code, not an ESP32 memory budget. Numeric parsing/domain limits are documented above rather than silently tightening the schema.

## Deferred work and next gate

Task 8 retains authoritative physical state/time, executable scheduling, capacity/weights, actual service events, GUI and release/receipt/latency mapping. Runtime retries need their approved timing, run-wide ID reservation and logical-trip links; original cohort/clocks must not change. The full future scenario cannot cross the online allocator boundary. Future physical randomness/draw association is not implicitly coupled to the demand stream.

C-02 and C-03 remain **unresolved Task 10 output-compatibility dependencies**. This requests.csv generator does not resolve every-stop or failed/incomplete-trip output representation, and creates no new event names, output columns or alternative output file.

Task 7 deliverables and executed checks support completion in the approved scope. See the [requirements crosswalk](REQUIREMENTS_TRACEABILITY.md) for the current input-file interoperability scope.
