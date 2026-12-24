#pragma once

#include "scalar.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace cxc::interpret {

struct ReplArray {
    lowir::TypeKind element_type = lowir::TypeKind::I32;
    bool read_only = false;
    std::vector<std::optional<Scalar>> elements;
};

inline constexpr std::size_t repl_array_max_elements = 4096;

Result<ReplArray> make_repl_array(lowir::TypeKind type, std::size_t count, bool read_only,
                                  bool value_initialize,
                                  const std::vector<Scalar>& initializers);
Result<Scalar> read_repl_array(const ReplArray& array, Scalar index);
Result<Scalar> write_repl_array(ReplArray& array, Scalar index, Scalar value);

} // namespace cxc::interpret
