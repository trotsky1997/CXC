#include "lowir_fold.hpp"

#include <limits>

namespace cxc { namespace gpu_compile {
namespace {

bool width_and_sign(lowir::Type type, FoldWidth& width, bool& is_signed)
{
    const auto kind = type.kind();
    switch (kind) {
    case lowir::TypeKind::I8: width = FoldWidth::bits8; is_signed = true; return true;
    case lowir::TypeKind::U8: width = FoldWidth::bits8; is_signed = false; return true;
    case lowir::TypeKind::I16: width = FoldWidth::bits16; is_signed = true; return true;
    case lowir::TypeKind::U16: width = FoldWidth::bits16; is_signed = false; return true;
    case lowir::TypeKind::I32: width = FoldWidth::bits32; is_signed = true; return true;
    case lowir::TypeKind::U32: width = FoldWidth::bits32; is_signed = false; return true;
    case lowir::TypeKind::I64: width = FoldWidth::bits64; is_signed = false; return true;
    default: return false;
    }
}

bool opcode(lowir::Opcode op, std::uint8_t sub, FoldOp& out)
{
    // Binary subcodes are the LowIR binary-operation codes, shared by the
    // scalar evaluator and the instruction vocabulary.
    switch (static_cast<lowir::BinaryOp>(sub)) {
    case lowir::BinaryOp::Add: out = FoldOp::add; return true;
    case lowir::BinaryOp::Sub: out = FoldOp::sub; return true;
    case lowir::BinaryOp::Mul: out = FoldOp::mul; return true;
    case lowir::BinaryOp::Div: case lowir::BinaryOp::UDiv: out = FoldOp::div; return true;
    case lowir::BinaryOp::Mod: case lowir::BinaryOp::UMod: out = FoldOp::rem; return true;
    case lowir::BinaryOp::And: out = FoldOp::bit_and; return true;
    case lowir::BinaryOp::Or: out = FoldOp::bit_or; return true;
    case lowir::BinaryOp::Xor: out = FoldOp::bit_xor; return true;
    case lowir::BinaryOp::Shl: out = FoldOp::shl; return true;
    case lowir::BinaryOp::Shr: case lowir::BinaryOp::UShr: out = FoldOp::shr; return true;
    default: (void)op; return false;
    }
}

bool literal(const lowir::FunctionBody& body, lowir::Value value, std::uint64_t& bits)
{
    if (value.kind != lowir::ValueKind::Integer || value.index >= body.literals.size()) return false;
    const auto& v = body.literals[value.index];
    if (v.high != 0) return false;
    bits = v.low;
    return true;
}

} // namespace

LowirFoldPlan plan_lowir_folds(const lowir::FunctionBody& body)
{
    LowirFoldPlan plan;
    for (lowir::InstId id = 0; id < body.instructions.size(); ++id) {
        const auto& inst = body.instructions[id];
        if (inst.op != lowir::Opcode::Binary) continue;
        FoldOp op;
        FoldWidth width;
        bool is_signed;
        if (!opcode(inst.op, inst.sub, op) || !width_and_sign(inst.type, width, is_signed)) continue;
        std::uint64_t lhs, rhs;
        if (!literal(body, inst.ops[0], lhs) || !literal(body, inst.ops[1], rhs)) continue;
        const auto operation = static_cast<lowir::BinaryOp>(inst.sub);
        is_signed = operation == lowir::BinaryOp::Div || operation == lowir::BinaryOp::Mod || operation == lowir::BinaryOp::Shr;
        FoldInput input{op, width, is_signed, lhs, rhs};
        plan.items.push_back({id, input});
    }
    return plan;
}

LowirFoldPlan plan_unflagged_lowir_folds(const lowir::FunctionBody& body)
{
    auto plan=plan_lowir_folds(body);
    // Each item was emitted for its actual ordinal in body.instructions.
    // Stable one-pass compaction; only shrink the existing owned storage.
    std::size_t kept=0;
    for(std::size_t read=0;read<plan.items.size();++read) {
        if(body.instructions[plan.items[read].instruction].flags!=0)continue;
        if(kept!=read)plan.items[kept]=plan.items[read];
        ++kept;
    }
    if(kept!=plan.items.size())plan.items.resize(kept);
    return plan;
}

LowirFoldFactsPlan plan_lowir_fold_facts(const lowir::FunctionBody& body)
{
    LowirFoldFactsPlan facts;
    facts.plan=plan_unflagged_lowir_folds(body);
    // The original planner emits distinct increasing instruction ordinals;
    // the stable flag compaction preserves this. Merge the owned plan with
    // the original body, consuming each candidate once without a bitmap.
    std::size_t candidate=0;
    for(std::size_t id=0;id<body.instructions.size();++id) {
        if(candidate<facts.plan.items.size()&&facts.plan.items[candidate].instruction==id) {
            ++candidate;
        } else if(body.instructions[id].op==lowir::Opcode::Binary) {
            facts.skipped.push_back(static_cast<lowir::InstId>(id));
        }
    }
    return facts;
}

LowirFoldResult fold_lowir(const LowirFoldPlan& plan, Device requested)
{
    LowirFoldResult out;
    out.values.reserve(plan.items.size());
    for (const auto& item : plan.items) out.values.push_back({item.instruction, std::nullopt, FoldStatus::invalid});

    if (requested == Device::gpu) {
#if defined(CXC_GPU_CUDA)
        std::vector<FoldInput> inputs;
        inputs.reserve(plan.items.size());
        for (const auto& item : plan.items) inputs.push_back(item.input);
        auto gpu = fold_gpu(inputs);
        if (!gpu) { out.error = gpu.error; return out; }
        out.used = gpu.used;
        for (std::size_t i = 0; i < gpu.value.size(); ++i) {
            out.values[i].status = gpu.value[i].status;
            if (gpu.value[i].status == FoldStatus::folded) out.values[i].value = gpu.value[i].value;
        }
        return out;
#else
        out.error = "GPU folding is unsupported: CUDA backend was not built";
        return out;
#endif
    }

    if (requested == Device::automatic) {
#if defined(CXC_GPU_CUDA)
        auto gpu = fold_lowir(plan, Device::gpu);
        if (gpu) return gpu;
#endif
    }
    out.used = Device::cpu;
    for (std::size_t i = 0; i < plan.items.size(); ++i) {
        const auto result = fold_scalar(plan.items[i].input);
        out.values[i].status = result.status;
        if (result.status == FoldStatus::folded) out.values[i].value = result.value;
    }
    return out;
}

LowirFoldResult fold_lowir(const lowir::FunctionBody& body, Device requested)
{
    return fold_lowir(plan_lowir_folds(body), requested);
}

} } // namespace cxc::gpu_compile
