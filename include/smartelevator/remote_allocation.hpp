#pragma once
#include "allocation_endpoint.hpp"

namespace smartelevator {
// PC server: loopback only. Binds without waiting; worker owns all subsequent I/O.
// One bounded command/completion slot, one worker and one remote ETD session.
Result<std::unique_ptr<AllocationEndpoint>> makeRemoteEndpoint(std::uint16_t port = 0,
                                                               unsigned accept_timeout_ms = 5000);
} // namespace smartelevator
