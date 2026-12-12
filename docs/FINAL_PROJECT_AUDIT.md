# Final project audit and release recommendation

The audit started from published commit `f0c270d`. It compares the official handout and final class contract with the approved designs, source, tests and physical evidence. Course documents and provisioned hardware records were inspected privately. [Requirements and design crosswalk](REQUIREMENTS_TRACEABILITY.md) · [Build, test and measurement record](FINAL_TEST_REPORT.md)

## Findings and disposition

| Impact | Finding | Disposition |
|---|---|---|
| High for class interoperability | At the audit baseline, the generator wrote the class request CSV but the CLI and GUI could only simulate generated demand. | Closed in the subsequent compatibility remediation for the supported numeric and resource domain. Both entry points now use the same PC importer. [Input specification](REQUEST_GENERATOR.md#external-request-csv-input) |
| High for unrestricted stop reporting | The PDF calls for every actual stop. The supplementary success-event vocabulary cannot truthfully encode every failed pickup, retry and incomplete trip. | Retain the owner-approved export policy for representable complete runs. Task 10 remains partial against unrestricted reporting. A different external representation requires class clarification. See [CSV eligibility](OUTPUT_CSV.md). |
| Medium | Contiguous diagnostic sequence numbers could hide omitted candidate calculations. A report could also treat a PC release as proof of device execution. | For a fresh decision, validate fleet observations, queue indices, modeled legs, candidate evidence and selection. Treat retained decisions and rejections separately. Correlate PC receipts with board decisions and timing. Report releases without confirmed device execution separately. |
| Medium | Restart or close could interrupt the final datagram drain. A prior run's report control could remain visible. | A traced run allows a bounded drain and report save before a normal restart or close. The report control follows the run. Loss and abnormal termination can still produce incomplete evidence. |
| Medium | Optional diagnostic work ran before publishing the PC receipt to the simulator. | Publish the timestamped endpoint completion before calling the timing observer. The radio, transport thread and host still contribute to elapsed wall time. |
| Medium | Invalid remote demand could generate a cohort and start a listener before rejection. A refused remote export could print a success prefix. A generator write failure could leave a partial destination. | Preflight remote admission before generating demand or listening. Announce an export only after publication. Stage generated CSV beside its destination and publish without replacement. These changes preserve the external formats. |
| Low | Historical checkpoint language obscured delivered features, current measurements and the vendored parser's ESP32 use. | Retain dated evidence, distinguish the two firmware profiles and link current claims to the implementation and tests. |

## Architecture and test coverage

The PC owns physical state, virtual time, stop execution, original passengers and evaluation. The portable C++17 allocator chooses one car per accepted attempt using released demand and reported state. The ESP communication build links the same source. Retry attempts retain the original scoring clock on the PC. Inspection found no change to candidate scoring, capacity preference, tie-breaking or scheduling policy in the audit corrections.

Historical LLD methods were conceptual. The implementation uses a resumable run session, an asynchronous transport worker and value snapshots for the Qt thread. The post-assignment device observer and UDP report channel are justified additions. A dropped diagnostic record affects the evidence available in the report. The existing TCP allocation response remains authoritative. [Design and source mapping](REQUIREMENTS_TRACEABILITY.md)

## Proposed submission manifest

| Include from the reviewed Git tree | Purpose |
|---|---|
| `README.md`, `CMakeLists.txt`, `.gitignore` | Orientation, host build and generated-file boundaries |
| `include/`, `src/`, `tools/`, `examples/` | Shared allocation, simulation, GUI, CSV input adapter, commands and public run inputs. Include the authored `examples/requests.example.csv` alongside its building JSON. |
| `tests/`, `esp32/` tracked files, `third_party/` including the MIT license | Repeatable verification, unprovisioned ESP-IDF firmware source, vendored dependency |
| Tracked `docs/`, `references/README.md` | Deliverables, results, protocols, constraints and reference-handling guidance |
| Optional tracked `experiments/arduino-uno/`, `AGENTS.md`, `agent/FIRST_MESSAGE.md` | Supplemental UNO evidence and project workflow. The UNO experiment is separate from official ESP32 verification. |

Exclude repository metadata, build trees, SDKs, provisioned configs, binaries, credentials, raw hardware logs, Flash backups, local HTML/JSON reports, generated CSVs, private class sources and lecture notes. Start any future package from the reviewed tracked revision. Do not recursively copy a developer workspace. The handout defines the engineering tasks. No packaging format, submission portal or publication approval is inferred here.

**Release decision.** The simulator supports generated cohorts and valid external request lists within its documented admission limits. The remaining external-format decision concerns general every-stop export. The approved writer continues to reject runs it cannot encode truthfully. [Task 10 counterexamples](OUTPUT_CSV.md#compatibility-review-with-external-request-input)

## Final review

Independent reviews covered the course requirements, algorithm and physical lifecycle, GUI, transport and trace evidence. A second review of the report logic found that a release alone was insufficient to establish device execution. A cancellation regression now protects that distinction. The final reviewer checked the host corrections and the release documentation against the contract and historical records. Both external-format findings were open at that review; the subsequent input remediation is identified above.

Repository checks covered Markdown file links and heading anchors, table widths, Git whitespace, the vendored header digest and ignored/tracked overlap. Historical Git objects and current release files were screened for the original private source blobs, known provisioning secrets and generated artifact paths. The authorized supplemental UNO serial transcript is distinct from the excluded private ESP captures. These checks support release of the reviewed files. They cannot certify the absence of every possible secret.
