#include "engine.hpp"
#include "exception_type_match.hpp"
#include "call_target.hpp"
#include "cpp_allocation_calls.hpp"
#include "lowir/startup_sections.h"
#include "math_calls.hpp"
#include "wide_float_parse_calls.hpp"
#include "wide_ctype_calls.hpp"
#include "wide_string_search_calls.hpp"
#include "wide_bounded_string_calls.hpp"
#include "math_neighbor_calls.hpp"
#include "math_special_calls.hpp"
#include "math_binary_calls.hpp"
#include "math_classification_calls.hpp"
#include "float_classify_calls.hpp"
#include "math_exponent_calls.hpp"
#include "math_hyperbolic_calls.hpp"
#include "math_log_calls.hpp"
#include "utf8_calls.hpp"
#include "integer_sort_calls.hpp"
#include "wide_string_calls.hpp"
#include "wide_memory_calls.hpp"
#include "wide_number_calls.hpp"
#include "wide_token_calls.hpp"
#include "string_case_calls.hpp"
#include "math_round_calls.hpp"
#include "math_trig_calls.hpp"
#include "numeric_scan_calls.hpp"
#include "memory_ops.hpp"
#include "program_arguments.hpp"
#include "string_calls.hpp"
#include "string_search.hpp"
#include "ctype_calls.hpp"
#include "number_parse.hpp"
#include "format_calls.hpp"
#include "float_parse_calls.hpp"
#include "memory_search.hpp"
#include "string_split_calls.hpp"
#include "string_alloc_calls.hpp"
#include "scan_format_calls.hpp"
#include "string_locale_calls.hpp"
#include "integer_c_calls.hpp"
#include "machine/call_arguments.h"
#include "machine/exception_clauses.h"
#include <algorithm>

#include <new>
#include <utility>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using Op = lowir::Opcode;
using VK = lowir::ValueKind;
using Ret = Result<RuntimeValue>;

bool valid_range(std::size_t start, std::size_t length, std::size_t total) {
    return start <= total && length <= total - start;
}

Error annotate(Error error, lowir::SymbolId symbol, const lowir::FunctionBody* body=nullptr,
               lowir::InstId index=lowir::kNoId, const lowir::Program* program=nullptr) {
    if (error.symbol == lowir::kNoId) error.symbol = symbol;
    if (error.instruction == lowir::kNoId && body && index < body->instructions.size()) {
        error.instruction = index;
        const auto& instruction = body->instructions[index];
        if (instruction.location <= body->locations.size()) error.location = body->location_of(instruction);
    }
    if (error.source_file.empty() && program && error.location.file && error.location.file < program->names.size())
        error.source_file = program->spelling(error.location.file);
    return error;
}
}

Result<Execution> Engine::run(std::string_view entry, const std::vector<RuntimeValue>& args) {
    for (std::size_t i = 0; i < program_.symbols.size(); ++i)
        if (entry == program_.spelling(program_.symbols[i].name))
            return run(static_cast<lowir::SymbolId>(i), args);
    return Result<Execution>::failure(ErrorCode::missing_symbol, "entry function not found");
}

Result<Execution> Engine::run_argv(std::string_view entry, std::string_view name,
                                   const std::vector<std::string>& args) {
    for (std::size_t index = 0; index < program_.symbols.size(); ++index)
        if (entry == program_.spelling(program_.symbols[index].name))
            return run_argv(static_cast<lowir::SymbolId>(index), name, args);
    return Result<Execution>::failure(ErrorCode::missing_symbol, "entry function not found");
}

Result<Execution> Engine::run_argv(lowir::SymbolId entry, std::string_view name,
                                   const std::vector<std::string>& args) {
    auto fail = [&](ErrorCode code, const char* message) {
        Error error{code, message}; error.symbol = entry;
        return Result<Execution>::failure(std::move(error));
    };
    if (entry >= program_.symbols.size()) return fail(ErrorCode::missing_symbol, "invalid function symbol");
    const auto& symbol = program_.symbols[entry];
    if (symbol.kind != lowir::SymbolKind::FunctionDefinition || symbol.detail >= program_.functions.size())
        return fail(ErrorCode::unsupported, "program argv requires a defined interpreter entry function");
    const auto& function = program_.functions[symbol.detail];
    if (function.signature >= program_.signatures.size() || !function.body)
        return fail(ErrorCode::malformed, "program entry has no function signature or body");
    const auto& signature = program_.signatures[function.signature];
    if (!valid_range(signature.first_parameter, signature.parameter_count, program_.parameters.size()))
        return fail(ErrorCode::malformed, "program entry parameter range is invalid");
    if (signature.parameter_count != 2 || signature.result.kind() != K::I32 ||
        signature.boundary.arity != ir_model::CAM_FIXED ||
        program_.parameters[signature.first_parameter].type.kind() != K::I32 ||
        program_.parameters[signature.first_parameter + 1].type != program_.pointer_type())
        return fail(ErrorCode::unsupported, "program argv requires a fixed (i32, target ptr) -> i32 entry");
    const auto layout = target_model::data_layout(program_.target);
    if (layout.byte_order != target_model::ByteOrder::Little ||
        (layout.pointer_bytes != 4 && layout.pointer_bytes != 8))
        return fail(ErrorCode::unsupported, "program argv target memory layout is unavailable");
    auto owned = ProgramArguments::create(memory_, name, args);
    if (!owned) return Result<Execution>::failure(owned.error);
    try {
        return run(entry, {RuntimeValue{owned->argc()}, RuntimeValue{owned->argv()}});
    } catch (const std::bad_alloc&) {
        return fail(ErrorCode::limit, "program entry argument allocation failed");
    }
}

Result<Execution> Engine::run(lowir::SymbolId entry, const std::vector<RuntimeValue>& args) {
    steps_ = 0;
    exit_callbacks_.clear();
    struct ClearExitCallbacks {
        std::vector<lowir::SymbolId>& callbacks;
        ~ClearExitCallbacks() { callbacks.clear(); }
    } clear_exit{exit_callbacks_};
    exceptions_.clear();
    memory_streams_.clear();
    struct ClearStreams { MemoryStreamCalls& streams; ~ClearStreams(){streams.clear();} } clear_streams{memory_streams_};
    struct ClearExceptions { ExceptionStorage& storage; ~ClearExceptions() { storage.clear(); } } clear_exceptions{exceptions_};
    struct ClearHeap { HeapAllocations& heap; ~ClearHeap() { heap.clear(); } } clear_heap{heap_};
    auto failed = [](Error error) {
        if (error.code == ErrorCode::thrown) {
            error.code = ErrorCode::uncaught_exception;
            error.message = "uncaught interpreted C++ exception";
        }
        return Result<Execution>::failure(std::move(error));
    };
    try {
        auto globals = Globals::create(program_, memory_);
        if (!globals) return Result<Execution>::failure(globals.error);
        globals_ = &*globals;
        struct ClearGlobals {
            const Globals*& current;
            ~ClearGlobals() { current = nullptr; }
        } clear{globals_};

        std::vector<lowir::StartupFunction> initializers, finalizers;
        std::string lifetime_error;
        if (!lowir::startup_functions(program_, initializers, lifetime_error, &finalizers))
            return Result<Execution>::failure(ErrorCode::malformed, std::move(lifetime_error));
        // Native fini-array hooks are the oldest exit actions. Later source
        // registrations run first; a callback registered by a fini hook is
        // likewise consumed before the next older hook.
        if (finalizers.size() > limits_.memory.max_objects)
            return Result<Execution>::failure(ErrorCode::limit, "native shutdown callback budget exceeded");
        for (const auto& finalizer : finalizers) exit_callbacks_.push_back(finalizer.symbol);
        for (const auto& initializer : initializers) {
            auto initialized = call(initializer.symbol, {}, 0);
            if (!initialized) return failed(initialized.error);
        }
        auto result = call(entry, args, 0);
        if (!result) return failed(result.error);
        auto exited = finish_exit_callbacks();
        if (!exited) return failed(exited.error);
        return Result<Execution>::success(Execution{std::move(*result), steps_});
    } catch (const std::bad_alloc&) {
        return Result<Execution>::failure(ErrorCode::limit, "interpreter allocation failed");
    }
}

