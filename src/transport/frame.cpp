#include "smartelevator/transport.hpp"
#include <new>

namespace smartelevator::transport {
Result<std::string> encodeFrame(std::string_view payload) {
    try {
        if (payload.empty() || payload.size() > max_frame || !validUtf8Text(std::string(payload)))
            return Error{ErrorCode::invalid_input, "Invalid frame length/UTF-8"};
        std::string out;
        const auto n = static_cast<std::uint32_t>(payload.size());
        for (int shift : {24, 16, 8, 0})
            out += static_cast<char>((n >> shift) & 255);
        out.append(payload);
        return out;
    } catch (const std::bad_alloc &) {
        return Error{ErrorCode::resource_limit, "Frame allocation failed"};
    }
}
Result<std::vector<std::string>> FrameDecoder::feed(std::string_view bytes) {
    if (failed_)
        return Error{ErrorCode::session_fault, "Frame decoder is terminal"};
    try {
        std::vector<std::string> frames;
        // Bounded API call as well as bounded frames; sockets feed at most 512 bytes.
        if (bytes.size() > 4 * (max_frame + 4)) {
            failed_ = true;
            return Error{ErrorCode::resource_limit, "Receive chunk exceeds budget"};
        }
        for (unsigned char byte : bytes) {
            if (prefix_ < 4) {
                length_ = (length_ << 8) | byte;
                if (++prefix_ == 4) {
                    if (length_ == 0 || length_ > max_frame) {
                        failed_ = true;
                        return Error{ErrorCode::resource_limit,
                                     "Zero/oversized frame rejected before payload allocation"};
                    }
                    payload_.reserve(length_);
                }
            } else {
                payload_ += static_cast<char>(byte);
                if (payload_.size() == length_) {
                    if (!validUtf8Text(payload_)) {
                        failed_ = true;
                        return Error{ErrorCode::invalid_input, "Invalid frame UTF-8"};
                    }
                    if (frames.size() == 16) {
                        failed_ = true;
                        return Error{ErrorCode::resource_limit, "Too many coalesced frames"};
                    }
                    frames.push_back(std::move(payload_));
                    payload_.clear();
                    length_ = 0;
                    prefix_ = 0;
                }
            }
        }
        return frames;
    } catch (const std::bad_alloc &) {
        failed_ = true;
        return Error{ErrorCode::resource_limit, "Receive frame allocation failed"};
    }
}
Result<void> FrameDecoder::finish() {
    if (failed_)
        return Error{ErrorCode::session_fault, "Frame decoder is terminal"};
    if (prefix_ || !payload_.empty()) {
        failed_ = true;
        return Error{ErrorCode::io, "Connection closed during a frame"};
    }
    return std::monostate{};
}
} // namespace smartelevator::transport
