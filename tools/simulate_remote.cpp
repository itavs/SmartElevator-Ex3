#include "smartelevator/generator.hpp"
#include "smartelevator/output_csv.hpp"
#include "smartelevator/remote_allocation.hpp"
#include "smartelevator/run_coordinator.hpp"
#include "smartelevator/transport.hpp"
#include <charconv>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string_view>
#include <thread>
using namespace smartelevator;
int main(int argc, char **argv) {
    try {
        if (argc < 6) {
            std::cerr << "Usage: simulate_remote CONFIG.json COUNT HORIZON_SECONDS PASSENGER_KG PORT "
                         "[--bind-private PC_IPV4] [--output OUTPUT.csv]\n"
                         "Default listener: 127.0.0.1. For ESP32, select this PC's private LAN address.\n";
            return 2;
        }
        std::optional<std::string> private_bind, output;
        for (int i = 6; i < argc; i += 2) {
            const std::string option = argv[i];
            if (i + 1 >= argc || !*argv[i + 1] || std::string_view(argv[i + 1]) == "--output" ||
                std::string_view(argv[i + 1]) == "--bind-private")
                throw std::runtime_error("Expected a value after " + option);
            if (option == "--bind-private" && !private_bind)
                private_bind = argv[i + 1];
            else if (option == "--output" && !output)
                output = argv[i + 1];
            else
                throw std::runtime_error("Unknown or repeated option: " + option);
        }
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
        if (input.bad())
            throw std::runtime_error("Cannot read the complete configuration");
        auto config = take(transport::decodeConfiguration(raw));
        auto count = take(parseRequestCount(argv[2]));
        auto horizon = take(parseHorizonMilliseconds(argv[3]));
        std::size_t end = 0;
        const double weight = std::stod(argv[4], &end);
        if (end != std::string(argv[4]).size())
            throw std::runtime_error("PASSENGER_KG must be a positive finite number");
        const RunSettings settings{weight};
        take(validateRunSettings(settings));
        if (count > transport::core_limits.history_entries ||
            config.building.elevators.size() > transport::core_limits.elevators)
            throw std::runtime_error("Remote profile admits at most 64 original passengers and four elevators");
        const std::string_view port_text = argv[5];
        std::uint16_t tcp_port = 0;
        const auto port_end = port_text.data() + port_text.size();
        const auto parsed = std::from_chars(port_text.data(), port_end, tcp_port);
        if (parsed.ec != std::errc{} || parsed.ptr != port_end)
            throw std::runtime_error("PORT must be a decimal TCP port from 0 to 65535");
        auto originals = take(generateRequests(config, {count, horizon}));
        auto endpoint = take(private_bind ? makeRemoteEndpoint(tcp_port, *private_bind)
                                          : makeRemoteEndpoint(tcp_port));
        const auto listening_port = endpoint->port();
        auto session = take(
            RunSession::prepareRemote(std::move(raw), originals, settings, std::move(endpoint)));
        std::cout << "Remote ETD live 1x; listening on " << private_bind.value_or("127.0.0.1")
                  << ':' << listening_port << std::endl;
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
        if (output) {
            const auto bytes = take(publishOutputCsv(std::filesystem::u8path(*output), result));
            std::cout << "Exported " << bytes << " bytes\n";
        }
        return result.outcome == RunOutcome::completed ? 0 : 1;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
