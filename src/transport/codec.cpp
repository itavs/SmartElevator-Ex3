#include "json.hpp"
#include "smartelevator/config.hpp"
#include "smartelevator/transport.hpp"
#include <charconv>
#include <cmath>
#include <limits>

namespace smartelevator::transport {
namespace {
using Json = nlohmann::json;
using Tokens = std::map<std::string, std::vector<std::string>>;
struct Invalid {
    Error error;
};
[[noreturn]] void fail(const char *text, ErrorCode code = ErrorCode::invalid_input) {
    throw Invalid{{code, text}};
}
// Preflight budgets and duplicate keys before constructing an owning DOM.
struct Budget : nlohmann::json_sax<Json> {
    struct Context {
        bool object;
        std::set<std::string> keys;
        std::string key;
    };
    std::vector<Context> stack;
    std::size_t nodes = 0, text = 0;
    Tokens *tokens = nullptr;
    bool number(std::string s) {
        if (!node() || !characters(s.size()))
            return false;
        if (tokens && !stack.empty()) {
            if (stack.size() == 1 && stack[0].object)
                (*tokens)[stack[0].key].push_back(std::move(s));
            else if (stack.size() == 2 && stack[0].object && !stack[1].object)
                (*tokens)[stack[0].key].push_back(std::move(s));
        }
        return true;
    }
    bool node() { return ++nodes <= max_nodes; }
    bool characters(std::size_t n) {
        if (n > 2 * max_frame - text)
            return false;
        text += n;
        return true;
    }
    bool null() override { return node(); }
    bool boolean(bool) override { return node(); }
    bool number_integer(number_integer_t n) override { return number(std::to_string(n)); }
    bool number_unsigned(number_unsigned_t n) override { return number(std::to_string(n)); }
    bool number_float(number_float_t, const string_t &s) override { return number(s); }
    bool string(string_t &s) override { return node() && characters(s.size()); }
    bool binary(binary_t &) override { return false; }
    bool start_object(std::size_t) override {
        if (!node() || stack.size() == max_depth)
            return false;
        stack.push_back({true, {}, {}});
        return true;
    }
    bool key(string_t &s) override {
        if (stack.empty() || !stack.back().object || !characters(s.size()) ||
            !stack.back().keys.insert(s).second)
            return false;
        stack.back().key = s;
        return true;
    }
    bool end_object() override {
        stack.pop_back();
        return true;
    }
    bool start_array(std::size_t) override {
        if (!node() || stack.size() == max_depth)
            return false;
        stack.push_back({false, {}, {}});
        return true;
    }
    bool end_array() override {
        stack.pop_back();
        return true;
    }
    bool parse_error(std::size_t, const std::string &, const nlohmann::detail::exception &) override {
        return false;
    }
};
Json parse(std::string_view s, Tokens *tokens = nullptr) {
    if (s.empty() || s.size() > max_frame || !validUtf8Text(std::string(s)))
        fail("JSON byte/UTF-8 budget failed", ErrorCode::resource_limit);
    Budget budget;
    budget.tokens = tokens;
    if (!Json::sax_parse(s.begin(), s.end(), &budget))
        fail("JSON syntax, duplicate key, depth or node budget failed");
    auto value = Json::parse(s.begin(), s.end());
    if (!value.is_object())
        fail("Expected JSON object");
    return value;
}
void object(const Json &j, std::initializer_list<const char *> required,
            std::initializer_list<const char *> optional = {}) {
    if (!j.is_object())
        fail("Expected object");
    std::set<std::string> keys;
    for (auto key : required) {
        if (!j.contains(key))
            fail("Required field missing");
        keys.insert(key);
    }
    for (auto key : optional)
        keys.insert(key);
    for (auto it = j.begin(); it != j.end(); ++it)
        if (!keys.count(it.key()))
            fail("Unknown object field");
}
std::string text(const Json &j, std::size_t limit = max_id) {
    if (!j.is_string())
        fail("Expected string");
    auto value = j.get<std::string>();
    if (value.empty() || value.size() > limit || !validUtf8Text(value))
        fail("Identifier/string budget failed", ErrorCode::resource_limit);
    return value;
}
template <class T> T integer(const Json &j, const std::string &token) {
    if (!j.is_number() || token.empty())
        fail("Expected exact integer number");
    auto canonical = canonicalInteger(token);
    if (std::holds_alternative<Error>(canonical))
        fail("Nonintegral/unsupported exact integer");
    const auto &s = std::get<std::string>(canonical);
    T value = 0;
    auto result = std::from_chars(s.data(), s.data() + s.size(), value);
    if (result.ec != std::errc{} || result.ptr != s.data() + s.size())
        fail("Integer outside supported exact domain", ErrorCode::unsupported_domain);
    return value;
}
double real(const Json &j, const std::string &token = {}) {
    if (!j.is_number())
        fail("Expected number");
    double v = j.get<double>();
    if (!std::isfinite(v) || v < 0)
        fail("Invalid nonnegative real");
    if (v == 0 && !token.empty() &&
        token.substr(0, token.find_first_of("eE")).find_first_of("123456789") != std::string::npos)
        fail("Nonzero real underflow is unsupported", ErrorCode::unsupported_domain);
    return v;
}
std::uint64_t sequence(const Json &j) {
    auto s = text(j, 20);
    if (s.size() > 1 && s.front() == '0')
        fail("Sequence must be canonical decimal text");
    std::uint64_t value = 0;
    auto r = std::from_chars(s.data(), s.data() + s.size(), value);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size())
        fail("Invalid exact sequence");
    return value;
}
template <class T, class F> Result<T> guarded(F operation) {
    try {
        return operation();
    } catch (const Invalid &e) {
        return e.error;
    } catch (const std::bad_alloc &) {
        return Error{ErrorCode::resource_limit, "JSON allocation failed"};
    } catch (const nlohmann::json::exception &) {
        return Error{ErrorCode::invalid_input, "Invalid JSON value"};
    }
}
std::string dump(Json j) {
    auto s = j.dump();
    if (s.size() > max_frame)
        fail("Serialized JSON exceeds frame budget", ErrorCode::resource_limit);
    return s;
}
} // namespace
Result<std::string> encodeMessage(const Message &m) {
    return guarded<std::string>([&] {
        text(Json(m.type), 32);
        text(Json(m.session), 64);
        parse(m.payload);
        return dump(Json{{"version", m.version},
                         {"type", m.type},
                         {"session", m.session},
                         {"sequence", std::to_string(m.sequence)},
                         {"reply_to", std::to_string(m.reply_to)},
                         {"payload_json", m.payload}});
    });
}
Result<Message> decodeMessage(std::string_view s) {
    return guarded<Message>([&] {
        auto j = parse(s);
        object(j, {"version", "type", "session", "sequence", "reply_to", "payload_json"});
        if (!j["version"].is_number_unsigned() ||
            j["version"].get<std::uint64_t>() > std::numeric_limits<unsigned>::max())
            fail("Invalid protocol version type");
        Message m{j["version"].get<unsigned>(), text(j["type"], 32),     text(j["session"], 64),
                  sequence(j["sequence"]),      sequence(j["reply_to"]), text(j["payload_json"], max_frame)};
        parse(m.payload);
        return m;
    });
}
Result<void> emptyPayload(std::string_view s) {
    return guarded<void>([&]() -> Result<void> {
        auto j = parse(s);
        if (!j.empty())
            fail("Control payload must be empty object");
        return std::monostate{};
    });
}
Result<SimulationConfig> decodeConfiguration(std::string_view s) {
    return guarded<SimulationConfig>([&]() -> Result<SimulationConfig> {
        // Keep original numeric lexemes for the existing exact-seed decoder.
        parse(s);
        auto result = decodeConfig(s);
        if (auto *e = std::get_if<Error>(&result))
            return *e;
        const auto &c = std::get<SimulationConfig>(result);
        for (const auto &car : c.building.elevators)
            text(Json(car.id));
        return result;
    });
}
Result<OnlineRequest> decodeRequest(std::string_view s) {
    return guarded<OnlineRequest>([&] {
        Tokens tokens;
        auto j = parse(s, &tokens);
        object(j, {"request_id", "time_s", "src", "dst"});
        return OnlineRequest{text(j["request_id"]),
                             real(j["time_s"], tokens["time_s"].empty() ? "" : tokens["time_s"][0]),
                             integer<Floor>(j["src"], tokens["src"].empty() ? "" : tokens["src"][0]),
                             integer<Floor>(j["dst"], tokens["dst"].empty() ? "" : tokens["dst"][0])};
    });
}
Result<ElevatorState> decodeState(std::string_view s) {
    return guarded<ElevatorState>([&] {
        Tokens tokens;
        auto j = parse(s, &tokens);
        object(j, {"elevator_id", "time_s", "floor", "queue"}, {"persons", "load_kg"});
        ElevatorState state{text(j["elevator_id"]),
                            real(j["time_s"], tokens["time_s"].empty() ? "" : tokens["time_s"][0]),
                            integer<Floor>(j["floor"], tokens["floor"].empty() ? "" : tokens["floor"][0]),
                            {},
                            std::nullopt,
                            std::nullopt};
        if (!j["queue"].is_array() || j["queue"].size() > core_limits.queue_entries)
            fail("Queue budget/type failed", ErrorCode::resource_limit);
        if (tokens["queue"].size() != j["queue"].size())
            fail("Queue must contain integers");
        for (std::size_t i = 0; i < j["queue"].size(); ++i)
            state.queue.push_back(integer<Floor>(j["queue"][i], tokens["queue"][i]));
        if (j.contains("persons"))
            state.persons =
                integer<std::uint64_t>(j["persons"], tokens["persons"].empty() ? "" : tokens["persons"][0]);
        if (j.contains("load_kg"))
            state.load_kg = real(j["load_kg"], tokens["load_kg"].empty() ? "" : tokens["load_kg"][0]);
        return state;
    });
}
Result<Response> decodeResponse(std::string_view s) {
    return guarded<Response>([&] {
        auto j = parse(s);
        object(j, {"request_id", "elevator_id"});
        return Response{text(j["request_id"]), text(j["elevator_id"])};
    });
}
Result<std::string> requestJson(const OnlineRequest &r) {
    return guarded<std::string>([&] {
        text(Json(r.request_id));
        real(Json(r.time_s));
        return dump(Json{{"request_id", r.request_id}, {"time_s", r.time_s}, {"src", r.src}, {"dst", r.dst}});
    });
}
Result<std::string> stateJson(const ElevatorState &s) {
    return guarded<std::string>([&] {
        text(Json(s.elevator_id));
        real(Json(s.time_s));
        Json j{{"elevator_id", s.elevator_id}, {"time_s", s.time_s}, {"floor", s.floor}, {"queue", s.queue}};
        if (s.persons)
            j["persons"] = *s.persons;
        if (s.load_kg) {
            real(Json(*s.load_kg));
            j["load_kg"] = *s.load_kg;
        }
        return dump(j);
    });
}
Result<std::string> responseJson(const Response &r) {
    return guarded<std::string>([&] {
        text(Json(r.request_id));
        text(Json(r.elevator_id));
        return dump(Json{{"request_id", r.request_id}, {"elevator_id", r.elevator_id}});
    });
}
std::string errorJson(const Error &e, bool uncertain) {
    return Json{
        {"code", int(e.code)}, {"message", e.message.substr(0, 256)}, {"decision_may_exist", uncertain}}
        .dump();
}
} // namespace smartelevator::transport
