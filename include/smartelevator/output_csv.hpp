#pragma once
#include "run_coordinator.hpp"
#include <filesystem>
#include <ostream>

namespace smartelevator {
// PC-only projection of complete authoritative evidence. Never mutates a run.
Result<std::string> outputCsv(const RunResult&);
// Streams can contain a partial prefix on failure; never use this overload to publish a file.
Result<std::size_t> writeOutputCsv(std::ostream&, const RunResult&);
// Complete staging file + atomic, no-replace hard-link publication in the target directory.
// Unsupported filesystems fail explicitly. Existing targets are never overwritten.
Result<std::size_t> publishOutputCsv(const std::filesystem::path&, const RunResult&);
} // namespace smartelevator
