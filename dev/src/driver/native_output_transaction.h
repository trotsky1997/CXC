// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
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

#else
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <cx/native_platform_linux.hpp>
#include <cx/native_output.hpp>
#include <cx/inline_object_slot.hpp>

namespace driver {
// Exact Native output transaction, not filesystem or stream emulation.
// Caller owns an explicit, non-racing output path/context. A closed
// regular payload can be atomically renamed within its parent; no fsync
// or proof against concurrent hostile parent/leaf mutation.
class NativeOutputTransaction {
    friend class NativeLinkTransactionFile;
    std::string target_,directory_,staged_;
    union SinkStorage {
        unsigned char empty;
        cx::native::OutputStream stream;
        SinkStorage() noexcept:empty(0){}
        ~SinkStorage() noexcept {}
    } sink_;
    FILE* file_=nullptr;
    bool external_=false;

    bool supported_destination() const noexcept {
        return target_.size()<cx::native::capture_path_max_extent &&
            cx::native::output_destination_allowed(target_.c_str(),target_.size()+1)==1;
    }
    bool reserve() {
        if(!directory_.empty()||!supported_destination())return false;
        std::size_t prefix=0;
        for(std::size_t i=0;i<target_.size();++i)if(target_[i]=='/')prefix=i+1;
        if(prefix==target_.size())return false;
        const std::size_t parent_size=prefix?prefix:2;
        constexpr char pattern_suffix[]=".cxc-output-XXXXXX";
        constexpr char payload_suffix[]="/payload";
        if(parent_size>cx::native::capture_path_max_extent-
                       (sizeof(pattern_suffix)-1+sizeof(payload_suffix)))return false;
        std::string pattern=prefix?std::string(target_.data(),prefix):std::string("./");
        pattern.append(pattern_suffix);
        if(!::mkdtemp(pattern.data()))return false;
        // Move is nonthrowing and immediately records owned directory.
        // If the following counted string allocation throws, destruction
        // still removes the directory; no destination has been opened.
        directory_=std::move(pattern);
        staged_=directory_;
        staged_.append(payload_suffix);
        return true;
    }
    bool publish_file() noexcept {
        if(staged_.empty())return false;
        return cx::native::publish_staged_output(staged_.c_str(),staged_.size()+1,
                                                 target_.c_str(),target_.size()+1)==0;
    }
    bool close_stream() noexcept {
        if(!file_)return false;
        const bool flushed=sink_.stream.flush().good();
        sink_.stream.~OutputStream();
        sink_.empty=0;
        FILE* owned=file_;file_=nullptr;
        const int closed=std::fclose(owned);
        return flushed&&closed==0;
    }
public:
    explicit NativeOutputTransaction(const std::string& target):target_(target){}
    NativeOutputTransaction(const NativeOutputTransaction&)=delete;
    NativeOutputTransaction& operator=(const NativeOutputTransaction&)=delete;
    bool open() {
        if(!reserve())return false;
        int descriptor=cx::native::open_capture(staged_.c_str(),staged_.size()+1);
        if(descriptor<0)return false;
        FILE* opened=::fdopen(descriptor,"wb");
        if(!opened){(void)cx::native::close_capture(descriptor);return false;}
        // fdopen success consumes the actual descriptor. Borrowed sink
        // construction cannot throw or allocate; FILE remains our owner.
        ::new (cx::rt::inline_slot_detail::placement_address{&sink_.stream})
            cx::native::OutputStream(opened);
        file_=opened;return true;
    }
    cx::native::OutputStream& output() noexcept {
        if(!file_)__builtin_trap();
        return sink_.stream;
    }
    bool commit() noexcept {return close_stream()&&publish_file();}
    bool stage_external(std::string& path) {
        if(!reserve())return false;
        path=staged_;external_=true;return true;
    }
    bool commit_external() noexcept {return external_&&!file_&&publish_file();}
    ~NativeOutputTransaction() noexcept {
        if(file_)(void)close_stream();
        if(!staged_.empty())(void)cx::native::remove_capture_file(staged_.c_str(),staged_.size()+1);
        if(!directory_.empty())(void)cx::native::remove_capture_directory(directory_.c_str(),directory_.size()+1);
    }
};
}
#endif
