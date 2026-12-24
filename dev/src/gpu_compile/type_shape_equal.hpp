#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

#ifdef __CUDACC__
#define CXC_TYPE_SHAPE_HD __host__ __device__
#else
#define CXC_TYPE_SHAPE_HD
#endif

namespace cxc { namespace gpu_compile {

// The caller maps native types to these structural categories and preserves
// the native kind and qualifier bits. Leaf identity is a caller-supplied
// semantic identity, meaningful only within the indicated snapshot.
enum class TypeShapeForm : std::uint8_t { leaf, element, function, unsupported };
enum class TypeShapeEquality : std::uint8_t { equal, different, unknown };
constexpr std::uint32_t type_shape_no_row = UINT32_MAX;

struct TypeShapeRow {
    std::uint32_t kind = 0;
    std::uint32_t cv = 0;
    std::uint32_t ref = 0;
    TypeShapeForm form = TypeShapeForm::unsupported;
    std::uint64_t leaf_id = 0;
    std::uint32_t element = type_shape_no_row;
    std::uint32_t parameter_begin = 0;
    std::uint32_t parameter_count = 0;
};

struct TypeShapePair {
    std::uint32_t left = type_shape_no_row;
    std::uint32_t right = type_shape_no_row;
};

// All indices refer to this snapshot's rows. Function elements represent
// return types; parameter ranges are half-open slices of parameter_rows.
// Zero snapshot IDs and zero leaf IDs mean missing identity.
struct TypeShapeBatch {
    std::uint64_t snapshot_id = 0;
    std::vector<TypeShapeRow> rows;
    std::vector<std::uint32_t> parameter_rows;
    std::vector<TypeShapePair> pairs;
};

namespace type_shape_detail {

struct View {
    TypeShapeRow const* rows;
    std::size_t row_count;
    std::uint32_t const* parameters;
    std::size_t parameter_count;
    std::uint64_t snapshot_id;
};

// Limit traversal storage and report unknown for deeper or cyclic graphs.
struct Frame {
    std::uint32_t left;
    std::uint32_t right;
    std::uint32_t next;
};

CXC_TYPE_SHAPE_HD inline bool valid_row(View v, std::uint32_t index) noexcept {
    if (index >= v.row_count) return false;
    TypeShapeRow const& r = v.rows[index];
    if (r.form == TypeShapeForm::leaf)
        return r.leaf_id != 0 && r.element == type_shape_no_row && r.parameter_count == 0;
    if (r.form != TypeShapeForm::element && r.form != TypeShapeForm::function)
        return false;
    if (r.element >= v.row_count) return false;
    if (r.form == TypeShapeForm::element) return r.parameter_count == 0;
    return r.parameter_begin <= v.parameter_count &&
           r.parameter_count <= v.parameter_count - r.parameter_begin;
}

// Validate each entire reachable structure before comparing, including when
// the roots differ. Repeated subtrees are allowed. A depth limit also bounds
// cycles without treating an unresolved recursive structure as equal.
CXC_TYPE_SHAPE_HD inline bool complete(View v, std::uint32_t root) noexcept {
    constexpr unsigned capacity = 64;
    Frame stack[capacity];
    unsigned depth = 0;
    std::uint32_t current = root;
    for (;;) {
        if (!valid_row(v, current) || depth == capacity) return false;
        for (unsigned i = 0; i < depth; ++i)
            if (stack[i].left == current) return false;
        TypeShapeRow const& r = v.rows[current];
        if (r.form != TypeShapeForm::leaf) {
            stack[depth++] = Frame{current, 0, 0};
            current = r.element;
            continue;
        }
        for (;;) {
            if (!depth) return true;
            Frame& f = stack[depth - 1];
            TypeShapeRow const& parent = v.rows[f.left];
            if (parent.form == TypeShapeForm::function && f.next < parent.parameter_count) {
                current = v.parameters[std::size_t(parent.parameter_begin) + f.next];
                ++f.next;
                break;
            }
            --depth;
        }
    }
}

CXC_TYPE_SHAPE_HD inline TypeShapeEquality compare(View v, TypeShapePair pair) noexcept {
    if (!v.snapshot_id || !complete(v, pair.left) || !complete(v, pair.right))
        return TypeShapeEquality::unknown;
    constexpr unsigned capacity = 64;
    Frame stack[capacity];
    unsigned depth = 0;
    std::uint32_t left = pair.left, right = pair.right;
    for (;;) {
        TypeShapeRow const& a = v.rows[left];
        TypeShapeRow const& b = v.rows[right];
        if (a.kind != b.kind || a.cv != b.cv || a.ref != b.ref || a.form != b.form ||
            (a.form == TypeShapeForm::leaf && a.leaf_id != b.leaf_id) ||
            (a.form == TypeShapeForm::function && a.parameter_count != b.parameter_count))
            return TypeShapeEquality::different;
        if (a.form != TypeShapeForm::leaf) {
            if (depth == capacity) return TypeShapeEquality::unknown;
            stack[depth++] = Frame{left, right, 0};
            left = a.element;
            right = b.element;
            continue;
        }
        for (;;) {
            if (!depth) return TypeShapeEquality::equal;
            Frame& f = stack[depth - 1];
            TypeShapeRow const& p = v.rows[f.left];
            TypeShapeRow const& q = v.rows[f.right];
            if (p.form == TypeShapeForm::function && f.next < p.parameter_count) {
                left = v.parameters[std::size_t(p.parameter_begin) + f.next];
                right = v.parameters[std::size_t(q.parameter_begin) + f.next];
                ++f.next;
                break;
            }
            --depth;
        }
    }
}

inline View view(TypeShapeBatch const& b) noexcept {
    return View{b.rows.data(), b.rows.size(), b.parameter_rows.data(),
                b.parameter_rows.size(), b.snapshot_id};
}

} // namespace type_shape_detail

Outcome<std::vector<TypeShapeEquality>> type_shape_equal_cpu(TypeShapeBatch const& batch);
Outcome<std::vector<TypeShapeEquality>> type_shape_equal_gpu(TypeShapeBatch const& batch);
Outcome<std::vector<TypeShapeEquality>> type_shape_equal(TypeShapeBatch const& batch, Device requested);

} } // namespace cxc::gpu_compile

#undef CXC_TYPE_SHAPE_HD
