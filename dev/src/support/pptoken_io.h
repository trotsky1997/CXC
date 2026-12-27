// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "support/byte_output.h"
#if __STDC_HOSTED__
#include <cstdio>
#else
#include <cx/stdio_text.hpp>
#endif

namespace cxc::pptoken_io {
namespace bytes=cxc::support::byte_output;
// Concrete process status of this token tool; internal errors keep status 70.
constexpr int exit_status(bool accepted) noexcept { return accepted?0:1; }
template<class Sink,std::size_t N>
bool fixed(Sink& sink,const char (&text)[N]) {
    return bytes::write_data(sink,text,N-1);
}
template<std::size_t N>
bool token(const char (&type)[N],const std::string& data) {
    auto& sink=bytes::stdout_sink();
    return fixed(sink,type)&&fixed(sink," ")&&
           bytes::write_number(sink,static_cast<unsigned long long>(data.size()))&&
           fixed(sink," ")&&bytes::write_data(sink,data.data(),data.size())&&fixed(sink,"\n");
}
inline bool unsupported_batch(std::FILE* input) {
    if(!input)return false;
    auto& sink=bytes::stdout_sink();
    bool pending=false;
    for(;;) {
        const int c=std::fgetc(input);
        if(c==EOF) {
            if(std::ferror(input))return false;
            return !pending||(fixed(sink,"EXIT_NOT_IMPLEMENTED\n")&&bytes::flush(sink));
        }
        if(c=='\n') {
            if(!fixed(sink,"EXIT_NOT_IMPLEMENTED\n")||!bytes::flush(sink))return false;
            pending=false;
        } else pending=true;
    }
}
template<std::size_t N,class Text>
bool diagnostic(const char (&prefix)[N],const Text& text) {
    auto& sink=bytes::stderr_sink();
    return fixed(sink,prefix)&&bytes::write_part(sink,text)&&fixed(sink,"\n")&&bytes::flush(sink);
}
}
