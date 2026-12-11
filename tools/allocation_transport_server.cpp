#include "smartelevator/tcp_transport.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
using namespace smartelevator;
using namespace smartelevator::transport;
void validatePeer(TcpSocket &socket, const std::string &configuration);
int main(int argc, char **argv) {
    try {
        const bool validation = argc > 1 && std::string(argv[argc - 1]) == "--validate-history";
        if (validation)
            --argc;
        if (argc != 3 && argc != 5) {
            std::cerr
                << "Usage: allocation_transport_server CONFIG.json PORT [--bind-private RFC1918_IPV4] [--validate-history]\n";
            return 2;
        }
        auto require = [](auto result) {
            if (auto *e = std::get_if<Error>(&result))
                throw std::runtime_error(e->message);
            return std::get<0>(std::move(result));
        };
        std::size_t used = 0;
        auto port = std::stoul(argv[2], &used);
        if (used != std::string(argv[2]).size() || port > 65535)
            return 2;
        std::string bind = "127.0.0.1";
        if (argc == 5) {
            if (std::string(argv[3]) != "--bind-private")
                return 2;
            bind = argv[4];
        }
        std::ifstream in(argv[1], std::ios::binary);
        if (!in)
            throw std::runtime_error("Cannot read configuration");
        std::string raw;
        char block[1024];
        while (in.read(block, sizeof(block)) || in.gcount()) {
            raw.append(block, std::size_t(in.gcount()));
            if (raw.size() > max_frame)
                throw std::runtime_error("Configuration exceeds transport admission");
        }
        auto config = require(decodeConfiguration(raw));
        auto listener = require(TcpListener::open(static_cast<std::uint16_t>(port), bind, argc == 5));
        std::cout << "Controlled nonphysical transport server " << bind << ':' << listener.port()
                  << std::endl;
        auto socket = require(listener.accept(60000));
        listener.close();
        if (validation) {
            validatePeer(socket, raw);
            return 0;
        }
        RemoteProtocolClient client(std::move(socket), "ControlledSession1");
        require(client.hello());
        require(client.configure(raw));
        std::vector<ElevatorState> states;
        for (const auto &car : config.building.elevators)
            states.push_back({car.id, 0, car.initial_floor, {}, std::nullopt, std::nullopt});
        const auto &floors = config.building.elevators.front().floors;
        if (floors.size() < 2)
            throw std::runtime_error("Harness needs two service floors on first elevator");
        for (unsigned i = 0; i < 2; ++i) {
            require(client.observations(states));
            OnlineRequest request{"Transport" + std::to_string(i + 1), double(i), floors.at(0), floors.at(1)};
            require(client.submit(request));
            auto response = require(client.receiveResponse());
            std::cout << response.request_id << " -> " << response.elevator_id << '\n';
        }
        require(client.close());
        std::cout << "PASS host protocol exchange; not physical simulation or ESP32 evidence\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
