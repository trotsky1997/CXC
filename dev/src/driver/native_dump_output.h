// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "support/dump_output_fwd.h"
#include <ostream>
#include <string>
#if __STDC_HOSTED__
#include <fstream>
#else
#include <cstdio>
#include <streambuf>
#include <cx/native_output.hpp>
#endif

namespace driver {

enum class DumpFileMode { replace, append };

#if !__STDC_HOSTED__
namespace dump_detail {
class File {
    FILE* file_;
public:
    File(const std::string& path, DumpFileMode mode)
        : file_(std::fopen(path.c_str(), mode == DumpFileMode::append ? "ab" : "wb")) {}
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    ~File() { if (file_) std::fclose(file_); }
    FILE* get() const { return file_; }
    bool close() {
        FILE* owned = file_;
        file_ = nullptr;
        return owned && std::fclose(owned) == 0;
    }
};

// No put area, seek or ownership transfer. The borrowed transaction
// retains its sticky write error even if the ostream state is cleared.
class Buffer final : public std::streambuf {
    cxc::support::DumpOutput& sink_;
public:
    explicit Buffer(cxc::support::DumpOutput& sink) : sink_(sink) {}
protected:
    std::streamsize xsputn(const char* data, std::streamsize count) override {
        return count > 0 && sink_.write(data, static_cast<std::size_t>(count)).good() ? count : 0;
    }
    int_type overflow(int_type value) override {
        if (traits_type::eq_int_type(value, traits_type::eof()))
            return sink_.good() ? traits_type::not_eof(value) : traits_type::eof();
        return sink_.character(traits_type::to_char_type(value)).good() ? value : traits_type::eof();
    }
    int sync() override { return sink_.flush().good() ? 0 : -1; }
};
} // namespace dump_detail
#endif

// Facts may already be in an outer transaction. A file here owns only
// the named stream, including the second (append) ABI-report phase.
template<class Write>
bool write_dump_file(const std::string& path, DumpFileMode mode, Write write) {
#if __STDC_HOSTED__
    std::ofstream file(path, std::ios::binary | (mode == DumpFileMode::append ? std::ios::app : std::ios::trunc));
    if (!file || !write(file)) return false;
    file.close();
    return bool(file);
#else
    dump_detail::File file(path, mode);
    if (!file.get()) return false;
    {
        cxc::support::DumpOutput output(file.get());
        if (!write(output) || !output.flush().good()) return false;
    }
    return file.close();
#endif
}

// Give an existing formatted writer a short-lived view. Publication and
// the final flush/close stay with the owner of the borrowed destination.
template<class Write>
bool write_dump_stream(cxc::support::DumpOutput& sink, Write write) {
    if (!sink) return false;
#if __STDC_HOSTED__
    return write(sink) && bool(sink);
#else
    dump_detail::Buffer buffer(sink);
    std::ostream stream(&buffer);
    return write(stream) && bool(stream) && sink.good();
#endif
}

} // namespace driver
