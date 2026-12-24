#include "gpu_compile/type_shape_equal.hpp"

#include <cassert>

using namespace cxc::gpu_compile;

// Source-only test entry point for the parent's unit-test runner.
void gpu_type_shape_equal_unit() {
    TypeShapeBatch batch;
    batch.snapshot_id = 42;
    TypeShapeRow integer;
    integer.kind = 1;
    integer.form = TypeShapeForm::leaf;
    integer.leaf_id = 10;
    TypeShapeRow other = integer;
    other.leaf_id = 11;
    TypeShapeRow pointer;
    pointer.kind = 2;
    pointer.form = TypeShapeForm::element;
    pointer.element = 0;
    TypeShapeRow qualified = pointer;
    qualified.cv = 1;
    TypeShapeRow function;
    function.kind = 3;
    function.form = TypeShapeForm::function;
    function.element = 0;
    function.parameter_begin = 0;
    function.parameter_count = 2;
    TypeShapeRow same_function = function;
    same_function.parameter_begin = 2;
    TypeShapeRow different_function = function;
    different_function.parameter_begin = 4;
    TypeShapeRow incomplete = pointer;
    incomplete.element = type_shape_no_row;
    TypeShapeRow bad_range = function;
    bad_range.parameter_begin = UINT32_MAX;
    TypeShapeRow cyclic = pointer;
    cyclic.element = 9;
    batch.rows = {integer, other, pointer, qualified, function, same_function,
                  different_function, incomplete, bad_range, cyclic};
    batch.parameter_rows = {0, 2, 0, 2, 1, 2};
    batch.pairs = {{0, 0}, {0, 1}, {2, 2}, {2, 3}, {4, 5}, {4, 6},
                   {7, 7}, {0, 7}, {8, 4}, {9, 9}, {type_shape_no_row, 0}};
    auto result = type_shape_equal(batch, Device::cpu);
    assert(result && result.used == Device::cpu);
    std::vector<TypeShapeEquality> expected = {
        TypeShapeEquality::equal, TypeShapeEquality::different,
        TypeShapeEquality::equal, TypeShapeEquality::different,
        TypeShapeEquality::equal, TypeShapeEquality::different,
        TypeShapeEquality::unknown, TypeShapeEquality::unknown,
        TypeShapeEquality::unknown, TypeShapeEquality::unknown, TypeShapeEquality::unknown};
    assert(result.value == expected);
    batch.snapshot_id = 0;
    result = type_shape_equal_cpu(batch);
    assert(result && result.value.size() == expected.size());
    for (auto value : result.value) assert(value == TypeShapeEquality::unknown);
    batch.pairs.clear();
    result = type_shape_equal(batch, Device::cpu);
    assert(result && result.value.empty());
}
