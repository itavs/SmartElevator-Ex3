#include "smartelevator/remote_allocation.hpp"
#include "smartelevator/tcp_transport.hpp"
#include <condition_variable>
#include <mutex>
#include <thread>

namespace smartelevator {
namespace {
double monotonic() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
struct Command {
    EndpointKind kind;
    std::string json;
    std::vector<ElevatorState> states;
    std::optional<OnlineRequest> request;
};
struct Shared {
    std::mutex mutex;
    std::condition_variable cv;
    std::optional<Command> command;
    std::optional<EndpointEvent> completion;
    std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
    bool busy = false, ready = false;
};
class RemoteEndpoint final : public AllocationEndpoint {
  public:
    RemoteEndpoint(transport::TcpListener listener, unsigned timeout, RemoteTraceOptions trace)
        : port_(listener.port()), shared_(std::make_shared<Shared>()) {
        listener.setCancellation(shared_->stop);
        worker_ = std::thread([s = shared_, listener = std::move(listener), timeout, trace = std::move(trace)]() mutable {
            std::unique_ptr<transport::RemoteProtocolClient> client;
            try {
                for (;;) {
                    Command command;
                    {
                        std::unique_lock<std::mutex> lock(s->mutex);
                        s->cv.wait(lock, [&] { return s->stop->load() || s->command.has_value(); });
                        if (s->stop->load())
                            break;
                        command = std::move(*s->command);
                        s->command.reset();
                    }
                    Result<void> result = std::monostate{};
                    std::optional<Response> response;
                    if (command.kind == EndpointKind::configured) {
                        auto connection = listener.accept(timeout);
                        listener.close();
                        if (auto *e = std::get_if<Error>(&connection))
                            result = Error{e->code, e->message +
                                ". Check the peer's PC address and port, then start a new session with the PC listening first."};
                        else {
                            client = std::make_unique<transport::RemoteProtocolClient>(
                                std::get<transport::TcpSocket>(std::move(connection)),
                                trace.session.empty() ? "LiveSimulator1" : trace.session,
                                static_cast<bool>(trace.on_round_trip));
                            result = client->hello();
                            if (!std::holds_alternative<Error>(result))
                                result = client->configure(command.json);
                        }
                    } else if (!client)
                        result = Error{ErrorCode::not_ready, "Remote client not initialized"};
                    else if (command.kind == EndpointKind::observations)
                        result = client->observations(command.states);
                    else if (command.kind == EndpointKind::response) {
                        result = client->submit(*command.request);
                        if (!std::holds_alternative<Error>(result)) {
                            auto reply = client->receiveResponse();
                            if (auto *e = std::get_if<Error>(&reply))
                                result = *e;
                            else
                                response = std::get<Response>(std::move(reply));
                        }
                    } else
                        result = client->close();
                    const bool failed = std::holds_alternative<Error>(result);
                    // Linearization point: completion timestamp and visibility are atomic
                    // against sample()'s watermark. GUI processing time is never receipt time.
                    {
                        std::lock_guard<std::mutex> lock(s->mutex);
                        s->completion = EndpointEvent{
                            failed ? EndpointKind::failed : command.kind, monotonic(), std::move(response),
                            failed ? std::optional<Error>{std::get<Error>(result)} : std::nullopt};
                        if (command.kind == EndpointKind::configured && !failed)
                            s->ready = true;
                        if (failed || command.kind == EndpointKind::closed) {
                            s->ready = false;
                            s->stop->store(true);
                        }
                    }
                    // Publish the authoritative receipt before doing optional diagnostics.
                    // The worker owns the protocol client and its retained response.
                    if (!failed && command.kind == EndpointKind::response && trace.on_round_trip &&
                        client->lastRequestRoundTripMs()) {
                        try { trace.on_round_trip(*client->lastResponse(), *client->lastRequestRoundTripMs()); }
                        catch (...) { /* Diagnostic loss must not change an allocation. */ }
                    }
                    if (failed || command.kind == EndpointKind::closed)
                        break;
                }
            } catch (...) {
                std::lock_guard<std::mutex> lock(s->mutex);
                s->completion = EndpointEvent{
                    EndpointKind::failed, monotonic(), std::nullopt,
                    Error{ErrorCode::resource_limit, "Remote worker terminated; decision may exist"}};
                s->ready = false;
                s->stop->store(true);
            }
        });
    }
    ~RemoteEndpoint() override {
        stop();
        if (worker_.joinable())
            worker_.join();
    }
    bool remote() const override { return true; }
    bool ready() const override {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        return shared_->ready && !shared_->stop->load();
    }
    std::uint16_t port() const override { return port_; }
    Result<void> configure(const SimulationConfig &, std::string json) override {
        auto decoded = transport::decodeConfiguration(json);
        if (auto *e = std::get_if<Error>(&decoded))
            return *e;
        if (std::get<SimulationConfig>(decoded).building.elevators.size() > transport::core_limits.elevators)
            return Error{ErrorCode::resource_limit, "Remote profile admits at most four elevators"};
        return enqueue({EndpointKind::configured, std::move(json), {}, std::nullopt});
    }
    Result<void> observations(std::vector<ElevatorState> states) override {
        return enqueue({EndpointKind::observations, {}, std::move(states), std::nullopt});
    }
    Result<void> submit(OnlineRequest r) override {
        return enqueue({EndpointKind::response, {}, {}, std::move(r)});
    }
    Result<EndpointSample> sample() override {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        EndpointSample value{monotonic(), std::move(shared_->completion)};
        if (value.completion) {
            shared_->completion.reset();
            shared_->busy = false;
        }
        return value;
    }
    Result<void> close() override { return enqueue({EndpointKind::closed, {}, {}, std::nullopt}); }
    void stop() noexcept override {
        shared_->stop->store(true);
        shared_->cv.notify_all();
    }

