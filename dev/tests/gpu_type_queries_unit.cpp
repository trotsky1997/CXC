#include "../src/gpu_compile/type_queries.hpp"
#include <cassert>
#include <cstdint>
using namespace cxc::gpu_compile;

static void expect_types(Device device) {
    const auto represented = representability({
        {{IntegerSign::signed_integer, 8}, false, 127}, {{IntegerSign::signed_integer, 8}, true, 128},
        {{IntegerSign::signed_integer, 8}, false, 128}, {{IntegerSign::unsigned_integer, 8}, false, 255},
        {{IntegerSign::unsigned_integer, 8}, true, 1}, {{IntegerSign::unsigned_integer, 8}, true, 0},
        {{IntegerSign::signed_integer, 64}, true, UINT64_C(9223372036854775808)},
        {{IntegerSign::signed_integer, 64}, false, UINT64_C(9223372036854775808)},
        {{IntegerSign::unsigned_integer, 64}, false, UINT64_MAX}}, device);
    assert(represented && represented.value.size() == 9);
    const bool expected[] = {true,true,false,true,false,true,true,false,true};
    for (std::size_t i = 0; i < 9; ++i) assert(represented.value[i].representable == expected[i]);
    const auto equal = type_equality({{{IntegerSign::signed_integer,32},{IntegerSign::signed_integer,32}},
                                      {{IntegerSign::signed_integer,32},{IntegerSign::unsigned_integer,32}}}, device);
    assert(equal && equal.value[0].equal && !equal.value[1].equal);
    // Already lowered widths: this stage deliberately does not promote i8/u8 to int.
    const auto converted = usual_arithmetic({{{IntegerSign::signed_integer,16},{IntegerSign::unsigned_integer,8}},
                                             {{IntegerSign::signed_integer,8},{IntegerSign::unsigned_integer,16}},
                                             {{IntegerSign::signed_integer,32},{IntegerSign::unsigned_integer,32}}}, device);
    assert(converted && converted.value[0].result.sign == IntegerSign::signed_integer && converted.value[0].result.bits == 16);
    assert(converted.value[1].result.sign == IntegerSign::unsigned_integer && converted.value[1].result.bits == 16);
    assert(converted.value[2].result.sign == IntegerSign::unsigned_integer && converted.value[2].result.bits == 32);
    if (device != Device::automatic) assert(represented.used == device && equal.used == device && converted.used == device);
}
int main() {
    expect_types(Device::cpu); expect_types(Device::automatic);
    const auto unsupported = representability_cpu({{{IntegerSign::signed_integer,24}, false, 1}});
    assert(!unsupported && unsupported.value.empty() && unsupported.error == "integer type width is unsupported");
    assert(!type_equality_cpu({{{static_cast<IntegerSign>(9),32},{IntegerSign::signed_integer,32}}}));
    const auto empty = representability({}, Device::cpu); assert(empty && empty.value.empty());
#ifdef CXC_GPU_CUDA
    expect_types(Device::gpu);
    const auto bad_gpu = representability_gpu({{{IntegerSign::signed_integer,24}, false, 1}});
    assert(!bad_gpu && bad_gpu.value.empty() && bad_gpu.used == Device::gpu);
#else
    const auto explicit_gpu = representability({}, Device::gpu);
    assert(!explicit_gpu && explicit_gpu.used == Device::gpu);
#endif
}
