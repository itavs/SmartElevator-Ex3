#include "smartelevator/tcp_transport.hpp"

namespace smartelevator::transport {
Result<void> serveAllocator(TcpSocket &socket, SessionTrace* available) {
    AllocatorSession session(available);
    std::uint64_t outgoing = 1;
    for (;;) {
        auto frame = socket.receive();
        if (auto *e = std::get_if<Error>(&frame)) {
            session.connectionLost();
            socket.close();
            return *e;
        }
        auto message = decodeMessage(std::get<std::string>(frame));
        if (auto *e = std::get_if<Error>(&message)) {
            session.connectionLost();
            socket.close();
            return *e;
        }
        const auto &m = std::get<Message>(message);
        auto result = session.handle(m);
        if (auto *e = std::get_if<Error>(&result)) {
            auto encoded =
                encodeMessage({1, "ERROR", m.session, outgoing, m.sequence,
                               errorJson(*e, m.type == "REQUEST" || session.lastDecision().has_value())});
            if (auto *text = std::get_if<std::string>(&encoded)) {
                auto bytes = encodeFrame(*text);
                if (auto *wire = std::get_if<std::string>(&bytes))
                    socket.send(*wire);
            }
            socket.close();
            return *e;
        }
        auto &reply = std::get<std::optional<Message>>(result);
        if (reply) {
            auto text = encodeMessage(*reply);
            if (auto *e = std::get_if<Error>(&text)) {
                socket.close();
                return *e;
            }
            auto bytes = encodeFrame(std::get<std::string>(text));
            if (auto *e = std::get_if<Error>(&bytes)) {
                socket.close();
                return *e;
            }
            auto sent = socket.send(std::get<std::string>(bytes));
            if (auto *e = std::get_if<Error>(&sent)) {
                session.connectionLost();
                return *e;
            }
            ++outgoing;
        }
        if (session.state() == AllocatorSession::State::closed) {
            socket.close();
            return std::monostate{};
        }
    }
}
} // namespace smartelevator::transport
