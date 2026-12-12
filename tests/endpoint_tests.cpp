#include "smartelevator/remote_allocation.hpp"
#include "smartelevator/tcp_transport.hpp"
#include <cstdlib>
#include <fstream>
#include <future>
#include <iostream>
#include <thread>
using namespace smartelevator;
namespace {
unsigned assertions = 0;
void check(bool v) {
    ++assertions;
    if (!v)
        throw std::runtime_error("Endpoint assertion failed");
}
template <class T> T take(std::variant<T, Error> v) {
    if (auto *e = std::get_if<Error>(&v))
        throw std::runtime_error(e->message);
    ++assertions;
    return std::get<T>(std::move(v));
}
void good(Result<void> r) {
    if (auto *e = std::get_if<Error>(&r))
        throw std::runtime_error(e->message);
    ++assertions;
}
EndpointEvent wait(AllocationEndpoint &endpoint) {
    auto until = std::chrono::steady_clock::now() + std::chrono::seconds(8);
    for (;;) {
        auto s = take(endpoint.sample());
        if (s.completion)
            return std::move(*s.completion);
        if (std::chrono::steady_clock::now() > until)
            throw std::runtime_error("Endpoint test deadline");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
} // namespace
int main(int argc, char **argv) {
    try {
        if (argc != 2)
            return 2;
        std::ifstream file(argv[1]);
        std::string raw((std::istreambuf_iterator<char>(file)), {});
        auto config = take(transport::decodeConfiguration(raw));
        if (const char* ip = std::getenv("SMART_ELEVATOR_TEST_PRIVATE_IPV4")) {
            // The callback deliberately waits until sample() has delivered the response.
            // It must never delay that delivery or change its timestamp.
            std::promise<void> entered, release;
            auto released=release.get_future();
            RemoteTraceOptions trace{"TE1_0123456789abcdef0123456789abcdef",
                [&](const Response&, double){entered.set_value();released.wait_for(std::chrono::seconds(3));}};
            auto traced=take(makeRemoteEndpoint(0,std::string(ip),std::move(trace)));
            auto peer=std::async(std::launch::async,[ip,port=traced->port()]()->Result<void>{
                auto connection=transport::TcpSocket::connect(ip,port);
                if(auto* error=std::get_if<Error>(&connection))return *error;
                return transport::serveAllocator(std::get<transport::TcpSocket>(connection));
            });
            good(traced->configure(config,raw));
            check(wait(*traced).kind==EndpointKind::configured);
            std::vector<ElevatorState> observed;
            for(const auto& car:config.building.elevators)
                observed.push_back({car.id,0,car.initial_floor,{},std::nullopt,std::nullopt});
            good(traced->observations(std::move(observed)));
            check(wait(*traced).kind==EndpointKind::observations);
            const auto& floors=config.building.elevators.front().floors;
            good(traced->submit({"Recorded",0,floors.at(0),floors.at(1)}));
            check(entered.get_future().wait_for(std::chrono::seconds(3))==std::future_status::ready);
            auto receipt=take(traced->sample()).completion;
            release.set_value();
            // Close or cancel before declaring a test failure so the peer always terminates.
            if(receipt){good(traced->close());check(wait(*traced).kind==EndpointKind::closed);}
            else traced->stop();
            peer.wait();
            check(receipt && receipt->kind==EndpointKind::response && receipt->response &&
                  receipt->response->request_id=="Recorded");
        }
        for (const std::string address : {"", "localhost", "127.0.0.1", "0.0.0.0", "8.8.8.8",
                                          "169.254.1.1", "172.32.0.1", "::1", "10.0.0.256"}) {
            auto rejected = makeRemoteEndpoint(0, address);
            check(std::holds_alternative<Error>(rejected));
            check(std::get<Error>(rejected).code == ErrorCode::invalid_input);
        }
        if (const char* ip = std::getenv("SMART_ELEVATOR_TEST_PRIVATE_IPV4")) {
            // Use an explicitly selected host-only interface and a kernel-assigned port.
            auto lan = take(makeRemoteEndpoint(0, std::string(ip)));
            auto conflict = makeRemoteEndpoint(lan->port(), std::string(ip));
            check(std::holds_alternative<Error>(conflict));
            check(std::get<Error>(conflict).code == ErrorCode::io);
            // The exact same port can simultaneously be bound on loopback only
            // when the private listener has not claimed the wildcard address.
            auto loopback = take(makeRemoteEndpoint(lan->port()));
            check(loopback->port() == lan->port());
        }
        auto endpoint = take(makeRemoteEndpoint());
        auto port = endpoint->port();
        auto peer = std::async(std::launch::async, [port]()->Result<void> {
            auto connected=transport::TcpSocket::connect("127.0.0.1",port);
            if(auto* e=std::get_if<Error>(&connected))return *e;
            auto socket=std::get<transport::TcpSocket>(std::move(connected));
            return transport::serveAllocator(socket);
        });
        good(endpoint->configure(config, raw));
        check(wait(*endpoint).kind == EndpointKind::configured);
        check(endpoint->ready());
        std::vector<ElevatorState> states;
        for (const auto &car : config.building.elevators)
            states.push_back({car.id, 0, car.initial_floor, {}, std::nullopt, std::nullopt});
        good(endpoint->observations(states));
        check(wait(*endpoint).kind == EndpointKind::observations);
        const auto &floors = config.building.elevators[0].floors;
        good(endpoint->submit({"Endpoint1", 0, floors.at(0), floors.at(1)}));
        auto event = wait(*endpoint);
        check(event.response && event.response->request_id == "Endpoint1");
        good(endpoint->close());
        check(wait(*endpoint).kind == EndpointKind::closed);
        good(peer.get());
        endpoint.reset();
        auto start = std::chrono::steady_clock::now();
        endpoint = take(makeRemoteEndpoint(0, 60000));
        good(endpoint->configure(config, raw));
        endpoint.reset();
        check(std::chrono::steady_clock::now() - start < std::chrono::seconds(1));
        std::cout << assertions << " endpoint/real TCP/cancellation assertions passed\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
