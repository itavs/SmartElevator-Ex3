#pragma once
#include "domain.hpp"
#include <string_view>

namespace smartelevator {
// PC adapter only. No parser types appear in the shared values or generator.
Result<SimulationConfig> decodeConfig(std::string_view json);
Result<SimulationConfig> loadConfig(const std::string& path);
Result<std::string> canonicalInteger(std::string_view numeric_token);
} // namespace smartelevator
