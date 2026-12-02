#include "smartelevator/domain.hpp"
#include <stdexcept>
namespace smartelevator {
Floor Floors::at(std::uint64_t i) const {
    if(i>=size()) throw std::out_of_range("Floor index");
    if(!range) return values.at(std::size_t(i));
    return min+static_cast<Floor>(i);
}
} // namespace smartelevator
