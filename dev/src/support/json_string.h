// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#include <ostream>
#else
#include "byte_output.h"
#endif
#include <string>
#include "quoted_byte_runs.h"
namespace support {
#if __STDC_HOSTED__
using JsonSink = std::ostream;
using JsonWriter = JsonSink&;
#else
using JsonSink = cx::native::OutputStream;

// Keep the existing JSON field order and spelling on the selected byte sink.
// A failed chunk ends output even if the underlying sink can accept more.
class JsonWriter {
    JsonSink& sink_;
    bool ok_;
public:
    explicit JsonWriter(JsonSink& sink) : sink_(sink), ok_(cxc::support::byte_output::good(sink)) {}
    explicit operator bool() const { return ok_; }
    void write(const char* data, std::size_t size) {
        if (ok_) ok_ = cxc::support::byte_output::write_data(sink_, data, size);
    }
    template<class T> JsonWriter& operator<<(const T& part) {
        if (ok_) ok_ = cxc::support::byte_output::write_part(sink_, part);
        return *this;
    }
};
#endif

// Native callers use either the checked byte sink or a standard output
// stream. Keep both on this single escaping and short-write path.
template<class Writer>
inline void write_json_string(Writer& out, const std::string& value)
{
    auto emit = [&](const char* bytes,std::size_t count) {
#if __STDC_HOSTED__
        out.write(bytes,static_cast<std::streamsize>(count));
#else
        out.write(bytes,count);
#endif
        return static_cast<bool>(out);
    };
    auto width = [](std::size_t) -> std::size_t { return 1; };
    (void)::cxc::support::emit_quoted_bytes(emit,value.data(),value.size(),
        ::cxc::support::QuoteControls::unicode_all,width);
}

}
