#pragma once
#include "allocation_endpoint.hpp"

namespace smartelevator {
// The default PC server binds only to loopback. Binding occurs before the worker starts.
// One bounded command/completion slot, one worker and one remote ETD session.
Result<std::unique_ptr<AllocationEndpoint>> makeRemoteEndpoint(std::uint16_t port = 0,
                                                               unsigned accept_timeout_ms = 5000);
// Explicit LAN mode. The board connects to this assigned RFC1918 PC address.
Result<std::unique_ptr<AllocationEndpoint>> makeRemoteEndpoint(std::uint16_t port,
                                                              const std::string& private_ipv4);
} // namespace smartelevator
