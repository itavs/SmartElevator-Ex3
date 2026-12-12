#pragma once
#include "transport.hpp"
#include <atomic>
#include <chrono>

namespace smartelevator::transport {
// Real socket I/O shared by Windows/POSIX host tests and ESP-IDF lwIP.
// All deadlines are wall-clock transport deadlines, never simulator virtual time.
class TcpSocket {
  public:
    TcpSocket() = default;
    ~TcpSocket();
    TcpSocket(TcpSocket &&) noexcept;
    TcpSocket &operator=(TcpSocket &&) noexcept;
    TcpSocket(const TcpSocket &) = delete;
    TcpSocket &operator=(const TcpSocket &) = delete;
    static Result<TcpSocket> connect(const std::string &ipv4, std::uint16_t port, unsigned timeout_ms = 5000);
    Result<void> send(std::string_view frame, unsigned timeout_ms = 5000);
    Result<std::string> receive(unsigned timeout_ms = 5000);
    void close();
    void setCancellation(std::shared_ptr<std::atomic<bool>> flag) { cancellation_ = std::move(flag); }

  private:
    friend class TcpListener;
    explicit TcpSocket(std::intptr_t handle) : handle_(handle) {}
    std::intptr_t handle_ = -1;
    FrameDecoder decoder_;
    std::deque<std::string> frames_;
    std::shared_ptr<std::atomic<bool>> cancellation_;
};
class TcpListener {
  public:
    static Result<TcpListener> open(std::uint16_t port = 0, std::string bind = "127.0.0.1",
                                    bool allow_private = false);
    Result<TcpSocket> accept(unsigned timeout_ms = 5000);
    std::uint16_t port() const { return port_; }
    void close() { socket_.close(); }
    void setCancellation(std::shared_ptr<std::atomic<bool>> flag) {
        socket_.setCancellation(std::move(flag));
    }

  private:
    TcpSocket socket_;
    std::uint16_t port_ = 0;
};
bool privateIpv4(const std::string &);
Result<void> serveAllocator(TcpSocket &, SessionTrace* = nullptr);

// PC-side protocol controller. Owns no AllocationEngine and never chooses an elevator.
class RemoteProtocolClient {
  public:
    RemoteProtocolClient(TcpSocket socket, std::string session, bool measure_requests = false)
        : socket_(std::move(socket)), session_(std::move(session)), measure_requests_(measure_requests) {}
    std::optional<double> lastRequestRoundTripMs() const { return validated_round_trip_ms_; }
    Result<void> hello();
    Result<void> configure(std::string_view complete_json);
    Result<void> observations(const std::vector<ElevatorState> &);
    Result<void> submit(const OnlineRequest &released);
    Result<Response> receiveResponse(unsigned timeout_ms = 5000);
    Result<void> close();
    bool failed() const { return failed_; }
    bool ready() const { return configured_ && observed_ && !pending_ && !failed_ && !closed_; }
    const std::optional<OnlineRequest> &pending() const { return pending_; }
    const std::optional<Response> &lastResponse() const { return last_; }

  private:
    Result<void> send(std::string type, std::string payload = "{}");
    Result<Message> expected(std::string_view type, unsigned timeout_ms = 5000);
    Result<void> fault(Error);
    TcpSocket socket_;
    std::string session_;
    bool measure_requests_ = false;
    std::chrono::steady_clock::time_point request_send_, reply_received_;
    std::optional<double> validated_round_trip_ms_;
    std::uint64_t outgoing_ = 1, incoming_ = 1, last_sent_ = 0;
    bool greeted_ = false, configured_ = false, observed_ = false, failed_ = false, closed_ = false;
    SimulationConfig config_;
    std::map<std::string, std::pair<OnlineRequest, Response>> accepted_;
    std::optional<OnlineRequest> pending_;
    std::optional<Response> last_;
};
} // namespace smartelevator::transport
