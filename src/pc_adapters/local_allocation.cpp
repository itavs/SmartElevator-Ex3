#include "smartelevator/local_allocation.hpp"
#include <type_traits>

namespace smartelevator {
Result<void> LocalAllocationAdapter::submit(const OnlineRequest& request) {
    if(pending_)return Error{ErrorCode::not_ready,"Poll the previous response before submitting another request"};
    auto result=core_.allocate(request);
    if(auto* error=std::get_if<Error>(&result))return *error;
    static_assert(std::is_nothrow_move_constructible<Response>::value,"Response transfer must not lose a final allocation");
    pending_.emplace(std::move(std::get<Response>(result)));
    return std::monostate{};
}
Result<std::optional<Response>> LocalAllocationAdapter::poll() {
    auto result=std::move(pending_);
    pending_.reset();
    return result;
}
} // namespace smartelevator
