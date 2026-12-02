#pragma once
#include "smartelevator/tcp_transport.hpp"
namespace smartelevator::esp32_platform {
struct NetworkOptions {
    std::string ssid, password, pc_ipv4;
    std::uint16_t port;
};
// A single, explicitly configured private-network session. No reconnect or provisioning.
Result<void> runCommunicationHost(const NetworkOptions &);
} // namespace smartelevator::esp32_platform
