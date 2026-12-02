# ESP32-S3 compile-only allocation diagnostic

Task 11B targets ESP32-S3-DevKitC-1-N8R8 with **ESP-IDF v5.5.6**, C++17 and exceptions enabled. This reference target is not an identified connected board. No Wi-Fi/TCP/BLE, remote session, simulator timing change or hardware flashing is implemented. Official Task 11 is not complete.

The firmware compiles the real shared domain/value/allocation sources through `components/allocation_core/CMakeLists.txt`. `main/allocation_fixture.hpp` constructs a small typed configuration and permitted observations, invokes AllocationEngine and checks the response and exact replay. `main/main.cpp` only integrates SDK logging and optional future runtime diagnostics. No input files, generator, simulator, journal, GUI or output writer are linked into this application.

See [TASK11_IMPLEMENTATION_PLAN.md](../docs/TASK11_IMPLEMENTATION_PLAN.md) for exact environment provenance, build verification, admission profile, host references, limitations and later approval gates.

## Reproduce the supported Windows build

Use the separately installed approved SDK/tools. In a fresh PowerShell, from the repository root:

```powershell
$espRoot = Join-Path $env:USERPROFILE 'esp'
$env:IDF_PATH = Join-Path $espRoot 'esp-idf-v5.5.6'
$env:IDF_TOOLS_PATH = Join-Path $espRoot 'tools-v5.5.6'
$env:PATH = (Join-Path $env:IDF_TOOLS_PATH 'python_env/idf5.5_py3.12_env/Scripts') + ';' + $env:PATH
. "$env:IDF_PATH/export.ps1"
idf.py --version
$firmwareBuild = Join-Path (Get-Location) 'build/task11b-esp32'
idf.py -C esp32 -B "$firmwareBuild" set-target esp32s3
idf.py -C esp32 -B "$firmwareBuild" build
idf.py -C esp32 -B "$firmwareBuild" size
```

Check every command's exit status; stop on failure. `set-target` is for a fresh build directory: IDF may clean its selected build directory and replace generated sdkconfig when changing target. For later unchanged-target incremental builds, use only `build`. Absolute build paths avoid ambiguity in how IDF resolves `-C` and `-B`.

The SDK, tools and Python environment are outside Git. The build directory and generated `esp32/sdkconfig*` are ignored. Only the reviewed `sdkconfig.defaults` is tracked. The configured flash size is 8 MB; the diagnostic has no PSRAM dependency. Do not treat flash capacity as usable runtime heap.

Both project components explicitly append `-std=c++17` because IDF v5.5.6 otherwise adds its C++23 default after CMake's standard property. Main contains compile-time checks for C++17, binary64 double, exceptions and disabled RTTI. Inspect `compile_commands.json`, response-file flags and `config/sdkconfig.h` when reproducing.

No `flash`, `monitor`, provisioning or network command belongs to this milestone. Successful compilation does not prove the printed PASS branch ever ran on a physical device. Runtime stack/heap logging is diagnostic code, not recorded hardware evidence.
