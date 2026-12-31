// SPDX-License-Identifier: Apache-2.0
#include <ios>
#if !defined(__cpp_lib_ios_noreplace) || __cpp_lib_ios_noreplace != 202207L
#error "ios must expose the C++23 feature independently"
#endif
#include <version>
#include <bit>
#include <chrono>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>

static_assert(std::endian::native == std::endian::little);
static_assert(std::endian::little != std::endian::big);
static_assert(std::random_device::min() == 0);
static_assert(std::random_device::max() == std::numeric_limits<unsigned int>::max());

int main() {
    const std::uint32_t bits = 0x12345678;
    const auto* bytes = reinterpret_cast<const unsigned char*>(&bits);
    if (bytes[0] != 0x78 || bytes[3] != 0x12) return 1;
    using namespace std::chrono_literals;
    if (1h != 60min || 1min != 60s || 1s != 1000ms || 1ms != 1000us || 1us != 1000ns) return 2;
    if ((1.25s).count() != 1.25L || (2.5ms).count() != 2.5L) return 3;

    std::string text("bad argument");
    std::domain_error error(text);
    text.clear();
    try {
        throw error;
    } catch (const std::logic_error& caught) {
        if (std::string(caught.what()) != "bad argument") return 4;
    }
    std::domain_error copied("literal");
    copied = error;
    if (std::string(copied.what()) != "bad argument") return 5;

    // Exercise the selected Linux source. Equal samples are legal.
    std::random_device implicit;
    std::random_device named("getrandom");
    std::random_device standard("default");
    (void)implicit();
    (void)named();
    (void)standard();
    if (named.entropy() < 0 || named.entropy() > std::numeric_limits<unsigned int>::digits) return 6;
    try {
        std::random_device invalid(std::string("default\0other", 13));
        return 7;
    } catch (const std::runtime_error&) {}
    return 42;
}
