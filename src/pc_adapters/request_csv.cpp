#include "smartelevator/request_csv.hpp"
#include "smartelevator/scenario_source.hpp"
#include "smartelevator/simulation_values.hpp"
#include <array>
#include <charconv>
#include <fstream>
#include <new>

namespace smartelevator {
namespace {
constexpr std::string_view header = "request_id,time_s,src,dst";
using Fields = std::array<std::string, 4>;

bool take(std::string_view& text, char c) {
    if (text.empty() || text.front() != c) return false;
    text.remove_prefix(1);
    return true;
}

bool takeLineEnd(std::string_view& text) {
    if (take(text, '\n')) return true;
    if (text.substr(0, 2) != "\r\n") return false;
    text.remove_prefix(2);
    return true;
}

Result<Fields> nextRecord(std::string_view& text) {
    Fields fields;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        auto& field = fields[i];
        if (take(text, '"')) {
            for (;;) {
                const auto end = text.find('"');
                if (end == text.npos) return Error{ErrorCode::invalid_input, "Unclosed quoted CSV field"};
                field.append(text.substr(0, end));
                text.remove_prefix(end + 1);
                if (!take(text, '"')) break;
                field.push_back('"');
            }
        } else {
            const auto end = text.find_first_of(",\"\r\n");
            const auto count = end == text.npos ? text.size() : end;
            field.assign(text.substr(0, count));
            text.remove_prefix(count);
        }
        if (i + 1 < fields.size()) {
            if (!take(text, ',')) return Error{ErrorCode::invalid_input, "Expected four CSV fields separated by commas"};
        } else if (!text.empty() && !takeLineEnd(text)) {
            return Error{ErrorCode::invalid_input, "Unexpected data after fourth CSV field"};
        }
    }
    return fields;
}

bool digit(char c) { return c >= '0' && c <= '9'; }

// Parse seconds directly on the integer millisecond grid. Decimal exponents
// and redundant trailing zeros are exact even at the binary64 bridge boundary.
Result<std::uint64_t> milliseconds(std::string_view token) {
    const bool negative = take(token, '-');
    if (!negative) take(token, '+');
    const auto integer = token.find_first_not_of("0123456789");
    const auto integer_size = integer == token.npos ? token.size() : integer;
    std::string digits(token.substr(0, integer_size));
    token.remove_prefix(integer_size);
    std::int64_t places = 3;
    if (take(token, '.')) {
        const auto end = token.find_first_not_of("0123456789");
        const auto count = end == token.npos ? token.size() : end;
        digits.append(token.substr(0, count));
        token.remove_prefix(count);
        places -= static_cast<std::int64_t>(count);
    }
    if (digits.empty()) return Error{ErrorCode::invalid_input, "time_s requires a decimal number"};
    if (take(token, 'e') || take(token, 'E')) {
        const bool minus = take(token, '-');
        if (!minus) take(token, '+');
        if (token.empty()) return Error{ErrorCode::invalid_input, "time_s has an empty exponent"};
        // A larger magnitude cannot be cancelled by any admitted input token.
        constexpr auto cap = static_cast<std::int64_t>(maxRequestCsvBytes) + 32;
        std::int64_t exponent = 0;
        for (char c : token) {
            if (!digit(c)) return Error{ErrorCode::invalid_input, "Invalid time_s exponent"};
            exponent = std::min(cap, exponent * 10 + (c - '0'));
        }
        places += minus ? -exponent : exponent;
    } else if (!token.empty()) {
        return Error{ErrorCode::invalid_input, "Unexpected character in time_s"};
    }
    const auto first = digits.find_first_not_of('0');
    if (first == digits.npos) return std::uint64_t{0};
    if (negative) return Error{ErrorCode::invalid_input, "time_s must be non-negative"};
    auto significant = std::string_view(digits).substr(first);
    if (places < 0) {
        const auto tail = static_cast<std::size_t>(-places);
        if (tail >= significant.size() || significant.substr(significant.size() - tail).find_first_not_of('0') != std::string_view::npos)
            return Error{ErrorCode::unsupported_domain, "time_s is not an exact whole number of milliseconds"};
        significant.remove_suffix(tail);
        places = 0;
    }
    auto overflow = [] { return Error{ErrorCode::unsupported_domain, "time_s exceeds the supported millisecond range"}; };
    if (places > 20 || significant.size() + static_cast<std::size_t>(places) > 20) return overflow();
    std::uint64_t value{};
    if (std::from_chars(significant.data(), significant.data() + significant.size(), value).ec != std::errc{}) return overflow();
    for (; places > 0; --places) {
        if (value > std::numeric_limits<std::uint64_t>::max() / 10) return overflow();
        value *= 10;
    }
    // Current CLI and GUI sessions use the default physical clock horizon.
    constexpr auto clock_limit_ms = static_cast<std::uint64_t>(RunSettings{}.max_time_s * 1000);
    if (value > clock_limit_ms) return Error{ErrorCode::unsupported_domain, "time_s exceeds the physical run clock limit"};
    return value;
}

Result<Floor> floorNumber(std::string_view token) {
    if (take(token, '+') && (token.empty() || !digit(token.front())))
        return Error{ErrorCode::invalid_input, "Floor requires a signed decimal integer"};
    if (token.empty()) return Error{ErrorCode::invalid_input, "Floor is missing"};
    Floor value{};
    const auto end = token.data() + token.size();
    const auto parsed = std::from_chars(token.data(), end, value);
    if (parsed.ec == std::errc::result_out_of_range) return Error{ErrorCode::unsupported_domain, "Floor exceeds signed 64-bit range"};
    if (parsed.ec != std::errc{} || parsed.ptr != end) return Error{ErrorCode::invalid_input, "Floor requires a signed decimal integer"};
    return value;
}
} // namespace

