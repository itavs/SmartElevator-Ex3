# ESP32-S3 allocation communication host

Task 11C used the ESP32-S3-DevKitC-1-N8R8 reference configuration with **ESP-IDF v5.5.6**, C++17, exceptions and no RTTI. Task 11E subsequently ran the diagnostic on the physical 16 MB ESP32-S3 and used Wi-Fi/TCP with the controlled server and full CLI and GUI. The [physical validation record](../docs/TASK11_IMPLEMENTATION_PLAN.md#physical-validation) distinguishes device logs, owner-confirmed runs and offline tests. The owner approved [Task 11 closure](../docs/TASK11E_CLOSURE.md) within the official assignment scope.

The firmware references the existing domain/value/engine sources without copies or modifications. allocation_transport adds shared frame/JSON/session/socket code and reuses the existing exact configuration decoder. Platform Wi-Fi startup is isolated in main/communication_host.cpp. No Qt, simulator, scheduler, generator, journal, evaluator or CSV writer is linked. [TRANSPORT_PROTOCOL.md](../docs/TRANSPORT_PROTOCOL.md) defines envelopes, limits and lifecycle; [TASK11_IMPLEMENTATION_PLAN.md](../docs/TASK11_IMPLEMENTATION_PLAN.md) records actual evidence.

## Reproduce the Windows firmware build

Use the existing isolated SDK without installing/upgrading tools. From the repository root in a fresh PowerShell:

```powershell
$espRoot = Join-Path $env:USERPROFILE 'esp'
$env:IDF_PATH = Join-Path $espRoot 'esp-idf-v5.5.6'
$env:IDF_TOOLS_PATH = Join-Path $espRoot 'tools-v5.5.6'
$env:PATH = (Join-Path $env:IDF_TOOLS_PATH 'python_env/idf5.5_py3.12_env/Scripts') + ';' + $env:PATH
. "$env:IDF_PATH/export.ps1"
idf.py --version
$firmwareBuild = Join-Path (Get-Location) 'build/task11c-esp32'
$firmwareConfig = Join-Path $firmwareBuild 'sdkconfig-large'
idf.py -C esp32 -B "$firmwareBuild" -D IDF_TARGET=esp32s3 -D "SDKCONFIG=$firmwareConfig" build
idf.py -C esp32 -B "$firmwareBuild" size
```

Check exit status after every command. A fresh reproduction must use a new sdkconfig: defaults seed a new configuration, not override an old file. Use only build for unchanged-target incremental work. Absolute paths avoid IDF -C/-B ambiguity. Do not delete existing build directories or run set-target/fullclean against previous evidence.

SDK/tools/venv, generated configs, ELF/bin/map/logs and all build products stay outside Git. Defaults select the SDK single 1500KiB application partition: Wi-Fi/JSON exceed the previous 1MiB diagnostic partition. Flash remains 8MB; PSRAM is not enabled or relied on. This offline reference layout is not permission to overwrite a device.

All three project components append -std=c++17 because IDF otherwise appends C++23 after the CMake property. Main checks C++17, binary64 double, exceptions and disabled RTTI. Inspect compile_commands.json, toolchain/cxxflags and config/sdkconfig.h. SDK headers/macros emit documented extension warnings under C++17/pedantic; no language/warning setting is relaxed to hide them.

## Private configuration boundary

CONFIG_SMART_ELEVATOR_DIAGNOSTIC defaults disabled. The communication application requires explicit local CONFIG_SMART_ELEVATOR_WIFI_SSID, CONFIG_SMART_ELEVATOR_WIFI_PASSWORD, CONFIG_SMART_ELEVATOR_PC_IPV4 and CONFIG_SMART_ELEVATOR_PC_PORT. Strings default empty; port 3333 is a software convention, not a class requirement. Missing configuration returns an explicit error before initializing Wi-Fi/NVS. No fixed production Requests or fallback network exists.

Later separately authorized provisioning can use ignored build-local sdkconfig/menuconfig. Never put credentials into tracked defaults. Generated configs and resulting firmware contain secrets and must stay private. No real credentials were supplied in 11C. Passwords are not logged. Wi-Fi configuration is RAM-only, requires WPA2-or-stronger authentication and an explicitly selected RFC1918 PC address. NVS failure never causes automatic erase. No reconnect, discovery, public address, firewall rule or forwarding is implemented.

The client connects once and runs the same AllocatorSession as the host peer. CONFIG_READY follows real core initialization; OBS_APPLIED follows complete batch application. Scoped cleanup closes TCP and stops Wi-Fi on terminal exit. The assignment image used an 8,192-byte main stack and retained a measured minimum of 480 bytes. The later trace-capable build uses 12,288 bytes and recorded a minimum of 4,464 bytes in its controlled fixture. Recheck both resource use and headroom on each new firmware/load profile. [Trace build and measurements](../docs/ESP32_LIVE_TRACE.md) Driver resource reclamation after close was not measured. Process-wide esp_netif initialization has no supported deinit and is not claimed reclaimable per session.

## Optional Task 11B diagnostic

CONFIG_SMART_ELEVATOR_DIAGNOSTIC=y selects the retained typed allocation_fixture.hpp diagnostic instead of communication. Its host reference tests remain in root CTest. Fixed diagnostic inputs and compiled heap/stack logging are not evidence of on-device execution. The default communication host does not use that fixture as its production protocol.

## Historical Task 11C host checks and stopping point

Build PC targets using the existing UCRT64/Qt kit outside the IDF environment, then run ctest --test-dir for headless/GUI builds. transport_tests uses loopback ephemeral ports and actual shared decisions. Standalone server/peer commands are in the protocol document. No RunCoordinator or virtual clock integration is performed.

At the Task 11C handoff only offline build and host-loopback evidence were available. The later [physical closure](../docs/TASK11E_CLOSURE.md) and [post-assignment trace results](../docs/ESP32_LIVE_TRACE.md) record deployment, wireless service, memory readings and timing boundaries.
