#include "smartelevator/tcp_transport.hpp"
#include <iostream>
#include <stdexcept>

using namespace smartelevator;
using namespace smartelevator::transport;

namespace {
template<class T> T checked(std::variant<T, Error> result) {
    if (auto* error = std::get_if<Error>(&result))
        throw std::runtime_error(error->message);
    return std::get<T>(std::move(result));
}
}

// Controlled test server only. The ordinary client correctly stops at its own
// admission limit; exercise the peer's independent limit using valid wire frames.
void validatePeer(TcpSocket& socket, const std::string& configuration) {
    AllocatorSession oracle;
    std::uint64_t commandSequence = 0, replySequence = 0;
    auto exchange = [&](const std::string& kind, const std::string& body, bool expectLimit = false) {
        Message command{1, kind, "ClosureCheck", ++commandSequence, 0, body};
        auto prediction = oracle.handle(command);
        std::string expectedType, expectedBody;
        if (expectLimit) {
            auto* error = std::get_if<Error>(&prediction);
            if (!error || error->code != ErrorCode::resource_limit ||
                error->message != "Request history admission failed")
                throw std::runtime_error("Host oracle missed the history boundary");
            expectedType = "ERROR";
            expectedBody = errorJson(*error, true);
        } else if (auto reply = checked(std::move(prediction))) {
            expectedType = reply->type;
            expectedBody = reply->payload;
        }
        auto bytes = checked(encodeFrame(checked(encodeMessage(command))));
        auto start = std::chrono::steady_clock::now();
        checked(socket.send(bytes));
        if (expectedType.empty())
            return std::string{};
        auto raw = checked(socket.receive());
        auto elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-start);
        auto actual = checked(decodeMessage(raw));
        if (actual.version != 1 || actual.session != command.session ||
            actual.sequence != ++replySequence || actual.reply_to != command.sequence ||
            actual.type != expectedType || actual.payload != expectedBody)
            throw std::runtime_error("Peer disagreed with the host oracle at command " +
                                     std::to_string(command.sequence));
        if (kind == "REQUEST")
            std::cout << actual.type << " " << actual.payload << " rtt_ms=" << elapsed.count() << '\n';
        return actual.payload;
    };
    exchange("HELLO","{}");
    exchange("CONFIG",configuration);
    auto observe = [&](unsigned i) {
        exchange("OBS_BEGIN","{}");
        for (std::string id : {"Z","B","A"}) {
            bool distant = i % 2 == 0 ? id == "Z" : id == "B";
            exchange("OBS",checked(stateJson({id,double(i),distant ? 5 : 0,{},0,0})));
        }
        exchange("OBS_END","{}");
    };
    auto request = [&](unsigned i, const std::string& expected) {
        OnlineRequest req{"R"+std::to_string(i),double(i),0,2};
        auto actual = checked(decodeResponse(exchange("REQUEST",checked(requestJson(req)))));
        if (actual.elevator_id != expected || actual.request_id != req.request_id)
            throw std::runtime_error("Analytical fixture expectation failed");
    };
    for (unsigned i=0; i<64; ++i) {
        observe(i);
        if (i == 1)
            request(0,"A"); // Changed observations now favor Z for a fresh request.
        request(i,i%2==0 ? "A" : "Z");
    }
    request(0,"A");
    observe(64);
    exchange("REQUEST",checked(requestJson({"R64",64,0,2})),true);
    std::cout << "PASS 64 new choices, two retained replays and explicit history rejection\n";
}
