#pragma once
#include "local_allocation.hpp"
#include <memory>

namespace smartelevator {
enum class EndpointKind { configured, observations, response, closed, failed };
struct EndpointEvent {
    EndpointKind kind;
    double received_mono = 0;
    std::optional<Response> response;
    std::optional<Error> error;
};
struct EndpointSample {
    // Completion publication and this watermark are linearized by the endpoint.
    double monotonic_s = 0;
    std::optional<EndpointEvent> completion;
};
class AllocationEndpoint {
  public:
    virtual ~AllocationEndpoint() = default;
    virtual bool remote() const = 0;
    virtual bool ready() const = 0;
    virtual std::uint16_t port() const { return 0; }
    virtual Result<void> configure(const SimulationConfig &, std::string complete_json) = 0;
    virtual Result<void> observations(std::vector<ElevatorState>) = 0;
    virtual Result<void> submit(OnlineRequest) = 0;
    virtual Result<EndpointSample> sample() = 0;
    virtual Result<void> close() = 0;
    virtual void stop() noexcept = 0;
};
// Preserves the existing synchronous local adapter and its public API.
class LocalEndpoint final : public AllocationEndpoint {
  public:
    LocalEndpoint(AllocationPolicy policy, CoreLimits limits) : adapter_(policy, limits) {}
    bool remote() const override { return false; }
    bool ready() const override {
        auto r = adapter_.isReady();
        return std::holds_alternative<bool>(r) && std::get<bool>(r);
    }
    Result<void> configure(const SimulationConfig &c, std::string) override { return adapter_.configure(c); }
    Result<void> observations(std::vector<ElevatorState> states) override {
        for (const auto &s : states) {
            auto r = adapter_.observe(s);
            if (auto *e = std::get_if<Error>(&r))
                return *e;
        }
        return std::monostate{};
    }
    Result<void> submit(OnlineRequest r) override { return adapter_.submit(r); }
    Result<EndpointSample> sample() override {
        auto r = adapter_.poll();
        if (auto *e = std::get_if<Error>(&r))
            return *e;
        auto response = std::get<std::optional<Response>>(std::move(r));
        return EndpointSample{0, response ? std::optional<EndpointEvent>{{EndpointKind::response, 0,
                                                                          std::move(response), std::nullopt}}
                                          : std::nullopt};
    }
    Result<void> close() override { return std::monostate{}; }
    void stop() noexcept override {}

  private:
    LocalAllocationAdapter adapter_;
};
} // namespace smartelevator