Ret Engine::external(lowir::SymbolId id, const std::vector<RuntimeValue>& args,
                     const lowir::Signature& signature, std::size_t depth) {
    const auto& symbol = program_.symbols[id];
    const std::string_view name = program_.spelling(
        symbol.metadata.object ? symbol.metadata.object : symbol.name);
    if (auto exception = exception_external(id, args, signature, depth)) return std::move(*exception);
    if (auto lifetime = lifetime_external(id, args, signature)) return std::move(*lifetime);
    if (auto allocation = cpp_allocation_call(program_, id, signature, args, heap_, memory_.pointer_width()))
        return std::move(*allocation);
    if (host_ && (name == "putchar" || name == "puts" || name == "getchar"))
        return host_->dispatch(name, args, memory_);

    auto address = [&](std::size_t index) -> const Address* {
        return index < args.size() ? std::get_if<Address>(&args[index]) : nullptr;
    };
    auto integer = [&](std::size_t index) -> const Scalar* {
        const auto* value = index < args.size() ? std::get_if<Scalar>(&args[index]) : nullptr;
        return value && integer_kind(value->kind) ? value : nullptr;
    };
    auto return_integer = [&](std::uint64_t number) -> Ret {
        auto scalar = make_integer(signature.result.kind(), number);
        if (!scalar) return Ret::failure(scalar.error);
        return Ret::success(RuntimeValue{*scalar});
    };
    auto count_value = [&](std::size_t index, std::size_t& out) -> bool {
        const auto* value = integer(index);
        if (!value || value->bits > memory_.byte_limit()) return false;
        out = static_cast<std::size_t>(value->bits);
        return true;
    };

    const auto fixed_signature = [&](std::size_t count) {
        return signature.boundary.arity == ir_model::CAM_FIXED &&
            signature.parameter_count == count && args.size() == count &&
            valid_range(signature.first_parameter, count, program_.parameters.size());
    };
    const auto parameter_kind = [&](std::size_t index) {
        return program_.parameters[signature.first_parameter + index].type.kind();
    };
    if(MemoryStreamCalls::supports(name)) {
        const bool open=name=="cx_memory_stream_open",close=name=="cx_memory_stream_close",tell=name=="cx_memory_stream_tell";
        const bool seek=name=="cx_memory_stream_seek";
        const std::size_t count=close||tell?1:3;
        if(!fixed_signature(count)||signature.result.kind()!=(close?K::I32:K::I64))
            return Ret::failure(ErrorCode::type,"Invalid memory stream external signature");
        const K first=open?K::Ptr:K::I64;
        if(parameter_kind(0)!=first||(count==3&&
            (parameter_kind(1)!=(open||seek?K::I64:K::Ptr)||parameter_kind(2)!=(open||seek?K::I32:K::I64))))
            return Ret::failure(ErrorCode::type,"Memory stream ABI requires explicit 64-bit handles/counts and i32 mode/origin");
        return memory_streams_.call(name,args);
    }
    if(name=="cx_read_bytes") {
        const auto size_kind=memory_.pointer_width()==4?K::U32:K::I64;
        if(!host_||!fixed_signature(2)||parameter_kind(0)!=K::Ptr||parameter_kind(1)!=size_kind||signature.result.kind()!=size_kind||!address(0))
            return Ret::failure(ErrorCode::type,"cx_read_bytes requires a symbolic buffer and target-width size ABI");
        return host_->dispatch(name,args,memory_);
    }
    if(name=="wcstok") {
        if(!fixed_signature(3)||!signature.result.is_pointer()||parameter_kind(0)!=K::Ptr||parameter_kind(1)!=K::Ptr||parameter_kind(2)!=K::Ptr||
            !address(0)||!address(1)||!address(2))return Ret::failure(ErrorCode::type,"wcstok requires three symbolic pointers");
        auto token=wide_wcstok(memory_,*address(0),*address(1),*address(2),4);
        if(!token)return Ret::failure(token.error);
        return Ret::success(RuntimeValue{*token});
    }
    if (name == "isalpha" || name == "isalnum" || name == "isdigit" || name == "isxdigit" ||
        name == "isspace" || name == "isblank" || name == "isprint" || name == "isgraph" ||
        name == "ispunct" || name == "iscntrl" || name == "islower" || name == "isupper" ||
        name == "tolower" || name == "toupper")
        return ctype_call(name, signature, program_.parameters, args);
    if(name=="iswalpha"||name=="iswalnum"||name=="iswdigit"||name=="iswxdigit"||
       name=="iswspace"||name=="iswblank"||name=="iswprint"||name=="iswgraph"||
       name=="iswpunct"||name=="iswcntrl"||name=="iswlower"||name=="iswupper"||
       name=="towlower"||name=="towupper")
        return wide_ctype_call(name,signature,program_.parameters,args);

    if (name=="cx_write_bytes" || name=="cx_write_string") {
        const bool counted=name=="cx_write_bytes";
        if(!host_ || !fixed_signature(counted?2:1) || !address(0) || parameter_kind(0)!=K::Ptr ||
           (counted && !integer(1)) || !integer_kind(signature.result.kind()))
            return Ret::failure(ErrorCode::type,"invalid host byte output signature");
        auto result=host_->dispatch(name,args,memory_);
        if(!result)return result;
        const auto* value=std::get_if<Scalar>(&*result);
        if(!value)return Ret::failure(ErrorCode::type,"host byte output result missing");
        return return_integer(value->bits);
    }
    if(name=="wmemcmp" || name=="wmemchr" || name=="wmemcpy" || name=="wmemmove" || name=="wmemset"){
        if(!fixed_signature(3)||!address(0)||parameter_kind(0)!=K::Ptr)
            return Ret::failure(ErrorCode::type,"invalid wide-memory signature");
        std::size_t count=0;
        if(!count_value(2,count))return Ret::failure(ErrorCode::type,"invalid wide-memory count");
        constexpr unsigned bytes=4;
        if(name=="wmemchr"||name=="wmemset"){
            auto value=integer(1);
            if(!value||!signature.result.is_pointer())return Ret::failure(ErrorCode::type,"invalid wide-memory scalar");
            auto result=name=="wmemchr"?wide_memory_find(memory_,*address(0),static_cast<std::uint32_t>(value->bits),count,bytes):
                wide_memory_set(memory_,*address(0),static_cast<std::uint32_t>(value->bits),count,bytes);
            if(!result)return Ret::failure(result.error);return Ret::success(RuntimeValue{*result});
        }
        if(!address(1)||parameter_kind(1)!=K::Ptr)return Ret::failure(ErrorCode::type,"wide-memory requires two pointers");
        if(name=="wmemcmp"){
            auto result=wide_memory_compare(memory_,*address(0),*address(1),count,bytes);
            if(!result)return Ret::failure(result.error);return return_integer(static_cast<std::uint64_t>(*result));
        }
        if(!signature.result.is_pointer())return Ret::failure(ErrorCode::type,"wide-memory copy must return pointer");
        auto result=name=="wmemmove"?wide_memory_move(memory_,*address(0),*address(1),count,bytes):
            wide_memory_copy(memory_,*address(0),*address(1),count,bytes);
        if(!result)return Ret::failure(result.error);return Ret::success(RuntimeValue{*result});
    }
    if(name=="strcasecmp"||name=="strncasecmp"){
        const bool bounded=name=="strncasecmp";
        if(!fixed_signature(bounded?3:2)||!address(0)||!address(1)||parameter_kind(0)!=K::Ptr||parameter_kind(1)!=K::Ptr)
            return Ret::failure(ErrorCode::type,"invalid string case compare signature");
        std::size_t count=0;
        if(bounded&&!count_value(2,count))return Ret::failure(ErrorCode::type,"invalid case compare count");
        auto result=bounded?string_strncasecmp(memory_,*address(0),*address(1),count):
            string_strcasecmp(memory_,*address(0),*address(1));
        if(!result)return Ret::failure(result.error);return return_integer(static_cast<std::uint64_t>(*result));
    }
    if(name=="wcsnlen"||name=="wcsncmp"||name=="wcsncpy"){
        const bool length=name=="wcsnlen";
        std::size_t count=0;
        if(!fixed_signature(length?2:3)||!address(0)||parameter_kind(0)!=K::Ptr||
           !count_value(length?1:2,count))
            return Ret::failure(ErrorCode::type,"invalid bounded wide string signature");
        if(length){
            auto result=wide_bounded_length(memory_,*address(0),count,4);
            if(!result)return Ret::failure(result.error);return return_integer(*result);
        }
        if(!address(1)||parameter_kind(1)!=K::Ptr)return Ret::failure(ErrorCode::type,"expected a wide string pointer");
        if(name=="wcsncmp"){
            auto result=wide_bounded_compare(memory_,*address(0),*address(1),count,4);
            if(!result)return Ret::failure(result.error);return return_integer(static_cast<std::uint64_t>(*result));
        }
        if(!signature.result.is_pointer())return Ret::failure(ErrorCode::type,"invalid wcsncpy result");
        auto result=wide_bounded_copy(memory_,*address(0),*address(1),count,4);
        if(!result)return Ret::failure(result.error);return Ret::success(RuntimeValue{*result});
    }
    if(name=="wcsrchr"||name=="wcsstr"){
        if(!fixed_signature(2)||!address(0)||parameter_kind(0)!=K::Ptr||!signature.result.is_pointer())
            return Ret::failure(ErrorCode::type,"invalid wide string search signature");
        Result<Address> result;
        if(name=="wcsrchr"){
            const auto* character=integer(1);
            if(!character||character->bits>UINT32_MAX)return Ret::failure(ErrorCode::type,"invalid wcsrchr character");
            result=wide_wcsrchr(memory_,*address(0),static_cast<std::uint32_t>(character->bits),4);
        }else{
            if(!address(1)||parameter_kind(1)!=K::Ptr)return Ret::failure(ErrorCode::type,"invalid wcsstr needle");
            result=wide_wcsstr(memory_,*address(0),*address(1),4);
        }
        if(!result)return Ret::failure(result.error);return Ret::success(RuntimeValue{*result});
    }
    if(name=="wcstof"||name=="wcstod"){
        const auto kind=name=="wcstof"?K::F32:K::F64;
        if(!fixed_signature(2)||!address(0)||!address(1)||parameter_kind(0)!=K::Ptr||
           parameter_kind(1)!=K::Ptr||signature.result.kind()!=kind)
            return Ret::failure(ErrorCode::type,"invalid wide float parse signature");
        auto result=wide_parse_float(memory_,*address(0),4,kind==K::F32?32:64);
        if(!result)return Ret::failure(result.error);
        if(address(1)->allocation!=lowir::kNoId){
            auto stored=memory_.store_pointer(*address(1),result->end);
            if(!stored)return Ret::failure(stored.error);
        }
        return Ret::success(RuntimeValue{result->value});
    }
    if(name=="wcslen" || name=="wcscmp" || name=="wcschr" || name=="wcscpy") {
        // The current CXC target families use 32-bit wchar_t. The underlying
        // helper also supports explicit 16-bit code units.
        constexpr unsigned bytes=4;
        if(!fixed_signature(name=="wcslen"?1:2) || !address(0) || parameter_kind(0)!=K::Ptr)
            return Ret::failure(ErrorCode::type,"invalid wide string signature");
        if(name=="wcslen") {
            auto result=wide_length(memory_,*address(0),bytes);
            if(!result)return Ret::failure(result.error);
            return return_integer(*result);
        }
        if(name=="wcschr") {
            auto wanted=integer(1);
            if(!wanted || wanted->bits>UINT32_MAX || !signature.result.is_pointer())
                return Ret::failure(ErrorCode::type,"invalid wcschr argument");
            auto result=wide_find(memory_,*address(0),static_cast<std::uint32_t>(wanted->bits),bytes);
            if(!result)return Ret::failure(result.error);
            return Ret::success(RuntimeValue{*result});
        }
        if(!address(1) || parameter_kind(1)!=K::Ptr)
            return Ret::failure(ErrorCode::type,"wide string requires two pointers");
        if(name=="wcscmp") {
            auto result=wide_compare(memory_,*address(0),*address(1),bytes);
            if(!result)return Ret::failure(result.error);
            return return_integer(static_cast<std::uint64_t>(*result));
        }
        if(!signature.result.is_pointer())return Ret::failure(ErrorCode::type,"invalid wcscpy result");
        auto result=wide_copy(memory_,*address(0),*address(1),bytes);
        if(!result)return Ret::failure(result.error);
        return Ret::success(RuntimeValue{*result});
    }

    const bool span_string = name == "strspn" || name == "strcspn";
    const bool pointer_string = name == "strstr" || name == "strpbrk" ||
        name == "strcat" || name == "strncat";
    if (span_string || pointer_string) {
        const std::size_t count = name == "strncat" ? 3u : 2u;
        if (!fixed_signature(count) || !address(0) || !address(1) ||
            parameter_kind(0) != K::Ptr || parameter_kind(1) != K::Ptr)
            return Ret::failure(ErrorCode::type, "invalid string service signature");
        if (span_string) {
            if (!integer_kind(signature.result.kind()))
                return Ret::failure(ErrorCode::type, "string span requires an integer result");
            auto result = name == "strspn" ? string_strspn(memory_, *address(0), *address(1))
                                           : string_strcspn(memory_, *address(0), *address(1));
            if (!result) return Ret::failure(result.error);
            return return_integer(*result);
        }
        if (!signature.result.is_pointer())
            return Ret::failure(ErrorCode::type, "string service requires a pointer result");
        Result<Address> result;
        if (name == "strstr") result = string_strstr(memory_, *address(0), *address(1));
        else if (name == "strpbrk") result = string_strpbrk(memory_, *address(0), *address(1));
        else if (name == "strcat") result = string_strcat(memory_, *address(0), *address(1));
        else {
            std::size_t size = 0;
            if (!count_value(2, size) || !integer_kind(parameter_kind(2)))
                return Ret::failure(ErrorCode::type, "strncat requires a bounded integer count");
            result = string_strncat(memory_, *address(0), *address(1), size);
        }
        if (!result) return Ret::failure(result.error);
        return Ret::success(RuntimeValue{*result});
    }

    if (name == "wcstol" || name == "wcstoul" || name == "wcstoll" || name == "wcstoull") {
        const bool unsigned_result = name == "wcstoul" || name == "wcstoull";
        const bool long_long = name == "wcstoll" || name == "wcstoull";
        const auto layout = target_model::data_layout(program_.target);
        const unsigned width = long_long ? 64u : unsigned(layout.long_bytes) * 8u;
        const K expected = unsigned_result ? (width == 32 ? K::U32 : K::I64)
                                           : (width == 32 ? K::I32 : K::I64);
        if (!fixed_signature(3) || !address(0) || !address(1) || !integer(2) ||
            parameter_kind(0) != K::Ptr || parameter_kind(1) != K::Ptr ||
            parameter_kind(2) != K::I32 || integer(2)->kind != K::I32 ||
            signature.result.kind() != expected)
            return Ret::failure(ErrorCode::type, "invalid wide integer parsing signature");
        if (layout.byte_order != target_model::ByteOrder::Little)
            return Ret::failure(ErrorCode::unsupported, "wide number target byte order is unavailable");
        // All current CXC target families have 32-bit wchar_t. The helpers
        // separately expose explicit 16-bit code units for memory consumers.
        const int base = static_cast<int>(signed_value(*integer(2)));
        Result<NumberParseResult> result;
        if (name == "wcstol") result = wide_wcstol(memory_, *address(0), base, 4, width);
        else if (name == "wcstoul") result = wide_wcstoul(memory_, *address(0), base, 4, width);
        else if (name == "wcstoll") result = wide_wcstoll(memory_, *address(0), base, 4, width);
        else result = wide_wcstoull(memory_, *address(0), base, 4, width);
        if (!result) return Ret::failure(result.error);
        if (result->status == NumberParseStatus::invalid_base ||
            result->status == NumberParseStatus::invalid_width)
            return Ret::failure(ErrorCode::type, "invalid wide number base or destination width");
        if (address(1)->allocation != lowir::kNoId) {
            auto written = memory_.store_pointer(*address(1), result->end);
            if (!written) return Ret::failure(written.error);
        }
        return return_integer(result->bits);
    }

    const bool unsigned_number = name == "strtoul" || name == "strtoull" || name=="strtoumax";
    if (name == "atoi" || name == "strtol" || name == "strtoll" || name=="strtoimax" || unsigned_number) {
        const bool simple = name == "atoi";
        const auto result_kind = signature.result.kind();
        const bool signed_result = result_kind == K::I32 || result_kind == K::I64;
        const bool unsigned_result = result_kind == K::U32 || result_kind == K::I64;
        if (!fixed_signature(simple ? 1u : 3u) || !address(0) || parameter_kind(0) != K::Ptr ||
            (unsigned_number ? !unsigned_result : !signed_result) ||
            (simple && result_kind != K::I32))
            return Ret::failure(ErrorCode::type, "invalid integer parsing signature");
        const unsigned width = integer_mask(result_kind) == UINT32_MAX ? 32u : 64u;
        Result<NumberParseResult> result;
        if (simple) result = number_atoi(memory_, *address(0), width);
        else {
            const auto* base = integer(2);
            const auto* end = address(1);
            if (!end || !base || base->kind != K::I32 ||
                parameter_kind(1) != K::Ptr || parameter_kind(2) != K::I32)
                return Ret::failure(ErrorCode::type, "strto* requires end pointer and int base");
            auto base_value = static_cast<int>(signed_value(*base));
            if(name=="strtoumax")result=number_strtoumax(memory_,*address(0),base_value,width);
            else if(name=="strtoimax")result=number_strtoimax(memory_,*address(0),base_value,width);
            else result = unsigned_number ? parse_unsigned_integer(memory_, *address(0), base_value, width)
                                     : parse_signed_integer(memory_, *address(0), base_value, width);
            if (result && end->allocation != lowir::kNoId &&
                result->status != NumberParseStatus::invalid_base &&
                result->status != NumberParseStatus::invalid_width) {
                auto written = memory_.store_pointer(*end, result->end);
                if (!written) return Ret::failure(written.error);
            }
        }
        if (!result) return Ret::failure(result.error);
        if (result->status == NumberParseStatus::invalid_base ||
            result->status == NumberParseStatus::invalid_width)
            return Ret::failure(ErrorCode::type, "invalid base or destination width");
        if (simple && result->status == NumberParseStatus::out_of_range)
            return Ret::failure(ErrorCode::overflow, "atoi result outside int range");
        return return_integer(result->bits);
    }

    if (name == "printf" || name == "snprintf") {
        const bool buffered = name == "snprintf";
        const std::size_t format_index = buffered ? 2u : 0u;
        const std::size_t named = format_index + 1;
        if (signature.boundary.arity != ir_model::CAM_VARIADIC || signature.parameter_count != named ||
            !valid_range(signature.first_parameter, named, program_.parameters.size()) ||
            args.size() < named || signature.result.kind() != K::I32 ||
            parameter_kind(format_index) != K::Ptr || !address(format_index))
            return Ret::failure(ErrorCode::type, "invalid formatted I/O signature");
        if (!buffered) {
            if (!host_) return Ret::failure(ErrorCode::external_call, "host output is unavailable");
            return host_->dispatch(name, args, memory_);
        }
        std::size_t capacity = 0;
        if (parameter_kind(0) != K::Ptr || !address(0) || !count_value(1, capacity) ||
            !integer_kind(parameter_kind(1)))
            return Ret::failure(ErrorCode::type, "snprintf requires a bounded destination");
        const std::vector<RuntimeValue> values(args.begin() + named, args.end());
        auto text = format_call(memory_, *address(format_index), values, memory_.byte_limit());
        if (!text) return Ret::failure(text.error);
        if (text->size() > INT32_MAX)
            return Ret::failure(ErrorCode::overflow, "formatted output length exceeds int");
        if (capacity != 0) {
            const auto written_size = std::min(text->size(), capacity - 1);
            std::vector<std::uint8_t> output(text->begin(), text->begin() + written_size);
            output.push_back(0);
            auto stored = memory_.write_bytes(*address(0), output);
            if (!stored) return Ret::failure(stored.error);
        }
        return return_integer(text->size());
    }

    if(name=="strtof" || name=="strtod" || name=="strtold" || name=="atof") {
        const bool simple=name=="atof";
        const auto result_kind=signature.result.kind();
        if(!fixed_signature(simple?1u:2u) || !address(0) || parameter_kind(0)!=K::Ptr ||
           (name=="strtof"?result_kind!=K::F32:result_kind!=K::F64))
            return Ret::failure(ErrorCode::type,"Invalid target floating parsing signature");
        const auto* end=simple?nullptr:address(1);
        if(!simple && (!end || parameter_kind(1)!=K::Ptr))
            return Ret::failure(ErrorCode::type,"Floating parser requires an end pointer");
        auto parsed=parse_float(memory_,*address(0),result_kind==K::F32?32u:64u);
        if(!parsed)return Ret::failure(parsed.error);
        if(parsed->status==FloatParseStatus::invalid_width)
            return Ret::failure(ErrorCode::type,"Unsupported floating parse width");
        if(end && end->allocation!=lowir::kNoId) {
            auto stored=memory_.store_pointer(*end,parsed->end);
            if(!stored)return Ret::failure(stored.error);
        }
        return Ret::success(RuntimeValue{parsed->value});
    }
    if(name=="memchr" || name=="memrchr" || name=="memmem" || name=="memccpy") {
        const bool two_buffers=name=="memmem" || name=="memccpy";
        if(!fixed_signature(two_buffers?4u:3u) || !signature.result.is_pointer() ||
           !address(0) || parameter_kind(0)!=K::Ptr)
            return Ret::failure(ErrorCode::type,"Invalid memory search signature");
        Result<Address> result;
        std::size_t count=0;
        if(name=="memmem") {
            if(!address(2) || parameter_kind(2)!=K::Ptr || !count_value(1,count))
                return Ret::failure(ErrorCode::type,"memmem requires two byte ranges");
            std::size_t needle_count=0;
            if(!count_value(3,needle_count))return Ret::failure(ErrorCode::type,"Invalid memmem needle count");
            result=memory_memmem(memory_,*address(0),count,*address(2),needle_count);
        } else if(name=="memccpy") {
            const auto* byte=integer(2);
            if(!address(1) || parameter_kind(1)!=K::Ptr || !byte || !count_value(3,count))
                return Ret::failure(ErrorCode::type,"Invalid memccpy arguments");
            result=memory_memccpy(memory_,*address(0),*address(1),static_cast<std::uint8_t>(byte->bits),count);
        } else {
            const auto* byte=integer(1);
            if(!byte || !count_value(2,count))
                return Ret::failure(ErrorCode::type,"Invalid memory character search");
            const auto key=static_cast<std::uint8_t>(byte->bits);
            result=name=="memchr"?memory_memchr(memory_,*address(0),key,count):
                                  memory_memrchr(memory_,*address(0),key,count);
        }
        if(!result)return Ret::failure(result.error);
        return Ret::success(RuntimeValue{*result});
    }
    if(name=="strtok_r" || name=="strsep") {
        const bool save=name=="strtok_r";
        if(!fixed_signature(save?3u:2u) || !signature.result.is_pointer() ||
           !address(0) || !address(1) || parameter_kind(0)!=K::Ptr || parameter_kind(1)!=K::Ptr ||
           (save && (!address(2) || parameter_kind(2)!=K::Ptr)))
            return Ret::failure(ErrorCode::type,"Invalid symbolic tokenizer signature");
        auto result=save?string_strtok_r(memory_,*address(0),*address(1),*address(2)):
                         string_strsep(memory_,*address(0),*address(1));
        if(!result)return Ret::failure(result.error);
        return Ret::success(RuntimeValue{*result});
    }
    if(name=="strdup" || name=="strndup") {
        const bool bounded=name=="strndup";
        if(!fixed_signature(bounded?2u:1u) || !signature.result.is_pointer() ||
           !address(0) || parameter_kind(0)!=K::Ptr)
            return Ret::failure(ErrorCode::type,"Invalid string allocation signature");
        std::size_t count=0;
        if(bounded && !count_value(1,count))
            return Ret::failure(ErrorCode::type,"strndup requires bounded count");
        auto result=bounded?string_strndup(memory_,heap_,*address(0),count):
                            string_strdup(memory_,heap_,*address(0));
        if(!result)return Ret::failure(result.error);
        return Ret::success(RuntimeValue{*result});
    }
    if(name=="strcoll" || name=="strxfrm") {
        const bool transform=name=="strxfrm";
        if(!fixed_signature(transform?3u:2u) || !integer_kind(signature.result.kind()) ||
           !address(0) || !address(1) || parameter_kind(0)!=K::Ptr || parameter_kind(1)!=K::Ptr)
            return Ret::failure(ErrorCode::type,"Invalid C locale string service");
        if(transform) {
            std::size_t count=0;
            if(!count_value(2,count))return Ret::failure(ErrorCode::type,"Invalid strxfrm count");
            auto result=string_strxfrm(memory_,*address(0),*address(1),count);
            if(!result)return Ret::failure(result.error);
            return return_integer(*result);
        }
        auto result=string_strcoll(memory_,*address(0),*address(1));
        if(!result)return Ret::failure(result.error);
        return return_integer(static_cast<std::uint64_t>(static_cast<std::int64_t>(*result)));
    }
    if(name=="abs" || name=="labs" || name=="llabs") {
        const auto kind=signature.result.kind();
        const auto* value=integer(0);
        if(!fixed_signature(1) || !value || value->kind!=kind || parameter_kind(0)!=kind ||
           (kind!=K::I32 && kind!=K::I64) || (name=="abs" && kind!=K::I32))
            return Ret::failure(ErrorCode::type,"Invalid integer abs signature");
        const unsigned width=kind==K::I32?32u:64u;
        auto result=integer_c_abs(*value,width);
        if(!result)return Ret::failure(result.error);
        return Ret::success(RuntimeValue{*result});
    }
    if(name=="sscanf") {
        if(signature.boundary.arity!=ir_model::CAM_VARIADIC || signature.parameter_count!=2 ||
           signature.result.kind()!=K::I32 || args.size()<2 ||
           !valid_range(signature.first_parameter,2,program_.parameters.size()) ||
           !address(0) || !address(1) || parameter_kind(0)!=K::Ptr || parameter_kind(1)!=K::Ptr)
            return Ret::failure(ErrorCode::type,"Invalid sscanf signature");
        const std::vector<RuntimeValue> destinations(args.begin()+2,args.end());
        auto result=scan_format_call(memory_,*address(0),*address(1),destinations);
        if(!result)return Ret::failure(result.error);
        if(*result>INT32_MAX)return Ret::failure(ErrorCode::overflow,"sscanf result exceeds int");
        return return_integer(*result);
    }
    if(name=="cx_read_line") {
        if(!host_ || !fixed_signature(2) || !signature.result.is_pointer() ||
           !address(0) || parameter_kind(0)!=K::Ptr || !integer_kind(parameter_kind(1)))
            return Ret::failure(ErrorCode::type,"cx_read_line requires symbolic buffer and size");
        return host_->dispatch(name,args,memory_);
    }

    const bool allocate_heap=name=="malloc" || name=="calloc";
    if(allocate_heap || name=="free" || name=="realloc") {
        const auto size_parameter=[&](std::size_t index) {
            const auto* value=integer(index);
            if(!value || signature.first_parameter+index>=program_.parameters.size()) return false;
            const auto expected=memory_.pointer_width()==4?std::uint64_t{UINT32_MAX}:UINT64_MAX;
            return integer_mask(value->kind)==expected &&
                integer_mask(program_.parameters[signature.first_parameter+index].type.kind())==expected;
        };
        if(signature.boundary.arity!=ir_model::CAM_FIXED || signature.parameter_count!=args.size() ||
           !valid_range(signature.first_parameter,signature.parameter_count,program_.parameters.size()))
            return Ret::failure(ErrorCode::type,"invalid C heap service signature");
        if(name=="free") {
            const auto* value=address(0);
            if(args.size()!=1 || !value || !signature.result.is_void() ||
               program_.parameters[signature.first_parameter].type!=program_.pointer_type())
                return Ret::failure(ErrorCode::type,"free requires a target pointer");
            auto released=heap_.release(*value);
            if(!released) return Ret::failure(released.error);
            return Ret::success(RuntimeValue{Scalar{}});
        }
        if(name=="realloc") {
            const auto* value=address(0);
            if(args.size()!=2 || !value || signature.result!=program_.pointer_type() ||
               program_.parameters[signature.first_parameter].type!=program_.pointer_type() || !size_parameter(1))
                return Ret::failure(ErrorCode::type,"realloc requires a target pointer and size_t");
            auto result=heap_.reallocate(*value,integer(1)->bits);
            if(!result) return Ret::failure(result.error);
            return Ret::success(RuntimeValue{*result});
        }
        if(signature.result!=program_.pointer_type() ||
            args.size()!=(name=="calloc"?2u:1u) || !size_parameter(0) ||
            (name=="calloc" && !size_parameter(1)))
            return Ret::failure(ErrorCode::type,"allocator requires target size_t and pointer signature");
        auto result=name=="calloc"?heap_.calloc(integer(0)->bits,integer(1)->bits):heap_.allocate(integer(0)->bits);
        if(!result) return Ret::failure(result.error);
        return Ret::success(RuntimeValue{*result});
    }

    struct HyperbolicEntry { std::string_view name, single; HyperbolicMathFunction kind; };
    constexpr HyperbolicEntry hyperbolic_entries[] = {
        {"sinh", "sinhf", HyperbolicMathFunction::Sinh},
        {"cosh", "coshf", HyperbolicMathFunction::Cosh},
        {"tanh", "tanhf", HyperbolicMathFunction::Tanh},
        {"asinh", "asinhf", HyperbolicMathFunction::Asinh},
        {"acosh", "acoshf", HyperbolicMathFunction::Acosh},
        {"atanh", "atanhf", HyperbolicMathFunction::Atanh}
    };
    for (const auto& entry : hyperbolic_entries) if (name == entry.name || name == entry.single) {
        if (!fixed_signature(1)) return Ret::failure(ErrorCode::type, "invalid hyperbolic math signature");
        return math_hyperbolic_call(entry.kind, name, signature, program_.parameters, args);
    }
    constexpr std::string_view logarithmic_names[] = {
        "exp", "expf", "exp2", "exp2f", "expm1", "expm1f", "log", "logf",
        "log2", "log2f", "log10", "log10f", "log1p", "log1pf", "cbrt", "cbrtf"
    };
    for (auto math_name : logarithmic_names) if (name == math_name) {
        if (!fixed_signature(1)) return Ret::failure(ErrorCode::type, "invalid logarithmic math signature");
        return math_log_call(name, signature, program_.parameters, args);
    }

    struct SpecialMathEntry { std::string_view name,single; SpecialMathFunction kind; };
    constexpr SpecialMathEntry special[]={{"erf","erff",SpecialMathFunction::Erf},
        {"erfc","erfcf",SpecialMathFunction::Erfc},{"tgamma","tgammaf",SpecialMathFunction::Tgamma},
        {"lgamma","lgammaf",SpecialMathFunction::Lgamma}};
    for(const auto& entry:special)if(name==entry.name||name==entry.single){
        if(!fixed_signature(1))return Ret::failure(ErrorCode::type,"invalid special math signature");
        return math_special_call(entry.kind,name,signature,program_.parameters,args);
    }
    if(name=="fdim"||name=="fdimf"||name=="fmin"||name=="fminf"||name=="fmax"||name=="fmaxf"||name=="signbit") {
        if(!fixed_signature(name=="signbit"?1:2))return Ret::failure(ErrorCode::type,"invalid floating classification signature");
        return math_classification_call(name,signature,program_.parameters,args);
    }
    if(name=="nextafter"||name=="nextafterf"){
        if(!fixed_signature(2))return Ret::failure(ErrorCode::type,"invalid neighboring math signature");
        return math_neighbor_call(NeighborMathFunction::Nextafter,
                                  name,signature,program_.parameters,args);
    }
    using BinaryMath = BinaryMathFunction;
    struct MathEntry { std::string_view base, single; BinaryMath kind; };
    constexpr MathEntry math_entries[] = {
        {"atan2", "atan2f", BinaryMath::Atan2}, {"hypot", "hypotf", BinaryMath::Hypot},
        {"fmod", "fmodf", BinaryMath::Fmod}, {"remainder", "remainderf", BinaryMath::Remainder},
        {"copysign", "copysignf", BinaryMath::Copysign}
    };
    for (const auto& entry : math_entries) if (name == entry.base || name == entry.single) {
        if (!fixed_signature(2)) return Ret::failure(ErrorCode::type, "invalid binary math signature");
        return math_binary_call(entry.kind, name, signature, program_.parameters, args);
    }

    if(name=="ceil"||name=="ceilf"||name=="floor"||name=="floorf"||name=="trunc"||name=="truncf"||
       name=="round"||name=="roundf"||name=="nearbyint"||name=="nearbyintf"){
        if(!fixed_signature(1))return Ret::failure(ErrorCode::type,"invalid rounding signature");
        return math_round_call(name,signature,program_.parameters,args);
    }
    struct TrigEntry {std::string_view name,single;TrigMathFunction kind;};
    for(const auto& entry: {TrigEntry{"tan","tanf",TrigMathFunction::Tan},
        TrigEntry{"asin","asinf",TrigMathFunction::Asin},TrigEntry{"acos","acosf",TrigMathFunction::Acos},
        TrigEntry{"atan","atanf",TrigMathFunction::Atan},TrigEntry{"atan2","atan2f",TrigMathFunction::Atan2},
        TrigEntry{"hypot","hypotf",TrigMathFunction::Hypot}})
        if(name==entry.name||name==entry.single)
            return math_trig_call(entry.kind,name,signature,program_.parameters,args);

    auto scalar_arg = [&](std::size_t index) -> const Scalar* {
        return index < args.size() ? std::get_if<Scalar>(&args[index]) : nullptr;
    };
    const auto scalar_result = [&](Result<Scalar> result) -> Ret {
        if (!result) return Ret::failure(result.error);
        if (result->kind != signature.result.kind())
            return Ret::failure(ErrorCode::type, "external scalar result differs from signature");
        return Ret::success(RuntimeValue{*result});
    };
    using Classifier = Result<Scalar>(*)(Scalar, K);
    struct ClassifierEntry { std::string_view name; Classifier call; };
    constexpr ClassifierEntry classifiers[] = {
        {"isfinite", float_isfinite}, {"isnan", float_isnan},
        {"isinf", float_isinf}, {"isnormal", float_isnormal}, {"fpclassify", float_fpclassify}
    };
    for (const auto& classifier : classifiers) if (name == classifier.name) {
        if (!fixed_signature(1) || !scalar_arg(0) ||
            scalar_arg(0)->kind != parameter_kind(0) || !integer_kind(signature.result.kind()))
            return Ret::failure(ErrorCode::type, "invalid float classification signature");
        return scalar_result(classifier.call(*scalar_arg(0), signature.result.kind()));
    }

    const bool scale_math = name == "ldexp" || name == "ldexpf" || name == "scalbn" || name == "scalbnf";
    const bool split_math = name == "frexp" || name == "frexpf" || name == "modf" || name == "modff";
    const bool exponent_math = name == "ilogb" || name == "ilogbf";
    if (scale_math || split_math || exponent_math) {
        if (!fixed_signature(exponent_math ? 1 : 2) || !scalar_arg(0) ||
            scalar_arg(0)->kind != parameter_kind(0) ||
            (scale_math && (!scalar_arg(1) || parameter_kind(1) != K::I32 || scalar_arg(1)->kind != K::I32)) ||
            (split_math && (!address(1) || parameter_kind(1) != K::Ptr)))
            return Ret::failure(ErrorCode::type, "invalid exponent math signature");
        std::vector<Scalar> scalars{*scalar_arg(0)};
        if (scale_math) scalars.push_back(*scalar_arg(1));
        const bool single = name == "ldexpf" || name == "scalbnf" || name == "frexpf" || name == "modff" || name == "ilogbf";
        if (scalar_arg(0)->kind != (single ? K::F32 : K::F64) ||
            signature.result.kind() != (exponent_math ? K::I32 : scalar_arg(0)->kind))
            return Ret::failure(ErrorCode::type, "incorrect exponent math types");
        return scalar_result(math_exponent_call(name, scalars, split_math ? &memory_ : nullptr,
                                                 split_math ? address(1) : nullptr));
    }

    if (name == "cx_utf8_decode" || name == "cx_utf8_encode" || name == "cx_utf8_nul_offset") {
        const bool encode = name == "cx_utf8_encode";
        const auto count_index = encode ? 2u : 1u;
        std::size_t count = 0;
        if (!fixed_signature(count_index+1) || !address(0) || parameter_kind(0) != K::Ptr ||
            !integer_kind(parameter_kind(count_index)) || !count_value(count_index, count) ||
            !integer_kind(signature.result.kind()))
            return Ret::failure(ErrorCode::type, "invalid UTF-8 service signature");
        if (encode) {
            auto cp = integer(1);
            if (!cp || !integer_kind(parameter_kind(1)) || cp->bits > UINT32_MAX)
                return Ret::failure(ErrorCode::type, "invalid Unicode scalar argument");
            auto result = utf8_encode(memory_, *address(0), static_cast<std::uint32_t>(cp->bits), count);
            if (!result) return Ret::failure(result.error);
            return return_integer(*result);
        }
        if (name == "cx_utf8_nul_offset") {
            auto result = utf8_find_nul(memory_, *address(0), count);
            if (!result) return Ret::failure(result.error);
            return return_integer(result->found ? result->bytes : UINT64_MAX);
        }
        auto result = utf8_decode(memory_, *address(0), count);
        if (!result) return Ret::failure(result.error);
        if (result->status == Utf8Status::invalid) return return_integer(UINT64_MAX);
        if (result->status == Utf8Status::incomplete) return return_integer(UINT64_MAX - 1);
        return return_integer(result->scalar);
    }
    const bool sort = name == "cx_sort_i32" || name == "cx_sort_u32" ||
                      name == "cx_sort_i64" || name == "cx_sort_u64";
    const bool search = name == "cx_bsearch_i32" || name == "cx_bsearch_u32" ||
                        name == "cx_bsearch_i64" || name == "cx_bsearch_u64";
    if (sort || search) {
        std::size_t count = 0;
        if (!fixed_signature(sort ? 2 : 3) || !address(0) || parameter_kind(0) != K::Ptr ||
            !integer_kind(parameter_kind(1)) || !count_value(1, count) ||
            !integer_kind(signature.result.kind()))
            return Ret::failure(ErrorCode::type, "invalid integer array service signature");
        const K kind = name.ends_with("i32") ? K::I32 : name.ends_with("u32") ? K::U32 :
                       K::I64;
        if (sort) {
            auto result = integer_sort(memory_, *address(0), count, kind, name.ends_with("u64"));
            if (!result) return Ret::failure(result.error);
            return return_integer(*result);
        }
        auto key = integer(2);
        if (!key || key->kind != kind || parameter_kind(2) != kind)
            return Ret::failure(ErrorCode::type, "incorrect array search key type");
        auto result = integer_binary_search(memory_, *address(0), count, *key, name.ends_with("u64"));
        if (!result) return Ret::failure(result.error);
        return return_integer(static_cast<std::uint64_t>(*result));
    }


    const auto math = program_.math_function(id);
    if (math != lowir::MathFunction::None) {
        if (!valid_range(signature.first_parameter, signature.parameter_count, program_.parameters.size()))
            return Ret::failure(ErrorCode::malformed, "invalid math signature parameters");
        return math_call(math, name, signature, program_.parameters, args);
    }

    const bool copy = program_.memcpy_function(id) || program_.memmove_function(id);
    const bool fill = program_.memset_function(id);
    const bool compare_memory = program_.memcmp_function(id);
    if (copy || fill || compare_memory) {
        const auto* first = address(0);
        const auto* count = integer(2);
        if (!first || !count || args.size() != 3)
            return Ret::failure(ErrorCode::type, "invalid memory intrinsic arguments");
        if (count->bits > memory_.byte_limit())
            return Ret::failure(ErrorCode::limit, "memory intrinsic byte budget exceeded");
        const auto bytes = static_cast<std::size_t>(count->bits);
        if (compare_memory) {
            const auto* second = address(1);
            if (!second) return Ret::failure(ErrorCode::type, "memcmp requires two object addresses");
            auto compared = memory_compare(memory_, *first, *second, bytes);
            if (!compared) return Ret::failure(compared.error);
            return return_integer(static_cast<std::uint64_t>(*compared));
        }
        Result<bool> changed;
        if (fill) {
            const auto* byte = integer(1);
            if (!byte) return Ret::failure(ErrorCode::type, "memset requires an integer byte");
            changed = memory_fill(memory_, *first, static_cast<std::uint8_t>(byte->bits), bytes);
        } else {
            const auto* second = address(1);
            if (!second) return Ret::failure(ErrorCode::type, "memory copy requires two object addresses");
            changed = memory_copy(memory_, *first, *second, bytes);
        }
        if (!changed) return Ret::failure(changed.error);
        if (signature.result.is_void()) return Ret::success(RuntimeValue{Scalar{}});
        if (signature.result.is_pointer()) return Ret::success(RuntimeValue{*first});
        return Ret::failure(ErrorCode::type, "unsupported memory intrinsic return type");
    }
    if (program_.strlen_function(id)) {
        const auto* source = address(0);
        if (!source || args.size() != 1)
            return Ret::failure(ErrorCode::type, "strlen requires an object address");
        auto length = memory_strlen(memory_, *source, memory_.byte_limit());
        if (!length) return Ret::failure(length.error);
        return return_integer(*length);
    }

    const bool string_compare = name == "strcmp" || name == "strncmp";
    const bool string_search = name == "strchr" || name == "strrchr";
    const bool string_copy = name == "strcpy" || name == "strncpy";
    if (string_compare || string_search || string_copy) {
        if (string_compare) {
            const auto* left = address(0);
            const auto* right = address(1);
            if (!left || !right || args.size() != (name == "strncmp" ? 3u : 2u))
                return Ret::failure(ErrorCode::type, "invalid string comparison arguments");
            Result<int> compared;
            if (name == "strncmp") {
                std::size_t count = 0;
                if (!count_value(2, count)) return Ret::failure(ErrorCode::type, "strncmp requires an integer count");
                compared = string_strncmp(memory_, *left, *right, count);
            } else compared = string_strcmp(memory_, *left, *right);
            if (!compared) return Ret::failure(compared.error);
            return return_integer(static_cast<std::uint64_t>(static_cast<std::int64_t>(*compared)));
        }
        if (string_search) {
            const auto* source = address(0);
            const auto* byte = integer(1);
            if (!source || !byte || args.size() != 2 || !signature.result.is_pointer())
                return Ret::failure(ErrorCode::type, "invalid string search arguments");
            auto found = name == "strchr"
                ? string_strchr(memory_, *source, static_cast<std::uint8_t>(byte->bits))
                : string_strrchr(memory_, *source, static_cast<std::uint8_t>(byte->bits));
            if (!found) return Ret::failure(found.error);
            return Ret::success(RuntimeValue{*found});
        }
        const auto* destination = address(0);
        const auto* source = address(1);
        if (!destination || !source || args.size() != (name == "strncpy" ? 3u : 2u) ||
            !signature.result.is_pointer())
            return Ret::failure(ErrorCode::type, "invalid string copy arguments");
        Result<Address> copied;
        if (name == "strncpy") {
            std::size_t count = 0;
            if (!count_value(2, count)) return Ret::failure(ErrorCode::type, "strncpy requires an integer count");
            copied = string_strncpy(memory_, *destination, *source, count);
        } else copied = string_strcpy(memory_, *destination, *source);
        if (!copied) return Ret::failure(copied.error);
        return Ret::success(RuntimeValue{*copied});
    }
    return Ret::failure(ErrorCode::external_call, "external function is unavailable: " + std::string(name));
}

