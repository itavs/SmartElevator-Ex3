#pragma once
#include "smartelevator/allocation_trace.hpp"

namespace smartelevator::esp32_platform {
// One communication session per boot. No task, socket or queue exists until
// the compatible simulator requests capture through its opaque session ID.
transport::SessionTrace* deviceTrace(const std::string& peer, std::uint16_t port);
}
