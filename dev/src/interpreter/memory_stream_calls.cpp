#include "memory_stream_calls.hpp"
#include <algorithm>
#include <limits>
#include <new>
#include <stdexcept>

namespace cxc { namespace interpret {
namespace {

template<class T> Result<T> bad_handle() {
    return Result<T>::failure(ErrorCode::invalid_address, "invalid or closed memory stream handle");
}
template<class T> Result<T> exhausted() {
    return Result<T>::failure(ErrorCode::limit, "memory stream resource limit exceeded");
}

// Read one byte at a time so Memory checks initialization and symbolic cells.
Result<bool> copy_from_memory(Memory& memory, Address source, std::span<std::uint8_t> output) {
    Address cursor = source;
    for (std::size_t i = 0; i < output.size(); ++i) {
        auto byte = memory.load(cursor, lowir::TypeKind::U8);
        if (!byte) return Result<bool>::failure(byte.error);
        output[i] = static_cast<std::uint8_t>(byte->bits);
        if (i + 1 < output.size()) {
            auto next = memory.advance(cursor, 1);
            if (!next) return Result<bool>::failure(next.error);
            cursor = *next;
        }
    }
    return Result<bool>::success(true);
}

Result<RuntimeValue> scalar_result(lowir::TypeKind kind, std::uint64_t bits) {
    auto scalar = make_integer(kind, bits);
    if (!scalar) return Result<RuntimeValue>::failure(scalar.error);
    return Result<RuntimeValue>::success(RuntimeValue{*scalar});
}

const Scalar* argument_scalar(const RuntimeValue& value, lowir::TypeKind kind) {
    auto scalar = std::get_if<Scalar>(&value);
    return scalar && scalar->kind == kind ? scalar : nullptr;
}
}

Result<std::uint64_t> MemoryStreamCalls::open(Address source, std::uint64_t length, std::int32_t mode) {
    if (mode != 0 && mode != 1)
        return Result<std::uint64_t>::failure(ErrorCode::malformed, "invalid memory stream mode");
    if (streams_.size() >= limits_.max_streams || next_ == 0 || length > limits_.max_bytes - bytes_)
        return exhausted<std::uint64_t>();
    try {
        Stream stream;
        stream.writable = mode == 1;
        stream.data.resize(static_cast<std::size_t>(length));
        auto copied = copy_from_memory(memory_, source, stream.data);
        if (!copied) return Result<std::uint64_t>::failure(copied.error);
        const auto handle = next_;
        streams_.emplace(handle, std::move(stream));
        ++next_; // Unsigned wrap to zero permanently exhausts handle IDs.
        bytes_ += static_cast<std::size_t>(length);
        return Result<std::uint64_t>::success(handle);
    } catch (const std::bad_alloc&) {
        return exhausted<std::uint64_t>();
    } catch (const std::length_error&) {
        return exhausted<std::uint64_t>();
    }
}

Result<std::uint64_t> MemoryStreamCalls::read(std::uint64_t handle, Address destination, std::uint64_t count) {
    auto it = streams_.find(handle);
    if (it == streams_.end()) return bad_handle<std::uint64_t>();
    auto& stream = it->second;
    const auto available = stream.position < stream.data.size() ? stream.data.size() - stream.position : 0;
    const auto n = static_cast<std::size_t>(std::min<std::uint64_t>(count, available));
    if (n) {
        auto written = memory_.write_bytes(destination, std::span<const std::uint8_t>(stream.data).subspan(stream.position, n));
        if (!written) return Result<std::uint64_t>::failure(written.error);
        stream.position += n;
    }
    return Result<std::uint64_t>::success(n);
}

Result<std::uint64_t> MemoryStreamCalls::write(std::uint64_t handle, Address source, std::uint64_t count) {
    auto it = streams_.find(handle);
    if (it == streams_.end()) return bad_handle<std::uint64_t>();
    auto& stream = it->second;
    if (!stream.writable)
        return Result<std::uint64_t>::failure(ErrorCode::unsupported, "memory stream is read-only");
    if (!count) return Result<std::uint64_t>::success(0);
    const auto other_bytes = bytes_ - stream.data.size();
    const auto max_end = limits_.max_bytes - other_bytes;
    if (stream.position > max_end || count > max_end - stream.position)
        return exhausted<std::uint64_t>();
    const auto end = stream.position + static_cast<std::size_t>(count);
    try {
        // Stage the source and new contents before changing the stream.
        std::vector<std::uint8_t> input(static_cast<std::size_t>(count));
        auto copied = copy_from_memory(memory_, source, input);
        if (!copied) return Result<std::uint64_t>::failure(copied.error);
        auto data = stream.data;
        if (end > data.size()) data.resize(end, 0);
        std::copy(input.begin(), input.end(), data.begin() + stream.position);
        bytes_ = other_bytes + data.size();
        stream.data.swap(data);
        stream.position = end;
        return Result<std::uint64_t>::success(count);
    } catch (const std::bad_alloc&) {
        return exhausted<std::uint64_t>();
    } catch (const std::length_error&) {
        return exhausted<std::uint64_t>();
    }
}

Result<std::uint64_t> MemoryStreamCalls::seek(std::uint64_t handle, std::int64_t offset, std::int32_t origin) {
    auto it = streams_.find(handle);
    if (it == streams_.end()) return bad_handle<std::uint64_t>();
    auto& stream = it->second;
    std::uint64_t base;
    switch (origin) {
    case 0: base = 0; break;
    case 1: base = stream.position; break;
    case 2: base = stream.data.size(); break;
    default: return Result<std::uint64_t>::failure(ErrorCode::malformed, "invalid memory stream seek origin");
    }
    std::uint64_t position;
    if (offset < 0) {
        // Avoid negating INT64_MIN.
        const auto magnitude = static_cast<std::uint64_t>(-(offset + 1)) + 1;
        if (magnitude > base)
            return Result<std::uint64_t>::failure(ErrorCode::bounds, "negative memory stream position");
        position = base - magnitude;
    } else {
        const auto delta = static_cast<std::uint64_t>(offset);
        if (base > limits_.max_bytes || delta > limits_.max_bytes - base)
            return exhausted<std::uint64_t>();
        position = base + delta;
    }
    if (position > limits_.max_bytes) return exhausted<std::uint64_t>();
    stream.position = static_cast<std::size_t>(position);
    return Result<std::uint64_t>::success(position);
}

Result<std::uint64_t> MemoryStreamCalls::tell(std::uint64_t handle) const {
    auto it = streams_.find(handle);
    if (it == streams_.end()) return bad_handle<std::uint64_t>();
    return Result<std::uint64_t>::success(it->second.position);
}

Result<bool> MemoryStreamCalls::close(std::uint64_t handle) {
    auto it = streams_.find(handle);
    if (it == streams_.end()) return bad_handle<bool>();
    bytes_ -= it->second.data.size();
    streams_.erase(it);
    return Result<bool>::success(true);
}

void MemoryStreamCalls::clear() noexcept {
    streams_.clear();
    bytes_ = 0;
    // Preserve next_ so handles from earlier runs remain stale.
}

bool MemoryStreamCalls::supports(std::string_view name) noexcept {
    return name == "cx_memory_stream_open" || name == "cx_memory_stream_read" ||
           name == "cx_memory_stream_write" || name == "cx_memory_stream_seek" ||
           name == "cx_memory_stream_tell" || name == "cx_memory_stream_close";
}

Result<RuntimeValue> MemoryStreamCalls::call(std::string_view name, const std::vector<RuntimeValue>& args) {
    using K = lowir::TypeKind;
    if (!supports(name))
        return Result<RuntimeValue>::failure(ErrorCode::external_call, "unknown memory stream external");
    const auto invalid = [] {
        return Result<RuntimeValue>::failure(ErrorCode::type, "invalid memory stream external arguments");
    };
    Result<std::uint64_t> result;
    if (name == "cx_memory_stream_open") {
        if (args.size() != 3) return invalid();
        auto address = std::get_if<Address>(&args[0]);
        auto length = argument_scalar(args[1], K::I64);
        auto mode = argument_scalar(args[2], K::I32);
        if (!address || !length || !mode) return invalid();
        result = open(*address, length->bits, static_cast<std::int32_t>(signed_value(*mode)));
    } else {
        const auto expected = name == "cx_memory_stream_tell" || name == "cx_memory_stream_close" ? 1u : 3u;
        if (args.size() != expected) return invalid();
        auto handle = argument_scalar(args[0], K::I64);
        if (!handle) return invalid();
        if (name == "cx_memory_stream_close") {
            auto closed = close(handle->bits);
            if (!closed) return Result<RuntimeValue>::failure(closed.error);
            return scalar_result(K::I32, 0);
        }
        if (name == "cx_memory_stream_tell") {
            result = tell(handle->bits);
        } else if (name == "cx_memory_stream_seek") {
            auto offset = argument_scalar(args[1], K::I64);
            auto origin = argument_scalar(args[2], K::I32);
            if (!offset || !origin) return invalid();
            result = seek(handle->bits, signed_value(*offset), static_cast<std::int32_t>(signed_value(*origin)));
        } else {
            auto address = std::get_if<Address>(&args[1]);
            auto count = argument_scalar(args[2], K::I64);
            if (!address || !count) return invalid();
            result = name == "cx_memory_stream_read" ? read(handle->bits, *address, count->bits)
                                                       : write(handle->bits, *address, count->bits);
        }
    }
    if (!result) return Result<RuntimeValue>::failure(result.error);
    return scalar_result(K::I64, *result);
}

} } // namespace cxc::interpret
