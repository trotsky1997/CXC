#pragma once

#include "direct_call_codegen.hpp"

#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Each entry selects a local function with the wrapper's ABI. The caller must
// establish locality and exclude stack-passed arguments, variadic signatures,
// and other signatures requiring argument marshalling.
struct DirectCallRequest {
    ::gpu_compile::Target target;
    ::gpu_compile::Abi abi;
    lowir::SymbolId local_symbol;
};

// CUDA batch emission. Results retain input order and own their bytes and
// unresolved relocations. Invalid requests receive the same status as the CPU
// emitter, with empty bytes and relocations. A CUDA/runtime failure returns an
// empty batch and sets error. An empty input succeeds without a CUDA device.
// No symbol lookup, linking, executable allocation, or code execution occurs.
//
// Integration: compile direct_call_cuda.cu with the project's CUDA target and
// link its object and CUDA runtime into the caller. Include this header and
// call encode_direct_call_batch_gpu(requests, error). Check error before using
// results, then check each DirectCallCode::status. Use encode_direct_call_cpu
// for the CPU route. A build without the CUDA object must not call the GPU API.
std::vector<DirectCallCode> encode_direct_call_batch_gpu(
    const std::vector<DirectCallRequest>& requests, std::string& error);

} } // namespace cxc::gpu_compile
