#include "process_peer.hpp"
#include "smartelevator/output_csv.hpp"
#include "smartelevator/remote_allocation.hpp"
#include "smartelevator/run_coordinator.hpp"
#include <iostream>
#include <thread>
using namespace smartelevator;
namespace {
template <class T> T take(std::variant<T, Error> value) {
    if (auto *e = std::get_if<Error>(&value))
        throw std::runtime_error(e->message);
    return std::get<T>(std::move(value));
}
void good(Result<void> value) {
    if (auto *e = std::get_if<Error>(&value))
        throw std::runtime_error(e->message);
}
std::string fixture() {
    return R"({"seed":73129,"building":{"name":"Live loopback fixture","floors":{"min":0,"max":1},"elevators":[{"id":"A","floors":{"min":0,"max":1},"initial_floor":0,"max_weight_kg":500,"max_persons":5,"door_open_s":0.001,"door_close_s":0.001,"max_speed_floors_per_s":100,"acceleration_floors_per_s2":10000,"boarding_time_s":{"mean":0.002,"std":0,"min":0}}]}})";
}
} // namespace
int main(int argc, char **argv) {
    try {
        if (argc != 3)
            return 2;
        auto endpoint = take(makeRemoteEndpoint());
        auto port = endpoint->port();
        ProcessPeer peer(argv[1], port);
        auto session = take(RunSession::prepareRemote(fixture(), {{"R1", 0, 0, 1}, {"R2", 1, 1, 0}}, {70},
                                                      std::move(endpoint)));
        session->resume();
        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!session->terminal()) {
            good(session->advance());
            if (std::chrono::steady_clock::now() > deadline)
                throw std::runtime_error("Live remote run deadline");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        const auto &result = *session->finalResult();
        if (result.outcome != RunOutcome::completed || !result.evaluation.total_s ||
            result.evaluation.completed != 2)
            throw std::runtime_error(result.reason);
        take(outputCsv(result));
        if (peer.wait() != 0)
            throw std::runtime_error("Real peer exit failed");
        std::cout << "PASS real two-process loopback / actual physics / 2 passengers; measured objective="
                  << *result.evaluation.total_s << " (not a deterministic timing oracle)\n";
        for (const std::string mode : {"drop", "malformed", "application_error", "obs_timeout"}) {
            auto ep = take(makeRemoteEndpoint());
            ProcessPeer failure(argv[2], ep->port(), mode);
            auto s = take(RunSession::prepareRemote(fixture(), {{"R1", 0, 0, 1}}, {70}, std::move(ep)));
            s->resume();
            while (!s->terminal()) {
                good(s->advance());
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if (s->finalResult()->outcome != RunOutcome::failed || s->finalResult()->evaluation.total_s)
                throw std::runtime_error("Failure fabricated completion");
            if (!std::holds_alternative<Error>(outputCsv(*s->finalResult())))
                throw std::runtime_error("Failure exported CSV");
            if (mode == "obs_timeout" && !s->finalResult()->pending_response)
                throw std::runtime_error("Observation timeout lost received final choice");
        }
        auto ep = take(makeRemoteEndpoint(0, 20));
        auto unavailable = take(RunSession::prepareRemote(fixture(), {{"R1", 0, 0, 1}}, {70}, std::move(ep)));
        unavailable->resume();
        while (!unavailable->terminal()) {
            good(unavailable->advance());
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if (unavailable->finalResult()->outcome != RunOutcome::failed)
            throw std::runtime_error("Unavailable peer accepted");
        std::cout << "PASS absent, disconnect-after-computation and malformed real peers; no fallback\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
