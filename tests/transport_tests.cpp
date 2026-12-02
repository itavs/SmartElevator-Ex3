#include "json.hpp"
#include "smartelevator/tcp_transport.hpp"
#include <future>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <thread>
using namespace smartelevator;
using namespace smartelevator::transport;
namespace {
std::size_t assertions = 0;
void check(bool b, const char *label) {
    ++assertions;
    if (!b)
        throw std::runtime_error(label);
}
template <class T> T take(std::variant<T, Error> value) {
    if (auto *e = std::get_if<Error>(&value))
        throw std::runtime_error(e->message);
    ++assertions;
    return std::get<T>(std::move(value));
}
void good(Result<void> value) {
    if (auto *e = std::get_if<Error>(&value))
        throw std::runtime_error(e->message);
    ++assertions;
}
template <class T> void bad(const T &value) {
    check(std::holds_alternative<Error>(value), "Expected explicit rejection");
}
std::string configuration() {
    return R"({"seed":900719925474099312345678901234567890,"building":{"name":"Transport","address":"Test only","floors":{"min":-2,"max":10},"metadata":{"building_type":"office","lobby_floor":0,"occupants":10,"timezone":"Asia/Jerusalem","notes":"Human text"},"elevators":[{"id":"A","floors":[-2,0,3,5,10],"initial_floor":0,"max_weight_kg":500,"max_persons":5,"door_open_s":1,"door_close_s":1,"max_speed_floors_per_s":1,"acceleration_floors_per_s2":1,"boarding_time_s":{"mean":1,"std":0,"min":0}},{"id":"B","floors":{"min":-2,"max":10},"initial_floor":5,"max_weight_kg":500,"max_persons":5,"door_open_s":1,"door_close_s":1,"max_speed_floors_per_s":1,"acceleration_floors_per_s2":1,"boarding_time_s":{"mean":1,"std":0,"min":0}}]}})";
}
std::vector<ElevatorState> states(double time = 0) {
    return {{"A", time, 0, {}, std::nullopt, std::nullopt}, {"B", time, 5, {}, std::nullopt, std::nullopt}};
}
struct Session {
    AllocatorSession peer;
    std::uint64_t next = 1;
    Message message(std::string type, std::string payload = "{}") {
        return {1, std::move(type), "S", next++, 0, std::move(payload)};
    }
    std::optional<Message> send(std::string type, std::string payload = "{}") {
        return take(peer.handle(message(std::move(type), std::move(payload))));
    }
    void setup() {
        check(send("HELLO")->type == "HELLO_ACK", "HELLO acknowledgment");
        check(send("CONFIG", configuration())->type == "CONFIG_READY", "Actual configuration readiness");
    }
    void batch(double time = 0) {
        check(!send("OBS_BEGIN"), "Begin has no premature readiness");
        for (const auto &state : states(time))
            check(!send("OBS", take(stateJson(state))), "State has no premature acknowledgment");
        check(send("OBS_END")->type == "OBS_APPLIED", "Complete batch acknowledged");
    }
};
// No test assertions run in the peer thread; errors return through future.
template <class F, class P>
void exchange(F client_operation, P peer_operation, bool expect_peer_success = true) {
    auto listener = take(TcpListener::open());
    const auto port = listener.port();
    auto future = std::async(std::launch::async, [port, peer_operation]() -> Result<void> {
        auto connected = TcpSocket::connect("127.0.0.1", port);
        if (auto *e = std::get_if<Error>(&connected))
            return *e;
        auto socket = std::get<TcpSocket>(std::move(connected));
        return peer_operation(socket);
    });
    {
        auto socket = take(listener.accept());
        listener.close();
        client_operation(socket);
    }
    auto status = future.get();
    if (expect_peer_success)
        good(status);
}
void frames() {
    const auto frame = take(encodeFrame("{}"));
    check(frame.size() == 6 && frame[3] == 2, "Big-endian frame length");
    FrameDecoder decoder;
    std::size_t delivered = 0;
    for (char c : frame) {
        auto values = take(decoder.feed(std::string_view(&c, 1)));
        delivered += values.size();
        if (!values.empty())
            check(values[0] == "{}", "One-byte exact frame");
    }
    check(delivered == 1, "One-byte delivery count");
    good(decoder.finish());
    FrameDecoder coalesced;
    auto many = take(coalesced.feed(frame + frame + frame));
    check(many.size() == 3, "Coalesced frames");
    FrameDecoder fragments;
    check(take(fragments.feed(std::string_view(frame).substr(0, 3))).empty(), "Fragmented prefix");
    check(take(fragments.feed(std::string_view(frame).substr(3, 2))).empty(), "Fragmented payload");
    check(take(fragments.feed(std::string_view(frame).substr(5))).size() == 1, "Fragment completion");
    for (const auto &prefix :
         {std::string(4, '\0'), std::string(4, char(255)), std::string("\0\0\x20\x01", 4)}) {
        FrameDecoder invalid;
        bad(invalid.feed(prefix));
        check(invalid.buffered() == 0 && invalid.failed(), "Reject length before payload allocation");
        bad(invalid.feed(frame));
    }
    FrameDecoder truncated;
    take(truncated.feed(std::string_view(frame).substr(0, 2)));
    bad(truncated.finish());
    FrameDecoder truncated_payload;
    take(truncated_payload.feed(std::string_view(frame).substr(0, 5)));
    bad(truncated_payload.finish());
    FrameDecoder utf8;
    bad(utf8.feed(std::string("\0\0\0\1\xff", 5)));
    FrameDecoder boundary;
    check(take(boundary.feed(take(encodeFrame(std::string(max_frame, 'a')))))[0].size() == max_frame,
          "Exact frame budget");
    bad(encodeFrame(std::string(max_frame + 1, 'a')));
    bad(encodeFrame(""));
}
void codecs() {
    Message original{1, "CONFIG", "Session", 9007199254740993ULL, 0, configuration()};
    auto encoded = take(encodeMessage(original));
    auto decoded = take(decodeMessage(encoded));
    check(decoded.sequence == original.sequence && decoded.payload == original.payload,
          "Lossless sequence and raw contractual JSON");
    auto config = take(decodeConfiguration(decoded.payload));
    check(config.seed == "900719925474099312345678901234567890", "Exact huge seed");
    check(config.building.address && config.building.metadata &&
              config.building.elevators[0].floors.values.size() == 5,
          "Optional/range/sparse configuration preserved");
    auto j = nlohmann::json::parse(encoded);
    j["sequence"] = 1;
    bad(decodeMessage(j.dump()));
    j = nlohmann::json::parse(encoded);
    j["extra"] = true;
    bad(decodeMessage(j.dump()));
    bad(decodeMessage("{"));
    bad(decodeMessage("{\"version\":1,\"version\":1}"));
    j = nlohmann::json::parse(encoded);
    j["payload_json"] = "{";
    bad(decodeMessage(j.dump()));
    j = nlohmann::json::parse(encoded);
    j["sequence"] = "18446744073709551616";
    bad(decodeMessage(j.dump()));
    auto request =
        take(decodeRequest(R"({"request_id":"R","time_s":1.5,"src":9007199254740993.0,"dst":-2e0})"));
    check(request.src == 9007199254740993LL && request.dst == -2,
          "Exact integral decimal/exponent floors without double rounding");
    check(take(decodeRequest(take(requestJson(request)))).src == request.src, "Exact floor round trip");
    auto state = states()[0];
    state.queue = {-2, 0, 0, 3};
    state.persons = 2;
    state.load_kg = 140.25;
    auto recovered = take(decodeState(take(stateJson(state))));
    check(recovered.queue == state.queue && recovered.persons == 2 && recovered.load_kg == 140.25,
          "State order and optional occupancy");
    check(!take(decodeState(take(stateJson(states()[0])))).persons, "Absent occupancy remains unknown");
    check(take(decodeState(
                   R"({"elevator_id":"A","time_s":0,"floor":0,"queue":[],"persons":18446744073709551615})"))
                  .persons == std::numeric_limits<std::uint64_t>::max(),
          "Exact uint64 persons");
    bad(decodeRequest(R"({"request_id":"R","time_s":-1,"src":0,"dst":1})"));
    bad(decodeRequest(R"({"request_id":"R","time_s":1e-400,"src":0,"dst":1})"));
    bad(decodeRequest(R"({"request_id":"R","time_s":-1e-400,"src":0,"dst":1})"));
    bad(decodeState(R"({"elevator_id":"A","time_s":0,"floor":0,"queue":[],"load_kg":1e-400})"));
    bad(decodeRequest(R"({"request_id":"R","time_s":0,"src":1.5,"dst":2})"));
    bad(decodeState(R"({"elevator_id":"A","time_s":0,"floor":0,"queue":["0"]})"));
    bad(decodeResponse(R"({"request_id":"R","elevator_id":"A","route":[]})"));
    std::string id = u8"Quoted,\"\u00e9";
    check(take(decodeResponse(take(responseJson({id, "A"})))).request_id == id,
          "UTF-8 identifier round trip");
    check(take(decodeRequest(take(requestJson({std::string(128, 'x'), 0, 0, 3})))).request_id.size() == 128,
          "Long admitted ID");
    bad(requestJson({std::string(129, 'x'), 0, 0, 3}));
    auto oversized = states()[0];
    oversized.queue.resize(65);
    bad(decodeState(take(stateJson(oversized))));
    auto bad_config = nlohmann::json::parse(configuration());
    bad_config["building"]["extra"] = 1;
    bad(decodeConfiguration(bad_config.dump()));
    auto too_deep = nlohmann::json::object();
    auto *cursor = &too_deep;
    for (unsigned i = 0; i < 14; ++i) {
        (*cursor)["x"] = nlohmann::json::object();
        cursor = &(*cursor)["x"];
    }
    bad(emptyPayload(too_deep.dump()));
}
void sessions() {
    {
        Session s;
        s.setup();
        s.batch();
        auto reply = s.send("REQUEST", take(requestJson({"Negative", 0, -2, 3})));
        check(take(decodeResponse(reply->payload)).request_id == "Negative",
              "Real negative/sparse endpoint allocation");
    }
    {
        Session s;
        s.setup();
        s.batch();
        bad(s.peer.handle(s.message("REQUEST", take(requestJson({"Impossible", 0, -2, 11})))));
        check(!s.peer.lastDecision(), "Invalid endpoint invents no assignment");
    }
    {
        Session s;
        s.send("HELLO");
        auto config = nlohmann::json::parse(configuration());
        while (config["building"]["elevators"].size() < 5) {
            auto car = config["building"]["elevators"][0];
            car["id"] = "E" + std::to_string(config["building"]["elevators"].size());
            config["building"]["elevators"].push_back(car);
        }
        bad(s.peer.handle(s.message("CONFIG", config.dump())));
        check(s.peer.state() == AllocatorSession::State::failed,
              "Oversized configuration never acknowledged ready");
    }
    {
        Session s;
        bad(s.peer.handle(s.message("REQUEST", take(requestJson({"R", 0, 0, 3})))));
        check(s.peer.state() == AllocatorSession::State::failed, "Failure is terminal");
    }
    {
        Session s;
        s.send("HELLO");
        bad(s.peer.handle(s.message("REQUEST", take(requestJson({"R", 0, 0, 3})))));
    }
    {
        Session s;
        s.setup();
        bad(s.peer.handle(s.message("REQUEST", take(requestJson({"R", 0, 0, 3})))));
    }
    for (unsigned variant = 0; variant < 4; ++variant) {
        Session s;
        auto m = s.message("HELLO");
        if (variant == 0)
            m.version = 2;
        if (variant == 1)
            m.sequence = 2;
        if (variant == 2)
            m.reply_to = 1;
        if (variant == 3)
            m.type = "UNKNOWN";
        bad(s.peer.handle(m));
    }
    {
        Session s;
        s.setup();
        auto m = s.message("OBS_BEGIN");
        m.session = "Other";
        bad(s.peer.handle(m));
    }
    {
        Session s;
        s.setup();
        s.send("OBS_BEGIN");
        s.send("OBS", take(stateJson(states()[0])));
        bad(s.peer.handle(s.message("OBS_END")));
        check(s.peer.appliedObservations() == 0, "Incomplete batch never applied");
    }
    {
        Session s;
        s.setup();
        s.send("OBS_BEGIN");
        auto a = take(stateJson(states()[0]));
        s.send("OBS", a);
        bad(s.peer.handle(s.message("OBS", a)));
        check(s.peer.appliedObservations() == 0, "Duplicate member never applied");
    }
    {
        Session s;
        s.setup();
        s.batch();
        auto result = s.send("REQUEST", take(requestJson({"R", 0, 0, 3})));
        check(take(decodeResponse(result->payload)).elevator_id == "A", "Real shared engine decision");
        auto replay = s.send("REQUEST", take(requestJson({"R", 0, 0, 3})));
        check(replay->payload == result->payload, "Exact Request replay");
        s.batch();
        check(s.peer.appliedObservations() == 4, "Fresh identical payloads applied once in new batch");
        check(s.send("REQUEST", take(requestJson({"S", 0, 0, 3})))->type == "RESPONSE",
              "Sequential decision after barrier");
    }
    {
        Session s;
        s.setup();
        s.batch();
        s.send("REQUEST", take(requestJson({"R", 0, 0, 3})));
        bad(s.peer.handle(s.message("REQUEST", take(requestJson({"S", 0, 0, 3})))));
        check(s.peer.lastDecision()->request_id == "R", "Final choice retained after failure");
    }
    {
        Session s;
        s.setup();
        s.batch();
        s.send("REQUEST", take(requestJson({"R", 0, 0, 3})));
        bad(s.peer.handle(s.message("REQUEST", take(requestJson({"R", 0, 0, 5})))));
        check(s.peer.lastDecision()->elevator_id == "A", "Conflicting replay never replaces final choice");
    }
    {
        Session s;
        s.setup();
        s.batch();
        s.send("REQUEST", take(requestJson({"R", 0, 0, 3})));
        auto old = Message{1, "OBS", "S", 4, 0, take(stateJson(states()[0]))};
        bad(s.peer.handle(old));
        check(s.peer.appliedObservations() == 2, "Duplicate old frame suppressed before core.observe");
    }
    {
        Session s;
        s.setup();
        s.batch(5);
        s.send("REQUEST", take(requestJson({"R", 5, 0, 3})));
        s.send("OBS_BEGIN");
        for (auto state : states(4))
            s.send("OBS", take(stateJson(state)));
        bad(s.peer.handle(s.message("OBS_END")));
    }
    {
        Session s;
        s.setup();
        for (unsigned i = 0; i < 64; ++i) {
            s.batch();
            s.send("REQUEST", take(requestJson({"R" + std::to_string(i), 0, 0, 3})));
        }
        s.batch();
        bad(s.peer.handle(s.message("REQUEST", take(requestJson({"Overflow", 0, 0, 3})))));
        check(s.peer.lastDecision()->request_id == "R63", "Resource rejection retains previous choice");
    }
}
void tcp() {
    bad(TcpListener::open(0, "0.0.0.0"));
    bad(TcpListener::open(0, "192.168.1.1"));
    bad(TcpListener::open(0, "8.8.8.8", true));
    auto real_peer = [](TcpSocket &socket) { return serveAllocator(socket); };
    exchange(
        [](TcpSocket &socket) {
            RemoteProtocolClient client(std::move(socket), "Loopback1");
            check(!client.ready(), "Initially not ready");
            good(client.hello());
            good(client.configure(configuration()));
            check(!client.ready(), "Config is not observation readiness");
            good(client.observations(states()));
            for (unsigned i = 0; i < 3; ++i) {
                if (i)
                    good(client.observations(states()));
                OnlineRequest r{"TCP" + std::to_string(i), 0, 0, 3};
                good(client.submit(r));
                check(client.pending().has_value(), "One pending request");
                auto response = take(client.receiveResponse());
                check(response.request_id == r.request_id && response.elevator_id == "A",
                      "Real TCP decision/correlation");
                good(client.submit(r));
                check(take(client.receiveResponse()).elevator_id == response.elevator_id, "TCP final replay");
            }
            good(client.close());
        },
        real_peer);
    exchange(
        [](TcpSocket &socket) {
            RemoteProtocolClient client(std::move(socket), "Dropped");
            good(client.hello());
            good(client.configure(configuration()));
            good(client.observations(states()));
            good(client.submit({"R", 0, 0, 3}));
            bad(client.receiveResponse());
            check(client.failed() && client.pending().has_value(),
                  "Disconnect retains unresolved Request uncertainty");
        },
        [](TcpSocket &socket) -> Result<void> {
            AllocatorSession peer;
            for (;;) {
                auto f = socket.receive();
                if (auto *e = std::get_if<Error>(&f))
                    return *e;
                auto m = decodeMessage(std::get<std::string>(f));
                if (auto *e = std::get_if<Error>(&m))
                    return *e;
                const auto &message = std::get<Message>(m);
                auto result = peer.handle(message);
                if (auto *e = std::get_if<Error>(&result))
                    return *e;
                if (message.type == "REQUEST") {
                    socket.close();
                    return std::monostate{};
                }
                auto &reply = std::get<std::optional<Message>>(result);
                if (reply) {
                    auto text = encodeMessage(*reply);
                    if (auto *e = std::get_if<Error>(&text))
                        return *e;
                    auto bytes = encodeFrame(std::get<std::string>(text));
                    if (auto *e = std::get_if<Error>(&bytes))
                        return *e;
                    auto sent = socket.send(std::get<std::string>(bytes));
                    if (auto *e = std::get_if<Error>(&sent))
                        return *e;
                }
            }
        });
    for (unsigned variant = 0; variant < 9; ++variant)
        exchange(
            [variant](TcpSocket &socket) {
                RemoteProtocolClient client(std::move(socket), "Malformed");
                good(client.hello());
                good(client.configure(configuration()));
                good(client.observations(states()));
                good(client.submit({"R", 0, 0, 3}));
                if (variant == 8) {
                    check(take(client.receiveResponse()).elevator_id == "A", "Initial final assignment");
                    good(client.submit({"R", 0, 0, 3}));
                }
                bad(client.receiveResponse());
                check(client.failed() && client.pending().has_value(),
                      "Malformed reply cannot certify allocation");
                if (variant == 8)
                    check(client.lastResponse()->elevator_id == "A",
                          "Changed eligible replay retains final A");
            },
            [variant](TcpSocket &socket) -> Result<void> {
                std::uint64_t outgoing = 1;
                unsigned requests = 0;
                for (;;) {
                    auto frame = socket.receive();
                    if (auto *e = std::get_if<Error>(&frame))
                        return *e;
                    auto m = decodeMessage(std::get<std::string>(frame));
                    if (auto *e = std::get_if<Error>(&m))
                        return *e;
                    const auto &command = std::get<Message>(m);
                    std::string type, payload = "{}";
                    if (command.type == "HELLO")
                        type = "HELLO_ACK";
                    else if (command.type == "CONFIG")
                        type = "CONFIG_READY";
                    else if (command.type == "OBS_END")
                        type = "OBS_APPLIED";
                    else if (command.type == "REQUEST") {
                        ++requests;
                        type = "RESPONSE";
                        payload = variant == 0   ? R"({"request_id":"Wrong","elevator_id":"A"})"
                                  : variant == 1 ? R"({"request_id":"R","elevator_id":"Missing"})"
                                                 : R"({"request_id":"R","elevator_id":"A"})";
                    } else
                        continue;
                    Message reply{1, type, command.session, outgoing++, command.sequence, payload};
                    if (command.type == "REQUEST") {
                        if (variant == 2)
                            reply.sequence += 1;
                        if (variant == 3)
                            reply.session = "Wrong";
                        if (variant == 4)
                            reply.payload = R"({"request_id":"R","elevator_id":"A","route":[]})";
                        if (variant == 5)
                            reply.reply_to = 1;
                        if (variant == 6)
                            reply.version = 2;
                        if (variant == 7)
                            reply.type = "OTHER";
                        if (variant == 8 && requests == 2)
                            reply.payload = R"({"request_id":"R","elevator_id":"B"})";
                    }
                    auto encoded = encodeMessage(reply);
                    if (auto *e = std::get_if<Error>(&encoded))
                        return *e;
                    auto bytes = encodeFrame(std::get<std::string>(encoded));
                    if (auto *e = std::get_if<Error>(&bytes))
                        return *e;
                    auto sent = socket.send(std::get<std::string>(bytes));
                    if (auto *e = std::get_if<Error>(&sent))
                        return *e;
                    if (command.type == "REQUEST" && (variant != 8 || requests == 2)) {
                        socket.close();
                        return std::monostate{};
                    }
                }
            });
    exchange([](TcpSocket &socket) { bad(socket.receive()); },
             [](TcpSocket &socket) -> Result<void> {
                 auto sent = socket.send(std::string("\0\0", 2));
                 socket.close();
                 return sent;
             });
    exchange([](TcpSocket &socket) { bad(socket.receive(20)); },
             [](TcpSocket &socket) -> Result<void> {
                 auto received = socket.receive();
                 if (auto *error = std::get_if<Error>(&received))
                     return *error;
                 return Error{ErrorCode::conflict, "Unexpected frame in timeout fixture"};
             },
             false);
    exchange(
        [](TcpSocket &socket) {
            RemoteProtocolClient client(std::move(socket), "OnePending");
            good(client.hello());
            good(client.configure(configuration()));
            good(client.observations(states()));
            good(client.submit({"R", 0, 0, 3}));
            bad(client.submit({"S", 0, 0, 3}));
            check(client.failed() && client.pending()->request_id == "R",
                  "A second pending Request fails closed without replacing the first");
        },
        real_peer, false);
    for (unsigned i = 0; i < 10; ++i)
        exchange(
            [](TcpSocket &socket) {
                RemoteProtocolClient client(std::move(socket), "Cleanup");
                good(client.hello());
                good(client.close());
            },
            real_peer);
}
} // namespace
int main() {
    try {
        frames();
        codecs();
        sessions();
        tcp();
        std::cout << assertions
                  << " protocol/real-loopback assertions passed; no hardware evidence claimed\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
