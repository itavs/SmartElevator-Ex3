#include "smartelevator/generator.hpp"
#include "smartelevator/output_csv.hpp"
#include "smartelevator/remote_allocation.hpp"
#include "smartelevator/run_coordinator.hpp"
#include "smartelevator/transport.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <thread>
using namespace smartelevator;
int main(int argc, char **argv) {
    try {
        if (argc != 6 && argc != 8) {
            std::cerr << "Usage: simulate_remote CONFIG.json COUNT HORIZON_SECONDS PASSENGER_KG PORT "
                         "[--output OUTPUT.csv]\nRemote ETD only; PC binds loopback. Start "
                         "allocation_transport_peer with the printed port.\n";
            return 2;
        }
        if (argc == 8 && std::string(argv[6]) != "--output")
            return 2;
        auto take = [](auto result) {
            if (auto *e = std::get_if<Error>(&result))
                throw std::runtime_error(e->message);
            return std::get<0>(std::move(result));
        };
        std::ifstream input(argv[1], std::ios::binary);
        if (!input)
            throw std::runtime_error("Configuration is unreadable");
        std::string raw;
        char buffer[1024];
        while (input.read(buffer, sizeof(buffer)) || input.gcount()) {
            raw.append(buffer, std::size_t(input.gcount()));
            if (raw.size() > transport::max_frame)
                throw std::runtime_error("Remote config exceeds admission limit");
        }
        auto config = take(transport::decodeConfiguration(raw));
        auto count = take(parseRequestCount(argv[2]));
        auto horizon = take(parseHorizonMilliseconds(argv[3]));
        std::size_t end = 0;
        const double weight = std::stod(argv[4], &end);
        if (end != std::string(argv[4]).size())
            return 2;
        auto port = std::stoul(argv[5], &end);
        if (end != std::string(argv[5]).size() || port > 65535)
            return 2;
        auto originals = take(generateRequests(config, {count, horizon}));
        auto endpoint = take(makeRemoteEndpoint(static_cast<std::uint16_t>(port)));
        std::cout << "Remote ETD live 1x; listening on 127.0.0.1:" << endpoint->port() << std::endl;
        auto session = take(
            RunSession::prepareRemote(std::move(raw), originals, RunSettings{weight}, std::move(endpoint)));
        session->resume();
        while (!session->terminal()) {
            take(session->advance());
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        auto result = take(session->takeResult());
        std::cout << std::setprecision(17) << "Remote ETD: originals=" << result.evaluation.originals
                  << " completed=" << result.evaluation.completed << " virtual_end_s=" << result.finished_s
                  << " setup_s=" << result.setup_elapsed_s
                  << " communication_wait_s=" << result.communication_delay_s;
        if (result.evaluation.total_s)
            std::cout << " total_call_to_destination_s=" << *result.evaluation.total_s;
        else
            std::cout << " INCOMPLETE partial_sum_s=" << result.evaluation.partial_sum_s;
        std::cout << '\n' << result.reason << '\n';
        if (argc == 8)
            std::cout << "Exported " << take(publishOutputCsv(std::filesystem::u8path(argv[7]), result))
                      << " bytes\n";
        return result.outcome == RunOutcome::completed ? 0 : 1;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