Result<std::vector<Request>> parseRequestCsv(std::string_view csv, const SimulationConfig& config,
                                            std::size_t max_requests, std::size_t max_id_bytes) {
    try {
        if (csv.size() > maxRequestCsvBytes) return Error{ErrorCode::resource_limit, "Request CSV exceeds 32 MiB"};
        if (csv.substr(0, 3) == "\xef\xbb\xbf") csv.remove_prefix(3);
        if (csv.substr(0, header.size()) != header) return Error{ErrorCode::invalid_input, "Expected CSV header request_id,time_s,src,dst"};
        csv.remove_prefix(header.size());
        if (!csv.empty() && !takeLineEnd(csv)) return Error{ErrorCode::invalid_input, "Unexpected data after CSV header"};
        std::vector<Request> rows;
        while (!csv.empty()) {
            auto atRecord = [&](Error e) {
                e.message = "Request record " + std::to_string(rows.size() + 1) + ": " + e.message;
                return e;
            };
            if (rows.size() >= max_requests) return atRecord({ErrorCode::resource_limit, "Original request count exceeds mode limit"});
            auto record = nextRecord(csv);
            if (auto* e = std::get_if<Error>(&record)) return atRecord(*e);
            auto& fields = std::get<Fields>(record);
            if (fields[0].size() > max_id_bytes) return atRecord({ErrorCode::resource_limit, "request_id exceeds the selected mode's byte limit"});
            auto time = milliseconds(fields[1]);
            if (auto* e = std::get_if<Error>(&time)) return atRecord(*e);
            auto src = floorNumber(fields[2]);
            if (auto* e = std::get_if<Error>(&src)) return atRecord(*e);
            auto dst = floorNumber(fields[3]);
            if (auto* e = std::get_if<Error>(&dst)) return atRecord(*e);
            rows.push_back({std::move(fields[0]), std::get<std::uint64_t>(time), std::get<Floor>(src), std::get<Floor>(dst)});
        }
        auto valid = validateOriginalCohort(rows, config, max_requests);
        if (auto* e = std::get_if<Error>(&valid)) return *e;
        return rows;
    } catch (const std::bad_alloc&) {
        return Error{ErrorCode::resource_limit, "Insufficient memory to import the original request cohort"};
    }
}

Result<std::vector<Request>> loadRequestCsv(const std::filesystem::path& path, const SimulationConfig& config,
                                           std::size_t max_requests, std::size_t max_id_bytes) {
    try {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec)) return Error{ErrorCode::io, "Expected a readable regular request CSV file"};
        std::ifstream input(path, std::ios::binary);
        if (!input) return Error{ErrorCode::io, "Cannot open request CSV for reading"};
        std::array<char, 16384> chunk;
        std::string bytes;
        do {
            input.read(chunk.data(), chunk.size());
            const auto count = static_cast<std::size_t>(input.gcount());
            if (count > maxRequestCsvBytes - bytes.size()) return Error{ErrorCode::resource_limit, "Request CSV exceeds 32 MiB"};
            bytes.append(chunk.data(), count);
        } while (input);
        if (input.bad() || !input.eof()) return Error{ErrorCode::io, "Could not read complete request CSV"};
        return parseRequestCsv(bytes, config, max_requests, max_id_bytes);
    } catch (const std::bad_alloc&) {
        return Error{ErrorCode::resource_limit, "Insufficient memory to read request CSV"};
    }
}
} // namespace smartelevator
