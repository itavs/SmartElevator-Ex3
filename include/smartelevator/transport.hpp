#pragma once
#include "allocation_engine.hpp"
#include <deque>
#include <memory>
#include <set>
#include <string_view>

namespace smartelevator::transport {
inline constexpr std::size_t max_frame = 8192, max_nodes = 256, max_depth = 12, max_id = 128;
inline constexpr CoreLimits core_limits{4, 64, 64, 8192, 128};
struct Message {
    unsigned version = 1;
    std::string type, session;
    std::uint64_t sequence = 0, reply_to = 0;
    // JSON text carrying the unchanged classroom object, not a modified schema.
    std::string payload = "{}";
};
Result<std::string> encodeMessage(const Message &);
Result<Message> decodeMessage(std::string_view);
Result<std::string> encodeFrame(std::string_view);
class FrameDecoder {
  public:
    Result<std::vector<std::string>> feed(std::string_view);
    Result<void> finish();
    bool failed() const { return failed_; }
    std::size_t buffered() const { return payload_.size(); }

  private:
    std::uint32_t length_ = 0;
    unsigned prefix_ = 0;
    std::string payload_;
    bool failed_ = false;
};
Result<OnlineRequest> decodeRequest(std::string_view);
Result<ElevatorState> decodeState(std::string_view);
Result<Response> decodeResponse(std::string_view);
Result<SimulationConfig> decodeConfiguration(std::string_view);
Result<std::string> requestJson(const OnlineRequest &);
Result<std::string> stateJson(const ElevatorState &);
Result<std::string> responseJson(const Response &);
Result<void> emptyPayload(std::string_view);
std::string errorJson(const Error &, bool decision_may_exist);

// Shared real allocator peer, used unchanged by the host test peer and ESP host.
class AllocatorSession {
  public:
    enum class State { hello, configuration, observations, batch, ready, closed, failed };
    explicit AllocatorSession(SessionTrace* available=nullptr) : available_trace_(available) {}
    ~AllocatorSession() { if(trace_) trace_->finish(state_==State::closed); }
    Result<std::optional<Message>> handle(const Message &);
    void connectionLost() { state_ = State::failed; }
    State state() const { return state_; }
    std::size_t appliedObservations() const { return applied_; }
    const std::optional<Response> &lastDecision() const { return last_; }

  private:
    SessionTrace* available_trace_;
    SessionTrace* trace_=nullptr;
    State state_ = State::hello;
    std::string session_;
    std::uint64_t incoming_ = 1, outgoing_ = 1;
    std::unique_ptr<AllocationEngine> core_;
    std::set<std::string> elevators_, decided_;
    std::vector<ElevatorState> batch_;
    std::size_t applied_ = 0;
    std::optional<Response> last_;
};
} // namespace smartelevator::transport
