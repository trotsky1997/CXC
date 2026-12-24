#include "repl_array_storage.hpp"
#include "repl.hpp"

#include <cstdint>
#include <utility>

namespace cxc::interpret {
namespace {

Result<std::size_t> array_index(const ReplArray& array, Scalar index) {
    if (!integer_kind(index.kind))
        return Result<std::size_t>::failure(ErrorCode::type, "array index must be an integer");
    const auto number = index.kind == K::I1 ? static_cast<std::int64_t>(truth(index))
                                          : signed_value(index);
    if (number < 0 || static_cast<std::uint64_t>(number) >= array.elements.size())
        return Result<std::size_t>::failure(ErrorCode::bounds, "array index out of bounds");
    return Result<std::size_t>::success(static_cast<std::size_t>(number));
}

} // namespace

Result<ReplArray> make_repl_array(K type, std::size_t count, bool read_only,
                                  bool value_initialize,
                                  const std::vector<Scalar>& initializers) {
    if (count > repl_array_max_elements)
        return Result<ReplArray>::failure(ErrorCode::limit, "array exceeds REPL element limit");
    if (initializers.size() > count)
        return Result<ReplArray>::failure(ErrorCode::bounds, "too many array initializers");

    // Validate the element type even for an uninitialized or empty array.
    auto zero = make_integer(K::I32, 0);
    if (!zero) return Result<ReplArray>::failure(zero.error);
    auto converted_zero = convert_repl_value(*zero, type);
    if (!converted_zero) return Result<ReplArray>::failure(converted_zero.error);

    ReplArray array{type, read_only, {}};
    array.elements.resize(count);
    if (value_initialize || !initializers.empty()) {
        for (auto& element : array.elements) element = *converted_zero;
    }
    for (std::size_t i = 0; i < initializers.size(); ++i) {
        auto converted = convert_repl_value(initializers[i], type);
        if (!converted) return Result<ReplArray>::failure(converted.error);
        array.elements[i] = *converted;
    }
    return Result<ReplArray>::success(std::move(array));
}

Result<Scalar> read_repl_array(const ReplArray& array, Scalar index) {
    auto position = array_index(array, index);
    if (!position) return Result<Scalar>::failure(position.error);
    const auto& element = array.elements[*position];
    if (!element) return Result<Scalar>::failure(ErrorCode::uninitialized, "array element is uninitialized");
    return Result<Scalar>::success(*element);
}

Result<Scalar> write_repl_array(ReplArray& array, Scalar index, Scalar value) {
    auto position = array_index(array, index);
    if (!position) return Result<Scalar>::failure(position.error);
    if (array.read_only) return Result<Scalar>::failure(ErrorCode::type, "array is read-only");
    auto converted = convert_repl_value(value, array.element_type);
    if (!converted) return converted;
    array.elements[*position] = *converted;
    return converted;
}

} // namespace cxc::interpret
