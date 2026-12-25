// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "../../cxc_platform.h"
#include <filesystem>
#include <fstream>
#include <system_error>

namespace driver {
// Publish a completed native compiler output after the caller has accepted
// its proof and the serialized content is closed. The private staging directory is a sibling of
// the destination, so the commit is one rename, not a copy or truncation.
class NativeOutputTransaction {
    std::filesystem::path target_;
    std::filesystem::path directory_;
    std::filesystem::path staged_;
    std::ofstream out_;
    bool supported_destination() const {
        std::error_code ec;
        const auto status = std::filesystem::symlink_status(target_, ec);
        if (status.type() == std::filesystem::file_type::not_found)
            return true;
        return !ec && std::filesystem::is_regular_file(status);
    }
    bool reserve() {
        // Never redirect a compiler output into a device, pipe, symlink
        // or directory. No existing target is touched before commit.
        if (!directory_.empty() || !supported_destination() || target_.filename().empty()) return false;
        auto parent = target_.parent_path();
        if (parent.empty()) parent = ".";
#ifdef _WIN32
        const auto prefix = parent / (".cxc-output-" + std::to_string(GetCurrentProcessId()) + "-");
        for (unsigned i = 0; i != 128; ++i) {
            auto candidate = prefix; candidate += std::to_string(i);
            if (CreateDirectoryW(candidate.c_str(), nullptr)) { directory_ = candidate; break; }
            if (GetLastError() != ERROR_ALREADY_EXISTS) return false;
        }
        if (directory_.empty()) return false;
#else
        auto pattern = (parent / ".cxc-output-XXXXXX").string();
        if (!mkdtemp(&pattern[0])) return false;
        directory_ = pattern;
#endif
        staged_ = directory_ / "payload";
        return true;
    }
    bool publish_file() {
        std::error_code ec;
        if (!supported_destination() ||
            std::filesystem::symlink_status(staged_,ec).type() != std::filesystem::file_type::regular || ec)
            return false;
#ifdef _WIN32
        return MoveFileExW(staged_.c_str(), target_.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
        std::filesystem::rename(staged_, target_, ec);
        return !ec;
#endif
    }
public:
    explicit NativeOutputTransaction(const std::string& target) : target_(target) {}
    NativeOutputTransaction(const NativeOutputTransaction&) = delete;
    NativeOutputTransaction& operator=(const NativeOutputTransaction&) = delete;
    bool open() {
        if (!reserve()) return false;
        out_.open(staged_, std::ios::binary);
        return !!out_;
    }
    std::ostream& output() { return out_; }
    bool commit() {
        out_.close();
        return bool(out_) && publish_file();
    }
    // A bounded streaming writer opens, writes and closes the private
    // file itself. Only a completed regular file may be published.
    bool stage_external(std::string& path) {
        if (!reserve()) return false;
        path = staged_.string();
        return true;
    }
    bool commit_external() {
        return !out_.is_open() && publish_file();
    }
    ~NativeOutputTransaction() {
        if (out_.is_open()) out_.close();
        std::error_code ignored;
        if (!staged_.empty()) std::filesystem::remove(staged_, ignored);
        if (!directory_.empty()) std::filesystem::remove(directory_, ignored);
    }
};
}
