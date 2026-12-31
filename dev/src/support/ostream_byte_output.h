// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <limits>
#include <ostream>

namespace cxc::support::byte_output {
// The same counted writes serve hosted maintenance and selected Native
// consumers that explicitly own a real standard output stream.
inline bool good(std::ostream& sink) { return static_cast<bool>(sink); }
inline bool write_data(std::ostream& sink,const char* data,std::size_t count) {
    const auto maximum=static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max());
    while(count) {
        const auto chunk=count>maximum?maximum:count;
        sink.write(data,static_cast<std::streamsize>(chunk));
        if(!sink)return false;
        data+=chunk;count-=chunk;
    }
    return good(sink);
}
inline bool write_number(std::ostream& sink,unsigned long long value) {
    sink<<value;return good(sink);
}
inline bool write_number(std::ostream& sink,long long value) {
    sink<<value;return good(sink);
}
inline bool flush(std::ostream& sink) {sink.flush();return good(sink);}
} // namespace cxc::support::byte_output
