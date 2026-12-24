#pragma once
#include "memory.hpp"
#include "global_memory.hpp"
#include "stack_storage.hpp"
#include "exception_state.hpp"
#include <variant>

namespace cxc { namespace interpret {
using RuntimeValue = std::variant<Scalar, Address, StackMark>;
struct Frame {
    const lowir::FunctionBody& body;
    Memory& memory;
    const Globals* globals = nullptr;
    StackStorage stack;
    std::vector<std::optional<RuntimeValue>> temporaries;
    std::vector<Address> slots;
    ExceptionRegions exception_regions;
    std::shared_ptr<ExceptionObject> exception;
    std::uint64_t exception_selector = 0;
    Frame(const lowir::FunctionBody& b, Memory& m, const Globals* g = nullptr)
        : body(b), memory(m), globals(g), stack(m) {}
    ~Frame();
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
    Result<bool> initialize(const std::vector<RuntimeValue>& arguments);
    Result<RuntimeValue> operand(lowir::Value, lowir::TypeKind expected);
    Result<bool> define(lowir::TempId, RuntimeValue);
};
Result<Scalar> scalar_operand(Frame&, lowir::Value, lowir::TypeKind);
Result<Address> address_operand(Frame&, lowir::Value);
Result<StackMark> mark_operand(Frame&, lowir::Value);
Result<std::optional<RuntimeValue>> evaluate_instruction(Frame&, const lowir::Instruction&);
} } // namespace cxc::interpret
