// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "../../cxc_platform.h"
#include <filesystem>
#include <fstream>
#include <system_error>

namespace driver {
// Publish an AST only after every source has been parsed and the complete
// serialized view is closed. The private staging directory is a sibling of
// the destination, so the commit is one rename, not a copy or truncation.
class AstOutputTransaction {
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
public:
    explicit AstOutputTransaction(const std::string& target) : target_(target) {}
    AstOutputTransaction(const AstOutputTransaction&) = delete;
    AstOutputTransaction& operator=(const AstOutputTransaction&) = delete;
    bool open() {
        // Never redirect a file-view operation into a device, pipe, symlink
        // or directory. No existing target is touched before commit.
        if (!supported_destination() || target_.filename().empty()) return false;
        auto parent = target_.parent_path();
        if (parent.empty()) parent = ".";
#ifdef _WIN32
        const auto prefix = parent / (".cxc-ast-" + std::to_string(GetCurrentProcessId()) + "-");
        for (unsigned i = 0; i != 128; ++i) {
            auto candidate = prefix; candidate += std::to_string(i);
            if (CreateDirectoryW(candidate.c_str(), nullptr)) { directory_ = candidate; break; }
            if (GetLastError() != ERROR_ALREADY_EXISTS) return false;
        }
        if (directory_.empty()) return false;
#else
        auto pattern = (parent / ".cxc-ast-XXXXXX").string();
        if (!mkdtemp(&pattern[0])) return false;
        directory_ = pattern;
#endif
        staged_ = directory_ / "view";
        out_.open(staged_, std::ios::binary);
        return !!out_;
    }
    std::ostream& output() { return out_; }
    bool commit() {
        out_.close();
        if (!out_ || !supported_destination()) return false;
#ifdef _WIN32
        return MoveFileExW(staged_.c_str(), target_.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
        std::error_code ec;
        std::filesystem::rename(staged_, target_, ec);
        return !ec;
#endif
    }
    ~AstOutputTransaction() {
        if (out_.is_open()) out_.close();
        std::error_code ignored;
        if (!staged_.empty()) std::filesystem::remove(staged_, ignored);
        if (!directory_.empty()) std::filesystem::remove(directory_, ignored);
    }
};
}