  private:
    Result<void> enqueue(Command command) {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        if (shared_->stop->load() || shared_->busy)
            return Error{ErrorCode::not_ready,
                         "Remote endpoint is cancelled or has an outstanding operation"};
        shared_->command = std::move(command);
        shared_->busy = true;
        shared_->cv.notify_one();
        return std::monostate{};
    }
    std::uint16_t port_;
    std::shared_ptr<Shared> shared_;
    std::thread worker_;
};
Result<std::unique_ptr<AllocationEndpoint>> openEndpoint(std::uint16_t port, unsigned timeout,
                                                         const std::string &address, bool lan, RemoteTraceOptions trace = {}) {
    try {
        if (!timeout || timeout > 60000)
            return Error{ErrorCode::invalid_input, "Remote accept timeout must be 1..60000 ms"};
        auto listener = transport::TcpListener::open(port, address, lan);
        if (auto *e = std::get_if<Error>(&listener))
            return Error{e->code, e->message + " at " + address + ":" + std::to_string(port) +
                                  ". Check that the address belongs to this PC and the port is available."};
        return std::unique_ptr<AllocationEndpoint>(
            new RemoteEndpoint(std::get<transport::TcpListener>(std::move(listener)), timeout, std::move(trace)));
    } catch (const std::exception &) {
        return Error{ErrorCode::resource_limit, "Cannot create bounded remote worker"};
    }
}
} // namespace
Result<std::unique_ptr<AllocationEndpoint>> makeRemoteEndpoint(std::uint16_t port, unsigned timeout) {
    return openEndpoint(port, timeout, "127.0.0.1", false);
}
Result<std::unique_ptr<AllocationEndpoint>> makeRemoteEndpoint(std::uint16_t port,
                                                              const std::string &private_ipv4,
                                                              RemoteTraceOptions trace) {
    if (private_ipv4.find('\0') != std::string::npos || !transport::privateIpv4(private_ipv4))
        return Error{ErrorCode::invalid_input, "Enter the PC's assigned private IPv4 address "
                                               "(10.x, 172.16-31.x or 192.168.x) for LAN mode."};
    if (!trace.session.empty() && (trace.session.size() != 36 || trace.session.compare(0,4,"TE1_") != 0 ||
        trace.session.find_first_not_of("0123456789abcdef",4) != std::string::npos))
        return Error{ErrorCode::invalid_input, "Invalid trace session identifier"};
    return openEndpoint(port, 60000, private_ipv4, true, std::move(trace));
}
} // namespace smartelevator
