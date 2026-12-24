// Source-only fixtures built directly from the LowIR model. A test driver can
// call lowir_use_def_fixture() and inspect the returned placed instruction
// order, parameter ids, definitions, CSR offsets, and filtered temp operands.
#include "lowir_use_def.hpp"

namespace cxc { namespace gpu_compile {

lowir::FunctionBody lowir_use_def_fixture() {
    lowir::FunctionBody body;
    body.parameter_count = 1;
    body.temps.resize(3);
    body.blocks.resize(1);

    // InstId 0 is a definition using parameter temp 0. InstId 1 is a phi-like
    // instruction whose inline pairs alternate block and temporary values;
    // only the temp entries are included in the use-def operand stream.
    lowir::Instruction first{};
    first.result = 1;
    first.ops[0] = lowir::Value::temp(0);
    first.next = 1;

    lowir::Instruction phi{};
    phi.result = 2;
    phi.ops[0] = lowir::Value::block(0);
    phi.ops[1] = lowir::Value::temp(1);
    phi.ops[2] = lowir::Value::block(0);
    phi.extra_first = 0;
    phi.extra_count = 1;
    phi.next = lowir::kNoId;

    body.instructions.push_back(first);
    body.instructions.push_back(phi);
    body.operands.push_back(lowir::Value::temp(0));
    body.blocks[0].first = 0;
    body.blocks[0].last = 1;
    body.layout.push_back(0);
    return body;
}

} } // namespace cxc::gpu_compile