Ret Engine::call(lowir::SymbolId symbol, const std::vector<RuntimeValue>& args, std::size_t depth) {
    auto failure = [&](ErrorCode code, std::string message) {
        return Ret::failure(annotate(Error{code, std::move(message)}, symbol));
    };
    if (depth >= limits_.max_call_depth) return failure(ErrorCode::limit, "call depth budget exceeded");
    if (symbol >= program_.symbols.size()) return failure(ErrorCode::missing_symbol, "invalid function symbol");
    const auto& declaration = program_.symbols[symbol];
    if (declaration.kind != lowir::SymbolKind::FunctionDefinition && declaration.kind != lowir::SymbolKind::FunctionDeclaration)
        return failure(ErrorCode::external_call, "symbol is not a LowIR function");
    if (declaration.detail >= program_.functions.size())
        return failure(ErrorCode::malformed, "invalid function reference");
    const auto& function = program_.functions[declaration.detail];
    if (function.signature >= program_.signatures.size())
        return failure(ErrorCode::malformed, "missing function signature");
    const auto& signature = program_.signatures[function.signature];
    const bool variadic_external = declaration.kind == lowir::SymbolKind::FunctionDeclaration &&
        signature.boundary.arity == ir_model::CAM_VARIADIC;
    if (variadic_external ? args.size() < signature.parameter_count : args.size() != signature.parameter_count)
        return failure(ErrorCode::type, "function argument count mismatch");
    if (declaration.kind == lowir::SymbolKind::FunctionDeclaration) {
        // The normal frontend may share the complete/base destructor entry.
        // Follow its typed proof or object alias, without inventing host code.
        for (const auto& entry : program_.equivalent_entries)
            if (entry.symbol == symbol && entry.target != symbol) return call(entry.target, args, depth + 1);
        const auto object = declaration.metadata.object ? declaration.metadata.object : declaration.name;
        for (const auto& alias : program_.aliases)
            if (alias.object == object && alias.target != symbol) return call(alias.target, args, depth + 1);
        return external(symbol, args, signature, depth);
    }
    if (!function.body) return failure(ErrorCode::malformed, "missing function body");
    const auto& body = *function.body;
    if (body.layout.empty()) return failure(ErrorCode::malformed, "function has no entry block");
    Frame frame(body, memory_, globals_);
    auto initialized = frame.initialize(args);
    if (!initialized) return Ret::failure(annotate(initialized.error, symbol));

    lowir::BlockId block = body.layout.front(), predecessor = lowir::kNoId;
    auto at_error = [&](Error error, lowir::InstId index) {
        return Ret::failure(annotate(std::move(error), symbol, &body, index, &program_));
    };
    auto fail_at = [&](ErrorCode code, std::string message, lowir::InstId index) {
        return at_error(Error{code, std::move(message)}, index);
    };
    auto unwind = [&](Error error, lowir::InstId index) -> Result<lowir::BlockId> {
        if (error.code != ErrorCode::thrown) return Result<lowir::BlockId>::failure(std::move(error));
        auto object = exceptions_.pending();
        if (!object) return Result<lowir::BlockId>::failure(
            annotate({ErrorCode::malformed, "exception propagation has no owned payload"}, symbol, &body, index, &program_));
        object->origin = annotate(std::move(error), symbol, &body, index, &program_);
        auto landing = frame.exception_regions.dispatch();
        if (!landing) {
            if (signature.boundary.unwind == ir_model::CUM_NO) {
                auto terminated = object->origin;
                terminated.code = ErrorCode::terminated;
                terminated.message = "C++ exception escaped an interpreted noexcept function";
                return Result<lowir::BlockId>::failure(std::move(terminated));
            }
            return Result<lowir::BlockId>::failure(object->origin);
        }
        frame.exception = std::move(object);
        frame.exception->catch_object = frame.exception->object;
        frame.exception_selector = 0;
        return Result<lowir::BlockId>::success(*landing);
    };
    auto tick = [&](lowir::InstId index) -> std::optional<Error> {
        if (cancelled_ && cancelled_()) return annotate({ErrorCode::cancelled, "interpretation cancelled"}, symbol, &body, index, &program_);
        if (steps_ >= limits_.max_steps) return annotate({ErrorCode::limit, "instruction budget exceeded"}, symbol, &body, index, &program_);
        ++steps_;
        return std::nullopt;
    };

    while (block < body.blocks.size()) {
        auto current = body.blocks[block].first;
        std::vector<std::pair<lowir::TempId, RuntimeValue>> phis;
        while (current < body.instructions.size() && body.instructions[current].op == Op::Phi) {
            if (auto error = tick(current)) return Ret::failure(*error);
            const auto& i = body.instructions[current];
            if (i.extra_count % 2 || !valid_range(i.extra_first, i.extra_count, body.operands.size()))
                return fail_at(ErrorCode::malformed, "invalid phi operands", current);
            bool found = false;
            for (std::size_t offset = 0; offset < i.extra_count; offset += 2) {
                const auto incoming = body.operands[i.extra_first + offset];
                if (incoming.kind != VK::Block) return fail_at(ErrorCode::malformed, "invalid phi predecessor", current);
                if (incoming.index != predecessor) continue;
                if (found) return fail_at(ErrorCode::malformed, "duplicate phi predecessor", current);
                auto result = frame.operand(body.operands[i.extra_first + offset + 1], i.type.kind());
                if (!result) return at_error(result.error, current);
                phis.emplace_back(i.result, std::move(*result));
                found = true;
            }
            if (!found) return fail_at(ErrorCode::malformed, "phi has no value for incoming block", current);
            current = i.next;
        }
        for (auto& phi : phis) {
            auto assigned = frame.define(phi.first, std::move(phi.second));
            if (!assigned) return at_error(assigned.error, body.blocks[block].first);
        }

        lowir::BlockId successor = lowir::kNoId;
        bool terminated = false;
        while (current < body.instructions.size()) {
            if (auto error = tick(current)) return Ret::failure(*error);
            const auto& i = body.instructions[current];
            if (i.op == Op::Return) {
                RuntimeValue returned = Scalar{};
                if (!i.type.is_void()) {
                    auto result = frame.operand(i.ops[0], i.type.kind());
                    if (!result) return at_error(result.error, current);
                    returned = std::move(*result);
                }
                if (i.type != signature.result)
                    return fail_at(ErrorCode::type, "returned type differs from function signature", current);
                return Ret::success(std::move(returned));
            }
            if (i.op == Op::Jump || i.op == Op::Branch || i.op == Op::Switch) {
                auto target = i.ops[0];
                if (i.op == Op::Branch) {
                    auto condition = scalar_operand(frame, i.ops[0], K::Void);
                    if (!condition) return at_error(condition.error, current);
                    target = truth(*condition) ? i.ops[1] : i.ops[2];
                } else if (i.op == Op::Switch) {
                    auto control = scalar_operand(frame, i.ops[0], K::Void);
                    if (!control) return at_error(control.error, current);
                    if (i.extra_count % 2 || !valid_range(i.extra_first, i.extra_count, body.operands.size()))
                        return fail_at(ErrorCode::malformed, "invalid switch operands", current);
                    target = i.ops[1];
                    for (std::size_t o = 0; o < i.extra_count; o += 2) {
                        auto candidate = scalar_operand(frame, body.operands[i.extra_first + o], control->kind);
                        if (!candidate) return at_error(candidate.error, current);
                        auto equal = compare(lowir::ComparePredicate::Eq, *control, *candidate);
                        if (!equal) return at_error(equal.error, current);
                        if (truth(*equal)) { target = body.operands[i.extra_first + o + 1]; break; }
                    }
                }
                if (target.kind != VK::Block || target.index >= body.blocks.size())
                    return fail_at(ErrorCode::malformed, "invalid control flow target", current);
                successor = target.index;
                terminated = true;
                break;
            }
            if (i.op == Op::EhTry || i.op == Op::EhCleanup) {
                if (i.ops[0].kind == VK::Block) {
                    if (i.ops[0].index >= body.blocks.size())
                        return fail_at(ErrorCode::malformed, "exception landing is outside function", current);
                    frame.exception_regions.push(i.ops[0].index, i.op == Op::EhCleanup);
                } else if (i.op == Op::EhCleanup && i.ops[0].kind == VK::None) {
                    frame.exception_regions.cleanup_clause();
                } else return fail_at(ErrorCode::malformed, "exception region requires a landing block", current);
            } else if (i.op == Op::EhEnd) {
                auto ended = frame.exception_regions.end();
                if (!ended) return at_error(ended.error, current);
            } else if (i.op == Op::EhCatch || i.op == Op::EhCatchAll) {
                if (!frame.exception || frame.exception->released)
                    return fail_at(ErrorCode::malformed, "catch clause has no live landing exception", current);
                if (!(i.flags & lowir::IF_SELECTOR))
                    return fail_at(ErrorCode::unsupported, "interpreted catch clauses require frontend explicit selectors", current);
                if (i.immediate <= 0 || i.immediate > machine::exception::kMaxSelector)
                    return fail_at(ErrorCode::malformed, "catch selector is outside supported range", current);
                if (!frame.exception_selector) {
                    bool matches = i.op == Op::EhCatchAll;
                    if (!matches) {
                        if (i.ops[0].kind != VK::Symbol)
                            return fail_at(ErrorCode::malformed, "catch type is not a symbol", current);
                        auto match = match_exception_type(program_, frame.exception->type, i.ops[0].index);
                        if (!match) return at_error(match.error, current);
                        matches = match->matched;
                        if (matches) {
                            auto adjusted = memory_.advance(frame.exception->object, match->adjustment);
                            if (!adjusted) return at_error(adjusted.error, current);
                            frame.exception->catch_object = *adjusted;
                        }
                    }
                    if (matches) frame.exception_selector = static_cast<std::uint64_t>(i.immediate);
                }
            } else if (i.op == Op::Exception) {
                if (!frame.exception || frame.exception->released)
                    return fail_at(ErrorCode::malformed, "exception read has no live landing token", current);
                frame.exception_regions.exception_read();
                auto defined = frame.define(i.result, RuntimeValue{frame.exception->object});
                if (!defined) return at_error(defined.error, current);
            } else if (i.op == Op::ExceptionSelector) {
                if (!frame.exception || frame.exception->released || i.result >= body.temps.size())
                    return fail_at(ErrorCode::malformed, "exception selector has no live landing", current);
                // LowIR's selector is i32, but source lowering can intentionally
                // record its SSA storage as the target's general integer kind.
                auto selector = make_integer(body.temps[i.result].type.kind(), frame.exception_selector);
                if (!selector) return at_error(selector.error, current);
                auto defined = frame.define(i.result, RuntimeValue{*selector});
                if (!defined) return at_error(defined.error, current);
            } else if (i.op == Op::Resume) {
                auto resumed = exceptions_.resume(frame.exception);
                if (!resumed) return at_error(resumed.error, current);
                auto landing = unwind(frame.exception->origin, current);
                if (!landing) return at_error(landing.error, current);
                successor = *landing;
                terminated = true;
                break;
            } else if (i.op == Op::EhFilter || i.op == Op::Throw) {
                return fail_at(ErrorCode::unsupported,
                    "use frontend C++ throw/catch lowering; raw throw and exception filters are not interpreted", current);
            } else if (i.op == Op::Unreachable)
                return fail_at(ErrorCode::trap, "unreachable instruction was executed", current);
            else if (i.op == Op::Call) {
                auto target = resolve_call_target(program_, frame, i);
                if (!target) return at_error(target.error, current);
                const auto& callee = program_.symbols[target->symbol];
                if (!valid_range(i.extra_first, i.extra_count, body.operands.size()))
                    return fail_at(ErrorCode::malformed, "invalid call argument range", current);
                const auto& sig = program_.signatures[target->signature];
                const bool external_variadic = callee.kind == lowir::SymbolKind::FunctionDeclaration &&
                    sig.boundary.arity == ir_model::CAM_VARIADIC;
                if ((external_variadic ? i.extra_count < sig.parameter_count : sig.parameter_count != i.extra_count) ||
                    !valid_range(sig.first_parameter, sig.parameter_count, program_.parameters.size()))
                    return fail_at(ErrorCode::type, "call parameter count mismatch", current);
                std::vector<RuntimeValue> arguments;
                arguments.reserve(i.extra_count);
                std::vector<lowir::Type> types;
                machine::call_argument_types(body, i, sig,
                    sig.parameter_count ? program_.parameters.data() + sig.first_parameter : nullptr, types);
                for (std::size_t a = 0; a < i.extra_count; ++a) {
                    auto kind = types[a].kind();
                    const auto operand = body.operands[i.extra_first + a];
                    auto argument = frame.operand(operand, kind);
                    // An explicitly recorded variadic scalar view can differ from
                    // the integer storage kind before default argument promotion.
                    if (!argument && a >= sig.parameter_count && integer_kind(kind) && operand.kind == VK::Temp) {
                        auto original = frame.operand(operand, K::Void);
                        if (original) {
                            const auto* value = std::get_if<Scalar>(&*original);
                            if (value && integer_kind(value->kind)) {
                                auto cast = make_integer(kind, static_cast<std::uint64_t>(signed_value(*value)));
                                if (cast) argument = Ret::success(RuntimeValue{*cast});
                            }
                        }
                    }
                    if (!argument) return at_error(argument.error, current);
                    arguments.push_back(std::move(*argument));
                }
                auto returned = call(target->symbol, arguments, depth + 1);
                if (!returned) {
                    auto landing = unwind(returned.error, current);
                    if (!landing) return at_error(landing.error, current);
                    successor = *landing;
                    terminated = true;
                    break;
                }
                if (!i.type.is_void()) {
                    auto defined = frame.define(i.result, std::move(*returned));
                    if (!defined) return at_error(defined.error, current);
                }
            } else {
                auto result = evaluate_instruction(frame, i);
                if (!result) return at_error(result.error, current);
                if (result->has_value()) {
                    auto defined = frame.define(i.result, std::move(**result));
                    if (!defined) return at_error(defined.error, current);
                }
            }
            current = i.next;
        }
        if (!terminated)
            return failure(ErrorCode::malformed, "block execution ended without a control-flow terminator");
        predecessor = block;
        block = successor;
    }
    return failure(ErrorCode::malformed, "invalid entry block");
}

} } // namespace cxc::interpret
