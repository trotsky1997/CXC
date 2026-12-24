#pragma once

#include "stages.hpp"

#include <iosfwd>
#include <string>

namespace cxc { namespace gpu_compile {

// Executes a bounded local retained-material script and writes one JSON result.
// Returns zero when the script was parsed and all operations succeeded.
int run_resident_session_cli(const std::string& script, Device requested,
                             std::ostream& output);

// Reads a budget followed by command lines. Each command produces one flushed
// JSON line. The caller retains ownership of both streams. Command failures
// are reported in their replies and do not terminate the session.
// Returns zero on successful completion and nonzero on errors.
int run_resident_session_stream(std::istream& input, Device requested,
                                std::ostream& output);

} } // namespace cxc::gpu_compile
