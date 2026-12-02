#include "smartelevator/tcp_transport.hpp"
#include <iostream>
using namespace smartelevator;
using namespace smartelevator::transport;
int main(int argc, char **argv) {
    try {
        if (argc != 3 && argc != 4) {
            std::cerr << "Usage: allocation_transport_peer IPV4 PORT [--allow-private]\n";
            return 2;
        }
        std::string ip = argv[1];
        if (ip != "127.0.0.1" && (argc != 4 || std::string(argv[3]) != "--allow-private" || !privateIpv4(ip)))
            return 2;
        std::size_t used = 0;
        auto port = std::stoul(argv[2], &used);
        if (used != std::string(argv[2]).size() || port == 0 || port > 65535)
            return 2;
        auto connected = TcpSocket::connect(ip, static_cast<std::uint16_t>(port));
        if (auto *e = std::get_if<Error>(&connected))
            throw std::runtime_error(e->message);
        auto socket = std::get<TcpSocket>(std::move(connected));
        auto result = serveAllocator(socket);
        if (auto *e = std::get_if<Error>(&result))
            throw std::runtime_error(e->message);
        std::cout << "PASS real host allocation peer; this is not ESP32 execution\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
