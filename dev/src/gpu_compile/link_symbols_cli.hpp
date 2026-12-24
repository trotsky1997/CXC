#pragma once
#include "stages.hpp"
#include <iosfwd>
#include <string>

namespace cxc { namespace gpu_compile {

// Parse line-oriented candidates and execute the requested link backend.
// Returns zero on success and writes one JSON object to output.
int run_link_symbols_cli(const std::string& input, Device requested, std::ostream& output);

int run_link_object_symbols_cli(const std::string& input, Device requested, std::ostream& output, bool archive_plan=false);

} } // namespace cxc::gpu_compile
