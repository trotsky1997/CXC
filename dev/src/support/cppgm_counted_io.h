// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "support/byte_output.h"
#include "support/phase_duration_text.h"
#include <stdexcept>
#if __STDC_HOSTED__
#include <cstdio>
#else
#include <cx/stdio.hpp>
#endif

namespace cxc::support::byte_output {
// An explicit phase-time part, never a generic double-to-text overload.
struct PhaseMilliseconds {
    PhaseDurationText text{};
    explicit PhaseMilliseconds(double value) {
        if(!phase_duration_text(value,text))throw std::runtime_error("invalid phase duration");
    }
};
template<class Sink>
bool write_part(Sink& sink,const PhaseMilliseconds& part) {
    return write_data(sink,part.text.bytes,part.text.size);
}
template<class Sink,class... Parts>
bool write_report_line(Sink& sink,const Parts&... parts) {
    const bool written=write_report(sink,parts...,"\n");
    const bool flushed=flush(sink);
    return written&&flushed;
}

// The existing cppgm protocol does not consume line contents. Avoid a
// line owner/allocation, and do not request a large blocking fread which
// would withhold a reply to an interactive client after one input line.
template<class Sink>
bool not_implemented_batch(std::FILE* input,Sink& sink) {
    if(!input)return false;
    bool pending=false;
    for(;;) {
        char byte;
        const auto n=std::fread(&byte,1,1,input);
        if(std::ferror(input))return false;
        if(n==1) {
            if(byte=='\n') {
                if(!write_report_line(sink,"EXIT_NOT_IMPLEMENTED"))return false;
                pending=false;
            } else pending=true;
        } else {
            if(!std::feof(input))return false;
            return !pending||write_report_line(sink,"EXIT_NOT_IMPLEMENTED");
        }
    }
}
} // namespace cxc::support::byte_output
