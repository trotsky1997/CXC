#include "wide_ctype_calls.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <cstdint>
#include <vector>

namespace cxc { namespace interpret { namespace {

TEST(FeatureWave29, wide_ctype_calls) {
    const lowir::Signature signature{lowir::Type::scalar(lowir::TypeKind::I32), 1, 0};
    const std::vector<lowir::Parameter> parameters{{lowir::Type::scalar(lowir::TypeKind::I32)}};
    auto call = [&](const char* name, std::int32_t value) {
        auto arg = make_integer(lowir::TypeKind::I32, static_cast<std::uint32_t>(value));
        assert(arg);
        return wide_ctype_call(name, signature, parameters, {RuntimeValue{*arg}});
    };
    auto integer = [](const Result<RuntimeValue>& result) -> std::int64_t {
        assert(result);
        const auto* scalar = std::get_if<Scalar>(&*result);
        assert(scalar && scalar->kind == lowir::TypeKind::I32);
        return signed_value(*scalar);
    };

    assert(integer(call("iswalpha", 'A')) == 1);
    assert(integer(call("iswalpha", 0x00e9)) == 0);
    assert(integer(call("iswdigit", '7')) == 1);
    assert(integer(call("iswspace", '\n')) == 1);
    assert(integer(call("iswprint", 0x7f)) == 0);
    assert(integer(call("iswcntrl", 0x7f)) == 1);
    assert(integer(call("towlower", 'Q')) == 'q');
    assert(integer(call("towupper", 'm')) == 'M');
    assert(integer(call("towlower", 0x00e9)) == 0x00e9);
    assert(integer(call("towupper", -1)) == -1);
    assert(integer(call("iswalpha", -1)) == 0);
    assert(call("iswalpha", -2).error.code == ErrorCode::bounds);
    assert(call("notawidectype", 'A').error.code == ErrorCode::unsupported);
}

} } } // namespace cxc::interpret
