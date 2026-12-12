#include "smartelevator/tcp_transport.hpp"
#include <iostream>
#include <thread>
using namespace smartelevator;
using namespace smartelevator::transport;
int main(int argc, char **argv) {
    try {
        if (argc != 4)
            return 2;
        auto take = [](auto r) {
            if (auto *e = std::get_if<Error>(&r))
                throw std::runtime_error(e->message);
            return std::get<0>(std::move(r));
        };
        auto socket = take(TcpSocket::connect(argv[1], static_cast<std::uint16_t>(std::stoul(argv[2]))));
        AllocatorSession peer;
        unsigned batches = 0;
        const std::string mode = argv[3];
        for (;;) {
            auto message = take(decodeMessage(take(socket.receive())));
            if (mode == "trace_delay" && (message.session.size() != 36 || message.session.substr(0,4) != "TE1_"))
                throw std::runtime_error("Traced GUI session missing on the existing wire envelope");
            if (mode == "untraced" && message.session != "LiveSimulator1")
                throw std::runtime_error("Untraced session unexpectedly requested diagnostics");
            auto handled = peer.handle(message);
            if (auto *e = std::get_if<Error>(&handled))
                throw std::runtime_error(e->message);
            auto reply = std::get<std::optional<Message>>(std::move(handled));
            if (message.type == "OBS_END" && ++batches == 3 && mode == "obs_timeout")
                std::this_thread::sleep_for(std::chrono::milliseconds(5300));
            if (message.type == "REQUEST") {
                if (mode == "drop") {
                    socket.close();
                    return 0;
                }
                if (mode == "delay" || mode == "trace_delay")
                    std::this_thread::sleep_for(std::chrono::milliseconds(300));
                if (mode == "blocked")
                    std::this_thread::sleep_for(std::chrono::seconds(2));
                if (mode == "malformed")
                    reply->payload = R"({"request_id":"wrong","elevator_id":"A"})";
                if (mode == "application_error") {
                    reply->type = "ERROR";
                    reply->payload =
                        errorJson({ErrorCode::session_fault, "Controlled application failure"}, true);
                }
            }
            if (reply)
                take(socket.send(take(encodeFrame(take(encodeMessage(*reply))))));
            if (peer.state() == AllocatorSession::State::closed)
                return 0;
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
