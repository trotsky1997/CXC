// SPDX-License-Identifier: Apache-2.0
#include <concepts>
#include <array>
#include <complex>
#include <span>
#include <string_view>
#include <type_traits>

static_assert(std::floating_point<const float> && std::floating_point<double>);
static_assert(!std::floating_point<int> && !std::floating_point<float&>);
struct Parent {};
struct Child : Parent {};
struct Private : private Parent {};
struct Other : Parent {};
struct Ambiguous : Child, Other {};
static_assert(std::derived_from<const Child, Parent> && std::derived_from<Parent, Parent>);
static_assert(!std::derived_from<Private, Parent> && !std::derived_from<Ambiguous, Parent>);
static_assert(!std::derived_from<int, int> && !std::derived_from<Parent, Child>);
static_assert(sizeof(std::complex<double>) == 2 * sizeof(double));
static_assert(std::is_trivially_copyable_v<std::complex<float>>);
int endpoints(std::span<const int> values) { return values.front() + values.back(); }
int main() {
    if (endpoints(std::array{17, 0, 25}) != 42) return 7;
    std::complex<double> value(1.25,-2.5);
    if (value.real()!=1.25 || value.imag()!=-2.5) return 1;
    auto clone = value;
    clone.real(5.5);
    clone.imag(-1.0);
    if (clone == value || clone != std::complex<double>(5.5,-1.0)) return 2;
    unsigned short data[] = {0x1234, 0x5678};
    auto bytes = std::as_bytes(std::span<unsigned short,2>(data));
    static_assert(std::same_as<decltype(bytes),std::span<const std::byte,4>>);
    if (bytes.size()!=4 || bytes.data()!=reinterpret_cast<const std::byte*>(data)) return 3;
    auto changed = std::as_writable_bytes(std::span<unsigned short>(data));
    changed[0] = std::byte{};
    changed[1] = std::byte{};
    if (data[0]!=0 || data[1]!=0x5678 || bytes[0]!=std::byte{}) return 4;
    std::string_view view("A\0B",3);
    auto text = std::as_bytes(std::span<const char>(view));
    if (text.size()!=3 || text[0]!=std::byte{65} || text[1]!=std::byte{} || text[2]!=std::byte{66})
        return 5;
    if (!std::as_bytes(std::span<const char>{}).empty()) return 6;
    return 42;
}
