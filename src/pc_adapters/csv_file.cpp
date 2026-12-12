#include "smartelevator/csv_file.hpp"
#include <atomic>
#include <chrono>
#include <fstream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace smartelevator {
namespace {
struct Staging {
    std::filesystem::path directory, payload;
    ~Staging() {
        std::error_code ignored;
        if (!payload.empty()) std::filesystem::remove(payload, ignored);
        if (!directory.empty()) std::filesystem::remove(directory, ignored);
    }
};
}
Result<std::size_t> writeCsvBytes(std::ostream& out, std::string_view bytes) {
    try { out.write(bytes.data(),static_cast<std::streamsize>(bytes.size())); out.flush(); }
    catch(const std::ios_base::failure&) { return Error{ErrorCode::io,"CSV stream write/flush failed"}; }
    if (!out) return Error{ErrorCode::io,"CSV stream write/flush failed"};
    return bytes.size();
}

Result<std::size_t> publishCsvBytes(const std::filesystem::path& destination, std::string_view bytes,
                                    CsvPublication method) {
    try {
        if (destination.empty() || destination.filename().empty()) return Error{ErrorCode::io,"Invalid CSV destination"};
        const auto parent=destination.has_parent_path()?destination.parent_path():std::filesystem::path(".");
        Staging staging;
        static std::atomic<std::uint64_t> serial{0};
        for (unsigned retry=0;retry<64;++retry) {
            auto candidate=parent/(".elevator-export-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(serial++));
            std::error_code ec;
            if (std::filesystem::create_directory(candidate,ec)) { staging.directory=std::move(candidate); break; }
            if (ec) return Error{ErrorCode::io,"Cannot create CSV staging directory: "+ec.message()};
        }
        if (staging.directory.empty()) return Error{ErrorCode::io,"CSV staging names exhausted"};
        staging.payload=staging.directory/"payload";
        std::ofstream out(staging.payload,std::ios::binary|std::ios::out);
        auto written=writeCsvBytes(out,bytes);
        if (auto* error=std::get_if<Error>(&written)) return *error;
        out.close();
        if (!out) return Error{ErrorCode::io,"CSV staging close failed"};
        std::error_code ec;
#ifdef _WIN32
        if (method==CsvPublication::native_no_replace) {
            if (!MoveFileExW(staging.payload.c_str(),destination.c_str(),0))
                ec=std::error_code(static_cast<int>(GetLastError()),std::system_category());
        } else
#else
        (void)method;
#endif
        {
            std::filesystem::create_hard_link(staging.payload,destination,ec);
        }
        if (ec) return Error{ErrorCode::io,"Cannot publish CSV without replacement (existing target or unsupported/I/O path): "+ec.message()};
        return bytes.size();
    } catch(const std::filesystem::filesystem_error& e) {
        return Error{ErrorCode::io,"CSV filesystem failure: "+std::string(e.what())};
    } catch(const std::bad_alloc&) {
        return Error{ErrorCode::resource_limit,"CSV publication memory exhausted"};
    }
}
}
