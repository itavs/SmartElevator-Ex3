# SmartElevator-Ex3

An online destination-dispatch simulator for Assignment 3 (OOP/OOD). The PC simulates the building and passengers. The same C++17 allocator can select elevators on the PC or on a physical ESP32-S3 over Wi-Fi. The [results and conclusion](docs/RESULTS_AND_CONCLUSION.md) compare two policies on a completed cohort and summarize the hardware measurements.

## Build and run on Windows

From a clone of this repository, use PowerShell at the repository root. Headless builds need a C++17 compiler, CMake 3.20 or later and a build tool. The commands below use Ninja and GCC. The JSON parser is vendored. For the optional GUI use CMake 3.22 or later and Qt 6 Widgets from the same compiler kit.

For a new Windows development machine, install MSYS2 following its setup instructions, then install the packages below in its **UCRT64** shell. The second command adds Qt. An existing compatible kit can run the PowerShell commands directly. [MSYS2 installation](https://www.msys2.org/) · [Verified Windows GUI kit and deployment notes](docs/GUI_USER_GUIDE.md)

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
pacman -S --needed mingw-w64-ucrt-x86_64-qt6-base
```

In PowerShell, adjust the prefix if MSYS2 is installed elsewhere. Use separate build directories for headless and GUI configurations.

```powershell
$env:Path = "C:/msys64/ucrt64/bin;$env:Path"
cmake -S . -B build/final-headless -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++
cmake --build build/final-headless
ctest --test-dir build/final-headless --output-on-failure

$config = 'examples/simulation-config.example.json'
.\build\final-headless\simulate.exe $config 20 30 70 both
```

The arguments after the JSON path specify original passenger count, generation horizon in seconds, passenger weight in kg and policy. `both` compares ETD and nearest-source on identical inputs. The console reports each policy's completions and total call-to-destination time. To inspect generated requests or export a completed run, use a fresh output path for each invocation. The simulator generates requests from the JSON and run settings. [Request generator](docs/REQUEST_GENERATOR.md) · [Export conditions and event meanings](docs/OUTPUT_CSV.md)

```powershell
.\build\final-headless\generate_requests.exe $config 20 30 build/requests.csv
.\build\final-headless\simulate.exe $config 20 30 70 etd --output build/output.csv
```

To run an existing class-format request list, replace the count and generation horizon with `--requests FILE`. The weight and policy still apply. Both policies in a comparison consume the same validated cohort. The [eight-passenger example](examples/requests.example.csv) works with the public building configuration.

```powershell
.\build\final-headless\simulate.exe $config --requests examples/requests.example.csv 70 both
```

In GUI scenario settings choose **Import requests from CSV**, browse to the file and check the validated count before starting. Automatic generation remains the default. [Input validation and supported precision](docs/REQUEST_GENERATOR.md#external-request-csv-input) · [GUI guide](docs/GUI_USER_GUIDE.md#inputs-and-controls)

## Run the GUI

```powershell
cmake -S . -B build/final-gui -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++ -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 -DSMART_ELEVATOR_BUILD_GUI=ON
cmake --build build/final-gui
ctest --test-dir build/final-gui --output-on-failure
.\build\final-gui\elevator_gui.exe
```

Keep **Compare both** selected and choose **Start run** for the local demonstration. The two views show elevator motion, doors, passenger progress and totals. Pause or step to inspect an event. Playback speed changes how fast a local run is displayed. Remote ETD operates at live 1×. [GUI controls and deployment](docs/GUI_USER_GUIDE.md)

## Run with a physical ESP32-S3

Use a board already provisioned with the communication firmware. The PC and board need the same trusted LAN, the PC's provisioned private IPv4 address and a matching TCP port. Start one listener. For the GUI select **Remote ETD (ESP32 LAN, live 1x)**, enter that address and port, and choose **Start listening**. For the CLI use the command below. After the listener announces readiness, press **EN/RESET** once. The board connects to the PC and returns allocation decisions. A broken connection fails the remote run. [Firmware build and private configuration](esp32/README.md) · [Physical demonstration and troubleshooting](docs/REMOTE_EXECUTION.md#physical-esp32-demonstration)

```powershell
$pcLan = Read-Host 'Private IPv4 of the PC configured on the board'
$port = Read-Host 'TCP port configured on the board'
.\build\final-headless\simulate_remote.exe examples/simulation-config.example.json 1 0 70 $port --bind-private $pcLan
```

For a physical run using the imported example, use `simulate_remote.exe $config --requests examples/requests.example.csv 70 $port --bind-private $pcLan` with the same listener and board startup sequence.

Physical LAN mode also offers a live allocation trace and saves a local HTML report for each traced run. It uses a trace-capable ESP32 application. The report separates device calculations from PC-observed round trips and passenger outcomes. [Live trace and reports](docs/ESP32_LIVE_TRACE.md)

## Assignment deliverables

The [final project audit](docs/FINAL_PROJECT_AUDIT.md), [requirements crosswalk](docs/REQUIREMENTS_TRACEABILITY.md) and [final test report](docs/FINAL_TEST_REPORT.md) connect the design to the delivered source, verified behavior and remaining limits.

The [roadmap](docs/ROADMAP.md) maps the official two-page assignment to the twelve tasks below in its original order. The comparison baseline, test counts and hardware measurements are project verification choices. The [requirements inventory](docs/REQUIREMENTS_DRAFT.md), [decisions](docs/DECISIONS.md) and [class contract status](docs/CONTRACT_STATUS.md) distinguish those choices from course requirements.

| Task | Deliverable | Where to inspect it |
|---|---|---|
| 1 | Project repository and history | [Repository](https://github.com/itavs/SmartElevator-Ex3) |
| 2 | Online objective and original passenger cohort | [Optimization problem](docs/OPTIMIZATION_PROBLEM.md) |
| 3 | PC and ESP32 responsibilities | [High-level design](docs/HLD.md) |
| 4 | Classes, public operations and ownership | [Low-level design](docs/LLD.md) |
| 5 | Allocation method and baseline | [Algorithm design](docs/ALLOCATION_METHOD.md) |
| 6 | Class-agreed JSON simulation parameters | [Parameter definitions](docs/SIMULATION_PARAMETERS.md) · [Public example](examples/simulation-config.example.json) |
| 7 | Timed origin/destination requests and generator | [Generator and reproducibility](docs/REQUEST_GENERATOR.md) |
| 8 | Building simulation, GUI and policy comparison | [Simulation verification](docs/TASK8_IMPLEMENTATION_PLAN.md) · [GUI guide](docs/GUI_USER_GUIDE.md) |
| 9 | Test strategy and execution evidence | [Strategy](docs/TEST_STRATEGY.md) · [Task 9 test inventory](docs/TEST_EXECUTION_REPORT.md) |
| 10 | Allocation and stop records within the approved complete-run export scope | [CSV limitations](docs/OUTPUT_CSV.md) · [Export verification](docs/TASK10_VERIFICATION.md) |
| 11 | Physical ESP32 allocation over Wi-Fi with the PC simulator | [Board results](docs/TASK11E_CLOSURE.md) · [Earlier GUI and CLI evidence](docs/TASK11_IMPLEMENTATION_PLAN.md#physical-validation) |
| 12 | Short account of results and limitations | [Results and conclusion](docs/RESULTS_AND_CONCLUSION.md) |

The official handout, original class contract, lecture notes, Wi-Fi credentials and raw hardware logs are private. The public guides use reproducible example inputs. [Reference handling](references/README.md) · [Project working conventions](AGENTS.md)
