#include "../src/gpu_compile/resident.hpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>
using namespace cxc::gpu_compile;

static void expect_buffer(Device device) {
    auto made = ResidentBuffer::create(8, device); assert(made);
    auto buffer = std::move(made.value);
    assert(buffer.valid() && !made.value.valid() && buffer.capacity() == 8);
    const std::array<unsigned char,4> first{{1,2,3,4}}, replacement{{9,8,7,6}};
    std::array<unsigned char,4> output{}; std::string error;
    assert(buffer.write(2, first.data(), 4, error));
    assert(buffer.write(4, replacement.data(), 2, error));
    assert(buffer.read(2, output.data(), 4, error));
    assert((output == std::array<unsigned char,4>{{1,2,9,8}}));
    assert(buffer.write(8, nullptr, 0, error));
    assert(!buffer.write(7, first.data(), 4, error));
    assert(!buffer.read((std::numeric_limits<std::size_t>::max)(), output.data(), 1, error));
    assert(!buffer.write(0, nullptr, 1, error));
    assert(!buffer.read(0, nullptr, 1, error));
    auto other = ResidentBuffer::create(2, Device::cpu); assert(other);
    other.value = std::move(buffer);
    assert(!buffer.valid() && other.value.valid() && other.value.capacity() == 8);
    assert(other.value.release(error) && other.value.release(error));
    assert(!other.value.valid() && !other.value.read(0, output.data(), 1, error));
    if (device != Device::automatic) assert(made.used == device);
}
int main() {
    expect_buffer(Device::cpu); expect_buffer(Device::automatic);
    auto empty = ResidentBuffer::create(0, Device::cpu); std::string error;
    assert(empty && empty.value.valid() && empty.value.write(0, nullptr, 0, error) && empty.value.read(0, nullptr, 0, error));
    const auto invalid_device = ResidentBuffer::create(1, Device::automatic, -1);
    assert(!invalid_device && invalid_device.error == "CUDA device index must be non-negative");
#ifdef CXC_GPU_CUDA
    expect_buffer(Device::gpu);
#else
    const auto explicit_gpu = ResidentBuffer::create(1, Device::gpu);
    assert(!explicit_gpu && explicit_gpu.used == Device::gpu && explicit_gpu.error == "GPU backend unavailable");
#endif
}
