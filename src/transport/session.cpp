#include "smartelevator/transport.hpp"
#include <limits>

namespace smartelevator::transport {
Result<std::optional<Message>> AllocatorSession::handle(const Message &m) {
    bool began=false;
    std::optional<std::int64_t> duration;
    auto reject = [&](Error error) -> Result<std::optional<Message>> {
        if(trace_ && m.type=="REQUEST") {
            if(!began)trace_->begin(nullptr);
            trace_->rejected(error);
            trace_->end(duration);
        }
        state_ = State::failed;
        return error;
    };
    if (state_ == State::failed || state_ == State::closed)
        return Error{ErrorCode::session_fault, "Session is terminal"};
    try {
        if (m.version != 1 || m.reply_to != 0 || m.sequence != incoming_ ||
            incoming_ == std::numeric_limits<std::uint64_t>::max())
            return reject({ErrorCode::conflict, "Version/sequence/correlation mismatch"});
        if (m.session.empty() || m.session.size() > 64 || (!session_.empty() && m.session != session_))
            return reject({ErrorCode::conflict, "Session identity mismatch"});
        ++incoming_;
        auto ack = [&](std::string type, std::string payload = "{}") -> Result<std::optional<Message>> {
            if (outgoing_ == std::numeric_limits<std::uint64_t>::max())
                return reject({ErrorCode::resource_limit, "Outgoing sequence exhausted"});
            return std::optional<Message>{
                Message{1, std::move(type), session_, outgoing_++, m.sequence, std::move(payload)}};
        };
        auto empty = [&] { return emptyPayload(m.payload); };
        if (state_ == State::hello) {
            if (m.type != "HELLO")
                return reject({ErrorCode::not_ready, "HELLO required"});
            auto valid = empty();
            if (auto *e = std::get_if<Error>(&valid))
                return reject(*e);
            session_ = m.session;
            if(available_trace_ && traceSession(session_) && available_trace_->start(session_))
                trace_=available_trace_;
            state_ = State::configuration;
            return ack("HELLO_ACK");
        }
        if (m.type == "CLOSE") {
            auto valid = empty();
            if (auto *e = std::get_if<Error>(&valid))
                return reject(*e);
            if (state_ == State::batch)
                return reject({ErrorCode::conflict, "Cannot close an incomplete observation batch"});
            state_ = State::closed;
            return ack("CLOSED");
        }
        if (m.type == "CONFIG" && state_ == State::configuration) {
            auto decoded = decodeConfiguration(m.payload);
            if (auto *e = std::get_if<Error>(&decoded))
                return reject(*e);
            const auto &config = std::get<SimulationConfig>(decoded);
            core_ = std::make_unique<AllocationEngine>(AllocationPolicy::estimated_destination, core_limits, trace_);
            auto initialized = core_->initialize(config);
            if (auto *e = std::get_if<Error>(&initialized))
                return reject(*e);
            for (const auto &car : config.building.elevators)
                elevators_.insert(car.id);
            if (!core_->ready())
                return reject({ErrorCode::not_ready, "Real allocation core is not initialized"});
            state_ = State::observations;
            return ack("CONFIG_READY");
        }
        if (m.type == "OBS_BEGIN" && (state_ == State::observations || state_ == State::ready)) {
            auto valid = empty();
            if (auto *e = std::get_if<Error>(&valid))
                return reject(*e);
            batch_.clear();
            state_ = State::batch;
            return std::optional<Message>{};
        }
        if (m.type == "OBS" && state_ == State::batch) {
            auto decoded = decodeState(m.payload);
            if (auto *e = std::get_if<Error>(&decoded))
                return reject(*e);
            auto state = std::get<ElevatorState>(std::move(decoded));
            if (!elevators_.count(state.elevator_id) || batch_.size() >= elevators_.size())
                return reject({ErrorCode::conflict, "Unknown/excess observation"});
            for (const auto &prior : batch_)
                if (prior.elevator_id == state.elevator_id)
                    return reject({ErrorCode::conflict, "Duplicate elevator within batch"});
            batch_.push_back(std::move(state));
            return std::optional<Message>{};
        }
        if (m.type == "OBS_END" && state_ == State::batch) {
            auto valid = empty();
            if (auto *e = std::get_if<Error>(&valid))
                return reject(*e);
            if (batch_.size() != elevators_.size())
                return reject({ErrorCode::not_ready, "Complete all-elevator batch required"});
            std::size_t entries = 0;
            for (const auto &s : batch_) {
                if (s.queue.size() > core_limits.queue_entries - entries)
                    return reject({ErrorCode::resource_limit, "Aggregate observation budget exceeded"});
                entries += s.queue.size();
            }
            // No core observe call occurs until every distinct member is received.
            // A semantic core error during application makes the whole session terminal.
            for (const auto &state : batch_) {
                auto result = core_->observe(state);
                if (auto *e = std::get_if<Error>(&result))
                    return reject(*e);
                ++applied_;
            }
            batch_.clear();
            state_ = State::ready;
            return ack("OBS_APPLIED");
        }
        if (m.type == "REQUEST" && (state_ == State::ready || state_ == State::observations)) {
            auto decoded = decodeRequest(m.payload);
            if (auto *e = std::get_if<Error>(&decoded))
                return reject(*e);
            const auto &request = std::get<OnlineRequest>(decoded);
            if(trace_){trace_->begin(&request);began=true;}
            const bool replay = decided_.count(request.request_id) != 0;
            if (!replay && state_ != State::ready)
                return reject({ErrorCode::not_ready,
                               "Fresh complete observation barrier required before new decision"});
            const auto start=trace_?trace_->micros():0;
            auto allocated = core_->allocate(request);
            if(trace_)duration=trace_->micros()-start;
            if (auto *e = std::get_if<Error>(&allocated))
                return reject(*e);
            last_ = std::get<Response>(
                std::move(allocated)); // Retain a computed choice before serializing/sending.
            decided_.insert(request.request_id);
            auto payload = responseJson(*last_);
            if (auto *e = std::get_if<Error>(&payload))
                return reject(*e);
            if (!replay)
                state_ = State::observations;
            auto reply=ack("RESPONSE", std::get<std::string>(std::move(payload)));
            if(trace_ && !std::holds_alternative<Error>(reply))trace_->end(duration);
            return reply;
        }
        return reject({ErrorCode::conflict, "Unknown message or invalid session transition"});
    } catch (const std::bad_alloc &) {
        return reject({ErrorCode::resource_limit, "Session storage failed; decision may exist"});
    }
}
} // namespace smartelevator::transport
