#pragma once
#include "gui_snapshot.hpp"
#include <array>
#include <memory>
#include <mutex>

namespace smartelevator {
struct RunResult;
struct PresentationFrame {
    std::uint64_t generation,serial;
    std::size_t channel;
    double display_time_s;
    std::shared_ptr<const GuiSnapshot> snapshot;
    std::shared_ptr<const RunResult> terminal_result=nullptr;
};
// Two fixed slots coalesce display frames only; terminal evidence has immutable shared ownership.
class PresentationMailbox {
public:
    void reset(std::uint64_t generation){std::lock_guard<std::mutex> lock(mutex_);generation_=generation;frames_={};serials_={};}
    bool publish(PresentationFrame frame){
        std::lock_guard<std::mutex> lock(mutex_);
        if(frame.generation!=generation_||frame.channel>=2||frame.serial<=serials_[frame.channel]||!frame.snapshot)return false;
        serials_[frame.channel]=frame.serial;frames_[frame.channel]=std::move(frame);return true;
    }
    std::array<std::optional<PresentationFrame>,2> take(){std::lock_guard<std::mutex> lock(mutex_);auto frames=std::move(frames_);frames_={};return frames;}
private:
    std::mutex mutex_;
    std::uint64_t generation_=0;
    std::array<std::uint64_t,2> serials_{};
    std::array<std::optional<PresentationFrame>,2> frames_{};
};
} // namespace smartelevator
