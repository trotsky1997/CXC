#pragma once
#include "frame.hpp"
#include "host_io.hpp"
#include "heap_calls.hpp"
#include "memory_stream_calls.hpp"
#include <functional>
#include <string_view>

namespace cxc { namespace interpret {
struct Limits {
    std::uint64_t max_steps = 1000000;
    std::size_t max_call_depth = 128;
    MemoryLimits memory;
};
struct Execution {
    RuntimeValue returned = Scalar{};
    std::uint64_t instructions = 0;
};
class Engine {
    const lowir::Program& program_;
    Limits limits_;
    Memory memory_;
    HeapAllocations heap_;
    ExceptionStorage exceptions_;
    MemoryStreamCalls memory_streams_;
    const Globals* globals_ = nullptr;
    HostIO* host_ = nullptr;
    std::function<bool()> cancelled_;
    std::uint64_t steps_ = 0;
    std::vector<lowir::SymbolId> exit_callbacks_;
    Result<RuntimeValue> external(lowir::SymbolId, const std::vector<RuntimeValue>&, const lowir::Signature&, std::size_t depth);
    std::optional<Result<RuntimeValue>> exception_external(lowir::SymbolId,
        const std::vector<RuntimeValue>&, const lowir::Signature&, std::size_t depth);
    std::optional<Result<RuntimeValue>> lifetime_external(lowir::SymbolId,
        const std::vector<RuntimeValue>&, const lowir::Signature&);
    Result<RuntimeValue> finish_exit_callbacks();
    Result<RuntimeValue> call(lowir::SymbolId,const std::vector<RuntimeValue>&,std::size_t depth);
public:
    Engine(const lowir::Program& p, Limits l = {}, std::function<bool()> cancelled = {}, HostIO* host = nullptr)
        : program_(p), limits_(l), memory_(l.memory, p.pointer_type().pointer_bytes()), heap_(memory_), exceptions_(memory_),
          memory_streams_(memory_,{l.memory.max_objects,l.memory.max_bytes}),host_(host), cancelled_(std::move(cancelled)) {}
    Result<Execution> run(lowir::SymbolId,const std::vector<RuntimeValue>& arguments = {});
    Result<Execution> run(std::string_view entry,const std::vector<RuntimeValue>& arguments = {});
    // C program entry subset: fixed (i32 argc, ptr argv) -> i32. Argument
    // objects live through startup, entry and finalizers, then become stale.
    Result<Execution> run_argv(lowir::SymbolId, std::string_view program_name,
                               const std::vector<std::string>& arguments = {});
    Result<Execution> run_argv(std::string_view entry, std::string_view program_name,
                               const std::vector<std::string>& arguments = {});
};
} } // namespace cxc::interpret
