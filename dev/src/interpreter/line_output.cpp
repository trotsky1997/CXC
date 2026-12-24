#include "line_output.hpp"
#include <limits>

namespace cxc::interpret {
Result<std::size_t> write_local_bytes(Memory& memory, Address source,
    std::optional<std::size_t> count, const HostIO::WriteByte& emit) {
    if (!emit) return Result<std::size_t>::failure(ErrorCode::external_call,"host output unavailable");
    const auto limit=count.value_or(memory.byte_limit());
    if(limit>memory.byte_limit() || limit>static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()))
        return Result<std::size_t>::failure(ErrorCode::limit,"host byte output exceeds memory budget");
    for(std::size_t i=0;i<limit;++i) {
        auto at=memory.advance(source,static_cast<std::int64_t>(i));
        if(!at)return Result<std::size_t>::failure(at.error);
        auto byte=memory.load(*at,lowir::TypeKind::U8);
        if(!byte)return Result<std::size_t>::failure(byte.error);
        if(!count && !byte->bits)return Result<std::size_t>::success(i);
        auto written=emit(static_cast<std::uint8_t>(byte->bits));
        if(!written)return Result<std::size_t>::failure(written.error);
        if(!*written)return Result<std::size_t>::failure(ErrorCode::external_call,"host output rejected byte");
    }
    if(!count)return Result<std::size_t>::failure(ErrorCode::limit,"unterminated host string");
    return Result<std::size_t>::success(*count);
}
}

