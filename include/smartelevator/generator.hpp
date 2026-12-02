#pragma once
#include "domain.hpp"
#include <iosfwd>
#include <string_view>

namespace smartelevator {
struct GenerationSettings { std::uint64_t count; std::uint64_t horizon_ms; };
// Explicit project resource limit, not a class-contract constraint.
constexpr std::uint64_t maxGeneratedRequests = 1000000;
// Full validated configuration is a PC preparation input, never allocator context.
Result<std::vector<Request>> generateRequests(const SimulationConfig&, GenerationSettings);
Result<std::uint64_t> parseHorizonMilliseconds(std::string_view seconds);
Result<std::uint64_t> parseRequestCount(std::string_view count);
Result<std::string> requestsCsv(const std::vector<Request>&);
Result<std::size_t> writeRequestsCsv(std::ostream&, const std::vector<Request>&);
} // namespace smartelevator
