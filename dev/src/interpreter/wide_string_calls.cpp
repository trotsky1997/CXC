#include "wide_string_calls.hpp"
#include <limits>
#include <vector>

namespace cxc::interpret {
namespace {
using K = lowir::TypeKind;
bool supported(unsigned bytes) { return bytes == 2 || bytes == 4; }
Result<Scalar> unit(Memory& memory, Address source, std::size_t index, unsigned bytes) {
    if (!supported(bytes)) return Result<Scalar>::failure(ErrorCode::type, "wide character must be 16 or 32 bits");
    if (index >= memory.byte_limit()/bytes || index > std::numeric_limits<std::int64_t>::max()/bytes)
        return Result<Scalar>::failure(ErrorCode::limit, "wide character scan limit");
    auto at=memory.advance(source,static_cast<std::int64_t>(index*bytes));
    if(!at)return Result<Scalar>::failure(at.error);
    return memory.load(*at,bytes==2?K::U16:K::U32);
}
}
Result<std::size_t> wide_length(Memory& memory,Address source,unsigned bytes) {
    for(std::size_t i=0;;++i) {
        auto value=unit(memory,source,i,bytes);
        if(!value)return Result<std::size_t>::failure(value.error);
        if(!value->bits)return Result<std::size_t>::success(i);
    }
}
Result<int> wide_compare(Memory& memory,Address left,Address right,unsigned bytes) {
    for(std::size_t i=0;;++i) {
        auto a=unit(memory,left,i,bytes),b=unit(memory,right,i,bytes);
        if(!a)return Result<int>::failure(a.error);
        if(!b)return Result<int>::failure(b.error);
        if(a->bits!=b->bits)return Result<int>::success(a->bits<b->bits?-1:1);
        if(!a->bits)return Result<int>::success(0);
    }
}
Result<Address> wide_find(Memory& memory,Address source,std::uint32_t wanted,unsigned bytes) {
    if(!supported(bytes) || (bytes==2 && wanted>0xffff))
        return Result<Address>::failure(ErrorCode::type,"wide character outside type");
    for(std::size_t i=0;;++i) {
        auto value=unit(memory,source,i,bytes);
        if(!value)return Result<Address>::failure(value.error);
        if(value->bits==wanted)return memory.advance(source,static_cast<std::int64_t>(i*bytes));
        if(!value->bits)return Result<Address>::success(Address{});
    }
}
Result<Address> wide_copy(Memory& memory,Address destination,Address source,unsigned bytes) {
    std::vector<std::uint8_t> output;
    for(std::size_t i=0;;++i) {
        auto value=unit(memory,source,i,bytes);
        if(!value)return Result<Address>::failure(value.error);
        for(unsigned j=0;j<bytes;++j)output.push_back(static_cast<std::uint8_t>(value->bits>>(8*j)));
        if(!value->bits)break;
    }
    auto written=memory.write_bytes(destination,output);
    if(!written)return Result<Address>::failure(written.error);
    return Result<Address>::success(destination);
}
}

