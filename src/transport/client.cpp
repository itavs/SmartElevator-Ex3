#include "smartelevator/tcp_transport.hpp"
#include <limits>

namespace smartelevator::transport {
Result<void> RemoteProtocolClient::fault(Error error) {
    failed_ = true;
    socket_.close();
    return error;
}
Result<void> RemoteProtocolClient::send(std::string type, std::string payload) {
    const bool time_request = measure_requests_ && type == "REQUEST";
    if (failed_ || closed_ || outgoing_ == std::numeric_limits<std::uint64_t>::max())
        return fault({ErrorCode::session_fault, "Client session is terminal/exhausted"});
    last_sent_ = outgoing_++;
    auto encoded = encodeMessage({1, std::move(type), session_, last_sent_, 0, std::move(payload)});
    if (auto *e = std::get_if<Error>(&encoded))
        return fault(*e);
    auto frame = encodeFrame(std::get<std::string>(encoded));
    if (auto *e = std::get_if<Error>(&frame))
        return fault(*e);
    if (time_request) request_send_ = std::chrono::steady_clock::now();
    auto sent = socket_.send(std::get<std::string>(frame));
    if (auto *e = std::get_if<Error>(&sent))
        return fault(*e);
    return std::monostate{};
}
Result<Message> RemoteProtocolClient::expected(std::string_view type, unsigned timeout) {
    auto reject = [&](Error error) -> Result<Message> {
        fault(error);
        return error;
    };
    auto frame = socket_.receive(timeout);
    if (auto *e = std::get_if<Error>(&frame))
        return reject(*e);
    if (measure_requests_ && type == "RESPONSE") reply_received_ = std::chrono::steady_clock::now();
    auto message = decodeMessage(std::get<std::string>(frame));
    if (auto *e = std::get_if<Error>(&message))
        return reject(*e);
    const auto &m = std::get<Message>(message);
    if (m.version != 1 || m.session != session_ || m.sequence != incoming_ || m.reply_to != last_sent_)
        return reject({ErrorCode::conflict, "Unexpected response session/sequence/correlation"});
    ++incoming_;
    if (m.type == "ERROR")
        return reject({ErrorCode::session_fault, "Remote application failed: " + m.payload});
    if (m.type != type)
        return reject({ErrorCode::conflict, "Unexpected response message type"});
    return message;
}
Result<void> RemoteProtocolClient::hello() {
    if (greeted_ || configured_ || pending_)
        return fault({ErrorCode::conflict, "HELLO transition invalid"});
    auto sent = send("HELLO");
    if (auto *e = std::get_if<Error>(&sent))
        return *e;
    auto reply = expected("HELLO_ACK");
    if (auto *e = std::get_if<Error>(&reply))
        return *e;
    auto empty = emptyPayload(std::get<Message>(reply).payload);
    if (auto *e = std::get_if<Error>(&empty))
        return fault(*e);
    greeted_ = true;
    return std::monostate{};
}
Result<void> RemoteProtocolClient::configure(std::string_view json) {
    if (!greeted_ || configured_ || pending_)
        return fault({ErrorCode::not_ready, "Configuration transition invalid"});
    auto config = decodeConfiguration(json);
    if (auto *e = std::get_if<Error>(&config))
        return fault(*e);
    auto sent = send("CONFIG", std::string(json));
    if (auto *e = std::get_if<Error>(&sent))
        return *e;
    auto reply = expected("CONFIG_READY");
    if (auto *e = std::get_if<Error>(&reply))
        return *e;
    auto empty = emptyPayload(std::get<Message>(reply).payload);
    if (auto *e = std::get_if<Error>(&empty))
        return fault(*e);
    config_ = std::get<SimulationConfig>(std::move(config));
    configured_ = true;
    return std::monostate{};
}
Result<void> RemoteProtocolClient::observations(const std::vector<ElevatorState> &states) {
    if (!configured_ || pending_)
        return fault({ErrorCode::not_ready, "Observation transition invalid"});
    std::set<std::string> ids;
    std::size_t entries = 0;
    if (states.size() != config_.building.elevators.size())
        return fault({ErrorCode::not_ready, "All elevator observations required"});
    for (const auto &state : states) {
        bool known = false;
        for (const auto &car : config_.building.elevators)
            known |= car.id == state.elevator_id;
        if (!known || !ids.insert(state.elevator_id).second ||
            state.queue.size() > core_limits.queue_entries - entries)
            return fault({ErrorCode::conflict, "Invalid complete observation batch"});
        entries += state.queue.size();
    }
    auto begun = send("OBS_BEGIN");
    if (auto *e = std::get_if<Error>(&begun))
        return *e;
    for (const auto &state : states) {
        auto encoded = stateJson(state);
        if (auto *e = std::get_if<Error>(&encoded))
            return fault(*e);
        auto sent = send("OBS", std::get<std::string>(encoded));
        if (auto *e = std::get_if<Error>(&sent))
            return *e;
    }
    auto ended = send("OBS_END");
    if (auto *e = std::get_if<Error>(&ended))
        return *e;
    auto reply = expected("OBS_APPLIED");
    if (auto *e = std::get_if<Error>(&reply))
        return *e;
    auto empty = emptyPayload(std::get<Message>(reply).payload);
    if (auto *e = std::get_if<Error>(&empty))
        return fault(*e);
    observed_ = true;
    return std::monostate{};
}
Result<void> RemoteProtocolClient::submit(const OnlineRequest &request) {
    validated_round_trip_ms_.reset();
    try {
        if (!configured_ || pending_)
            return fault({ErrorCode::not_ready, "One pending allocation only, after initialization"});
        auto prior = accepted_.find(request.request_id);
        if (prior == accepted_.end() && (!observed_ || accepted_.size() >= core_limits.history_entries))
            return fault({ErrorCode::not_ready, "Observation/history gate failed"});
        if (prior != accepted_.end()) {
            const auto &p = prior->second.first;
            if (p.src != request.src || p.dst != request.dst || p.time_s != request.time_s)
                return fault({ErrorCode::conflict, "Conflicting Request replay"});
        }
        auto validation = validateRequest(request, config_);
        if (auto *e = std::get_if<Error>(&validation))
            return fault(*e);
        auto payload = requestJson(request);
        if (auto *e = std::get_if<Error>(&payload))
            return fault(*e);
        pending_ = request;
        auto sent = send("REQUEST", std::get<std::string>(payload));
        if (auto *e = std::get_if<Error>(&sent))
            return *e;
        return std::monostate{};
    } catch (const std::bad_alloc &) {
        return fault({ErrorCode::resource_limit, "Request storage failed"});
    }
}
Result<Response> RemoteProtocolClient::receiveResponse(unsigned timeout) {
    auto reject = [&](Error e) -> Result<Response> {
        fault(e);
        return e;
    };
    if (!pending_ || failed_)
        return reject({ErrorCode::not_ready, "No live pending Request"});
    try {
        auto reply = expected("RESPONSE", timeout);
        if (auto *e = std::get_if<Error>(&reply))
            return *e;
        auto decoded = decodeResponse(std::get<Message>(reply).payload);
        if (auto *e = std::get_if<Error>(&decoded))
            return reject(*e);
        auto &response = std::get<Response>(decoded);
        if (response.request_id != pending_->request_id)
            return reject({ErrorCode::conflict, "Response Request ID mismatch"});
        const ElevatorSpec *chosen = nullptr;
        for (const auto &car : config_.building.elevators)
            if (car.id == response.elevator_id)
                chosen = &car;
        if (!chosen || !chosen->floors.contains(pending_->src) || !chosen->floors.contains(pending_->dst))
            return reject({ErrorCode::conflict, "Response elevator is ineligible"});
        auto prior = accepted_.find(response.request_id);
        const bool replay = prior != accepted_.end();
        if (replay && prior->second.second.elevator_id != response.elevator_id)
            return reject({ErrorCode::conflict, "Final Response changed on replay"});
        last_.emplace(std::move(response)); // Retained even if subsequent bookkeeping fails.
        if (!replay) {
            accepted_.emplace(last_->request_id, std::make_pair(*pending_, *last_));
            observed_ = false;
        }
        pending_.reset();
        if (measure_requests_)
            validated_round_trip_ms_ = std::chrono::duration<double, std::milli>(reply_received_ - request_send_).count();
        return *last_;
    } catch (const std::bad_alloc &) {
        return reject(
            {ErrorCode::resource_limit, "Response storage failed; final decision retained if received"});
    }
}
Result<void> RemoteProtocolClient::close() {
    if (pending_)
        return fault({ErrorCode::session_fault, "Closing with unresolved allocation; decision may exist"});
    auto sent = send("CLOSE");
    if (auto *e = std::get_if<Error>(&sent))
        return *e;
    auto reply = expected("CLOSED");
    if (auto *e = std::get_if<Error>(&reply))
        return *e;
    auto empty = emptyPayload(std::get<Message>(reply).payload);
    if (auto *e = std::get_if<Error>(&empty))
        return fault(*e);
    closed_ = true;
    socket_.close();
    return std::monostate{};
}
} // namespace smartelevator::transport
