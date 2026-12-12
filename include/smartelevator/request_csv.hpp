#pragma once
#include "domain.hpp"
#include <filesystem>
#include <limits>
#include <string_view>

namespace smartelevator {
// Host input resource limit. The class contract does not prescribe a file-size limit.
inline constexpr std::size_t maxRequestCsvBytes = 32u * 1024u * 1024u;

// Returns the entire validated, ordered original cohort or an error. IDs keep
// their exact UTF-8 bytes. The simulation supports exact millisecond arrivals.
Result<std::vector<Request>> parseRequestCsv(std::string_view csv, const SimulationConfig& config,
    std::size_t max_requests, std::size_t max_id_bytes = std::numeric_limits<std::size_t>::max());
Result<std::vector<Request>> loadRequestCsv(const std::filesystem::path& path, const SimulationConfig& config,
    std::size_t max_requests, std::size_t max_id_bytes = std::numeric_limits<std::size_t>::max());
} // namespace smartelevator
