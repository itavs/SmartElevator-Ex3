#pragma once

#include "smartelevator/generator.hpp"
#include "smartelevator/request_csv.hpp"
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace smartelevator {
// Windows narrow argv irreversibly replaces characters outside the active code
// page. Use native paths for all files; flags, weights and ports remain ASCII.
inline std::vector<std::filesystem::path> simulationArgumentPaths(int argc, char** argv) {
    std::vector<std::filesystem::path> paths;
    paths.reserve(argc);
#ifdef _WIN32
    (void)argv;
    int count = 0;
    auto wide = std::unique_ptr<wchar_t*, decltype(&LocalFree)>(
        CommandLineToArgvW(GetCommandLineW(), &count), &LocalFree);
    if (!wide || count != argc) throw std::runtime_error("Cannot read native Windows command-line paths");
    for (int i = 0; i < count; ++i) paths.emplace_back(wide.get()[i]);
#else
    for (int i = 0; i < argc; ++i) paths.emplace_back(argv[i]);
#endif
    return paths;
}

inline Result<std::string> readSimulationConfig(const std::filesystem::path& path, std::size_t byte_limit) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return Error{ErrorCode::io, "Cannot open simulation configuration"};
    std::string raw;
    char buffer[4096];
    while (input.read(buffer, sizeof(buffer)) || input.gcount()) {
        raw.append(buffer, static_cast<std::size_t>(input.gcount()));
        if (raw.size() > byte_limit)
            return Error{ErrorCode::resource_limit, "Simulation configuration exceeds the byte limit of " +
                                                   std::to_string(byte_limit)};
    }
    if (input.bad()) return Error{ErrorCode::io, "Cannot read the complete configuration"};
    return raw;
}

// Both CLI modes fix their entire PC-side cohort before starting a simulation.
inline Result<std::vector<Request>> loadSimulationInput(const SimulationConfig& config,
                                                        std::string_view count_or_option,
                                                        const std::filesystem::path& horizon_or_file,
                                                        std::size_t original_limit,
                                                        std::size_t id_limit = std::numeric_limits<std::size_t>::max()) {
    if (count_or_option == "--requests")
        return loadRequestCsv(horizon_or_file, config, original_limit, id_limit);

    auto count = parseRequestCount(count_or_option);
    if (auto* error = std::get_if<Error>(&count)) return *error;
    const auto originals = std::get<std::uint64_t>(count);
    if (originals > original_limit)
        return Error{ErrorCode::resource_limit, "Original passenger count exceeds this simulation's limit of " +
                                                std::to_string(original_limit)};
    auto horizon = parseHorizonMilliseconds(horizon_or_file.u8string());
    if (auto* error = std::get_if<Error>(&horizon)) return *error;
    return generateRequests(config, {originals, std::get<std::uint64_t>(horizon)});
}
} // namespace smartelevator
