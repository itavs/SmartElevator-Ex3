#pragma once
#include "allocation_values.hpp"
#include <string_view>

namespace smartelevator {
// Synchronous, non-owning observation of values produced by ETD. Callbacks must
// never throw, retain references or wait for diagnostic consumers.
struct AllocationTrace {
    virtual ~AllocationTrace() = default;
    virtual void observation(const ElevatorState&, const OnlineRequest* shadow) noexcept = 0;
    virtual void leg(const std::string& elevator, const char* phase, Floor from, Floor to,
                     double travel, double open, double service, double close, double subtotal) noexcept = 0;
    virtual void excluded(const std::string& elevator, const char* reason) noexcept = 0;
    virtual void candidate(const std::string& elevator, bool full, bool risk, double score,
                           bool leading, const char* comparison) noexcept = 0;
    virtual void decision(const Response&, bool retained, const char* reason) noexcept = 0;
};

namespace transport {
struct SessionTrace : AllocationTrace {
    // False selects the ordinary uninstrumented path, including on setup failure.
    virtual bool start(std::string_view session) noexcept = 0;
    virtual void begin(const OnlineRequest*) noexcept = 0;
    virtual std::int64_t micros() noexcept = 0;
    virtual void rejected(const Error&) noexcept = 0;
    virtual void end(std::optional<std::int64_t> duration_us) noexcept = 0;
    virtual void finish(bool normal) noexcept = 0;
};
inline bool traceSession(std::string_view id) {
    return id.size()==36 && id.substr(0,4)=="TE1_" &&
           id.substr(4).find_first_not_of("0123456789abcdef")==std::string_view::npos;
}
}
}
