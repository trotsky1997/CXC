// SPDX-License-Identifier: Apache-2.0
export module cx.core;

// Fixed boundary predicates matching the shipped bounded Core contracts.
// Classes, containers and generic templates are header interfaces only;
// these exported C-linkage scalar declarations are the actual BMI domain.
export extern "C" bool cx_core_byte_in_range(unsigned int value) noexcept {
    return value <= 255u;
}
export extern "C" bool cx_core_capacity_in_range(int value) noexcept {
    return value >= 0 && value <= 64;
}
