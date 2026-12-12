#pragma once
#include "allocation_values.hpp"

namespace smartelevator {
// PC-only validation used by both external CSV input and the release source.
Result<void> validateOriginalCohort(const std::vector<Request>& originals, const SimulationConfig& config,
                                    std::size_t original_limit);
// Immutable PC-only original cohort, generated or imported. RunCoordinator
// releases retries separately. The allocation core sees individual releases.
class ScenarioSource {
public:
    explicit ScenarioSource(std::size_t original_limit): limit_(original_limit) {}
    Result<void> load(const std::vector<Request>& originals,const SimulationConfig& config);
    // Caller-supplied release boundary on the supported millisecond grid;
    // does not advance or define a physical virtual clock.
    Result<std::optional<OnlineRequest>> releaseNext(std::uint64_t boundary_ms);
    const std::vector<Request>& originalCohort() const {return originals_;}
    std::size_t releasedCount() const {return cursor_;}
private:
    const std::size_t limit_;
    bool loaded_=false;
    std::size_t cursor_=0;
    std::optional<std::uint64_t> boundary_;
    std::vector<Request> originals_;
};
} // namespace smartelevator
