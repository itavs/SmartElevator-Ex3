#pragma once
#include "domain.hpp"
#include <filesystem>
#include <ostream>
#include <string_view>

namespace smartelevator {
enum class CsvPublication { hard_link, native_no_replace };
Result<std::size_t> writeCsvBytes(std::ostream&, std::string_view);
// Write, flush and close a sibling staging file before making the final name visible.
Result<std::size_t> publishCsvBytes(const std::filesystem::path&, std::string_view, CsvPublication);
}
