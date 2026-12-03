#include "smartelevator/tcp_transport.hpp"
#include <algorithm>
#include <cerrno>
#include <limits>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace smartelevator::transport {
namespace {
#ifdef _WIN32
using Native = SOCKET;
using AddressLength = int;
struct Runtime {
    bool good = false;
    Runtime() {
        WSADATA data;
        good = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }
    ~Runtime() {
        if (good)
            WSACleanup();
    }
};
bool startup() {
    static Runtime runtime;
    return runtime.good;
}
void closeNative(Native s) { closesocket(s); }
bool pending() {
    auto e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
}
bool nonblocking(Native s) {
    u_long enabled = 1;
    return ioctlsocket(s, FIONBIO, &enabled) == 0;
}
#else
using Native = int;
using AddressLength = socklen_t;
bool startup() { return true; }
void closeNative(Native s) { ::close(s); }
bool pending() { return errno == EINPROGRESS || errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR; }
bool nonblocking(Native s) {
    auto flags = fcntl(s, F_GETFL, 0);
    return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
}
#endif
using Clock = std::chrono::steady_clock;
Result<void> wait(Native s, bool writing, Clock::time_point deadline,
                  const std::shared_ptr<std::atomic<bool>> &cancellation = {}) {
    for (;;) {
        if (cancellation && cancellation->load())
            return Error{ErrorCode::io, "Transport cancelled"};
        const auto left =
            std::chrono::duration_cast<std::chrono::microseconds>(deadline - Clock::now()).count();
        if (left <= 0)
            return Error{ErrorCode::io, "Transport deadline expired"};
        fd_set fds;
        FD_ZERO(&fds);
#ifndef _WIN32
        if (s >= FD_SETSIZE)
            return Error{ErrorCode::resource_limit, "Socket descriptor exceeds select domain"};
#endif
        FD_SET(s, &fds);
        const auto slice = cancellation ? std::min<std::int64_t>(left, 20000) : left;
        timeval timeout{static_cast<long>(slice / 1000000), static_cast<long>(slice % 1000000)};
        auto result = select(static_cast<int>(s + 1), writing ? nullptr : &fds, writing ? &fds : nullptr,
                             nullptr, &timeout);
        if (result > 0)
            return std::monostate{};
        if (result == 0)
            continue;
#ifndef _WIN32
        if (errno == EINTR)
            continue;
#endif
        return Error{ErrorCode::io, "Socket wait failed"};
    }
}
bool address(const std::string &ip, std::uint16_t port, sockaddr_in &a) {
    a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    return inet_pton(AF_INET, ip.c_str(), &a.sin_addr) == 1;
}
} // namespace
bool privateIpv4(const std::string &ip) {
    sockaddr_in a{};
    if (!startup() || !address(ip, 0, a))
        return false;
    auto n = ntohl(a.sin_addr.s_addr);
    return (n >> 24) == 10 || (n >> 20) == 0xac1 || (n >> 16) == 0xc0a8;
}
TcpSocket::~TcpSocket() { close(); }
TcpSocket::TcpSocket(TcpSocket &&other) noexcept
    : handle_(other.handle_), decoder_(std::move(other.decoder_)), frames_(std::move(other.frames_)),
      cancellation_(std::move(other.cancellation_)) {
    other.handle_ = -1;
}
TcpSocket &TcpSocket::operator=(TcpSocket &&other) noexcept {
    if (this != &other) {
        close();
        handle_ = other.handle_;
        other.handle_ = -1;
        decoder_ = std::move(other.decoder_);
        frames_ = std::move(other.frames_);
        cancellation_ = std::move(other.cancellation_);
    }
    return *this;
}
void TcpSocket::close() {
    if (handle_ != -1) {
        closeNative(static_cast<Native>(handle_));
        handle_ = -1;
    }
    frames_.clear();
}
Result<TcpSocket> TcpSocket::connect(const std::string &ip, std::uint16_t port, unsigned timeout) {
    if (!startup() || !port)
        return Error{ErrorCode::io, "Invalid socket runtime/port"};
    sockaddr_in a{};
    if (!address(ip, port, a))
        return Error{ErrorCode::invalid_input, "Expected numeric IPv4 address"};
    auto raw = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (raw == static_cast<Native>(-1))
        return Error{ErrorCode::io, "Socket creation failed"};
    TcpSocket socket(static_cast<std::intptr_t>(raw));
    if (!nonblocking(raw))
        return Error{ErrorCode::io, "Cannot configure socket"};
    if (::connect(raw, reinterpret_cast<sockaddr *>(&a), sizeof(a)) != 0) {
        if (!pending())
            return Error{ErrorCode::io, "TCP connect failed"};
        auto ready = wait(raw, true, Clock::now() + std::chrono::milliseconds(timeout));
        if (auto *e = std::get_if<Error>(&ready))
            return *e;
        int error = 0;
        AddressLength length = sizeof(error);
        if (getsockopt(raw, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &length) != 0 || error)
            return Error{ErrorCode::io, "TCP connect failed"};
    }
    return socket;
}
Result<TcpListener> TcpListener::open(std::uint16_t port, std::string bind, bool allow_private) {
    if (!startup())
        return Error{ErrorCode::io, "Socket runtime failed"};
    if (bind != "127.0.0.1" && (!allow_private || !privateIpv4(bind)))
        return Error{ErrorCode::invalid_input, "Only loopback or explicitly selected RFC1918 bind allowed"};
    sockaddr_in a{};
    if (!address(bind, port, a))
        return Error{ErrorCode::invalid_input, "Invalid bind address"};
    auto raw = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (raw == static_cast<Native>(-1))
        return Error{ErrorCode::io, "Listener creation failed"};
    TcpListener listener;
    listener.socket_ = TcpSocket(static_cast<std::intptr_t>(raw));
    if (!nonblocking(raw) || ::bind(raw, reinterpret_cast<sockaddr *>(&a), sizeof(a)) != 0 ||
        ::listen(raw, 1) != 0)
        return Error{ErrorCode::io, "Listener bind/listen failed"};
    AddressLength length = sizeof(a);
    if (getsockname(raw, reinterpret_cast<sockaddr *>(&a), &length) != 0)
        return Error{ErrorCode::io, "Listener address unavailable"};
    listener.port_ = ntohs(a.sin_port);
    return listener;
}
Result<TcpSocket> TcpListener::accept(unsigned timeout) {
    if (socket_.handle_ == -1)
        return Error{ErrorCode::io, "Listener is closed"};
    auto raw = static_cast<Native>(socket_.handle_);
    auto ready = wait(raw, false, Clock::now() + std::chrono::milliseconds(timeout), socket_.cancellation_);
    if (auto *e = std::get_if<Error>(&ready))
        return *e;
    auto peer = ::accept(raw, nullptr, nullptr);
    if (peer == static_cast<Native>(-1))
        return Error{ErrorCode::io, "Accept failed"};
    TcpSocket socket(static_cast<std::intptr_t>(peer));
    socket.cancellation_ = socket_.cancellation_;
    if (!nonblocking(peer))
        return Error{ErrorCode::io, "Cannot configure peer socket"};
    return socket;
}
Result<void> TcpSocket::send(std::string_view bytes, unsigned timeout) {
    if (handle_ == -1)
        return Error{ErrorCode::io, "Socket is closed"};
    if (bytes.size() > 4 * (max_frame + 4))
        return Error{ErrorCode::resource_limit, "Send chunk exceeds budget"};
    auto deadline = Clock::now() + std::chrono::milliseconds(timeout);
    std::size_t sent = 0;
    auto raw = static_cast<Native>(handle_);
    while (sent < bytes.size()) {
        auto ready = wait(raw, true, deadline, cancellation_);
        if (auto *e = std::get_if<Error>(&ready)) {
            close();
            return *e;
        }
#ifdef MSG_NOSIGNAL
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif
        auto n = ::send(raw, bytes.data() + sent, static_cast<int>(bytes.size() - sent), flags);
        if (n < 0 && pending())
            continue;
        if (n <= 0) {
            close();
            return Error{ErrorCode::io, "Socket write failed; delivery is uncertain"};
        }
        sent += static_cast<std::size_t>(n);
    }
    return std::monostate{};
}
Result<std::string> TcpSocket::receive(unsigned timeout) {
    if (handle_ == -1)
        return Error{ErrorCode::io, "Socket is closed"};
    auto deadline = Clock::now() + std::chrono::milliseconds(timeout);
    auto raw = static_cast<Native>(handle_);
    try {
        while (frames_.empty()) {
            auto ready = wait(raw, false, deadline, cancellation_);
            if (auto *e = std::get_if<Error>(&ready)) {
                close();
                return *e;
            }
            char buffer[512];
            auto n = ::recv(raw, buffer, sizeof(buffer), 0);
            if (n < 0 && pending())
                continue;
            if (n <= 0) {
                auto ended = decoder_.finish();
                close();
                if (auto *e = std::get_if<Error>(&ended))
                    return *e;
                return Error{ErrorCode::io, "Unexpected connection EOF"};
            }
            auto decoded = decoder_.feed(std::string_view(buffer, static_cast<std::size_t>(n)));
            if (auto *e = std::get_if<Error>(&decoded)) {
                close();
                return *e;
            }
            for (auto &frame : std::get<std::vector<std::string>>(decoded))
                frames_.push_back(std::move(frame));
        }
        auto frame = std::move(frames_.front());
        frames_.pop_front();
        return frame;
    } catch (const std::bad_alloc &) {
        close();
        return Error{ErrorCode::resource_limit, "Socket frame queue allocation failed"};
    }
}
} // namespace smartelevator::transport
