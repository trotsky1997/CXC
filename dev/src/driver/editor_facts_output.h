// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_output_transaction.h"
#include "support/byte_output.h"
#include "support/dump_output_fwd.h"
#include <stdexcept>

namespace driver {
// The actual semantic/editor artifact route. One existing transaction owns
// an explicit file; the alternative only borrows process stdout. Caller
// performs the existing real path-identity checks before publication.
class SemanticArtifactOutput {
    enum class State : unsigned char { fresh, active, finished, failed };
    bool file_;
    State state_=State::fresh;
    NativeOutputTransaction transaction_;
public:
    explicit SemanticArtifactOutput(const std::string& target,bool editor_facts)
        : file_(!editor_facts||(!target.empty()&&target!="-")),transaction_(target) {}
    SemanticArtifactOutput(const SemanticArtifactOutput&)=delete;
    SemanticArtifactOutput& operator=(const SemanticArtifactOutput&)=delete;
    bool file_destination() const noexcept {return file_;}
    bool open() {
        if(state_!=State::fresh)return false;
        state_=State::failed;
        if(file_&&!transaction_.open())return false;
        state_=State::active;return true;
    }
    cxc::support::DumpOutput& output() {
        if(state_!=State::active)throw std::logic_error("semantic artifact output is not active");
        return file_?transaction_.output():cxc::support::byte_output::stdout_sink();
    }
    bool finish() {
        if(state_!=State::active)return false;
        state_=State::finished;
        return file_?transaction_.commit():cxc::support::byte_output::flush(cxc::support::byte_output::stdout_sink());
    }
    // No destructor publication. NativeOutputTransaction closes/removes
    // only its own staged file; never closes borrowed stdout.
};
}
