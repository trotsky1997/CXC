// SPDX-License-Identifier: Apache-2.0
#include "cx/context_sort.hpp"
#include "cx/errno.hpp"

namespace {

void cx_set_errno(int error_code) noexcept {
    int* slot = cx_errno_location();
    if (slot != nullptr) {
        *slot = error_code;
    }
}

bool cx_validate_context_sort_args(const void* array, cx_size_t count, cx_size_t width,
                                   cx_compare_context_fn compare) noexcept {
    if (compare == nullptr || width == 0 || (count > 0 && array == nullptr)) {
        cx_set_errno(CX_EINVAL);
        return false;
    }

    // Bound total byte span to half of cx_size_t max so index * width cannot overflow size_t or ptrdiff_t.
    constexpr cx_size_t kMaxByteSpan = (~static_cast<cx_size_t>(0)) >> 1;
    if (width > kMaxByteSpan || count > kMaxByteSpan / width) {
        cx_set_errno(CX_EOVERFLOW);
        return false;
    }

    return true;
}

void cx_swap_bytes(unsigned char* left, unsigned char* right, cx_size_t width) noexcept {
    if (left == right) {
        return;
    }
    for (cx_size_t i = 0; i < width; ++i) {
        unsigned char value = left[i];
        left[i] = right[i];
        right[i] = value;
    }
}

void cx_sift_down_context(unsigned char* base, cx_size_t root, cx_size_t count,
                          cx_size_t width, cx_compare_context_fn compare,
                          void* context) {
    while (root < count / 2) {
        cx_size_t child = root * 2 + 1;
        if (child + 1 < count &&
            compare(base + child * width, base + (child + 1) * width, context) < 0) {
            ++child;
        }
        if (compare(base + root * width, base + child * width, context) >= 0) {
            return;
        }
        cx_swap_bytes(base + root * width, base + child * width, width);
        root = child;
    }
}

}  // namespace

extern "C" {

int cx_qsort_context(void* array, cx_size_t count, cx_size_t width,
                     cx_compare_context_fn compare, void* context) noexcept {
    if (!cx_validate_context_sort_args(array, count, width, compare)) {
        return -1;
    }
    if (count < 2) {
        return 0;
    }

    unsigned char* base = static_cast<unsigned char*>(array);
    for (cx_size_t start = count / 2; start != 0; --start) {
        cx_sift_down_context(base, start - 1, count, width, compare, context);
    }

    for (cx_size_t end = count; end > 1; --end) {
        cx_swap_bytes(base, base + (end - 1) * width, width);
        cx_sift_down_context(base, 0, end - 1, width, compare, context);
    }

    return 0;
}

void* cx_bsearch_context(const void* key, const void* array, cx_size_t count, cx_size_t width,
                         cx_compare_context_fn compare, void* context) noexcept {
    if (key == nullptr) {
        cx_set_errno(CX_EINVAL);
        return nullptr;
    }
    if (!cx_validate_context_sort_args(array, count, width, compare)) {
        return nullptr;
    }
    if (count == 0) {
        return nullptr;
    }

    const unsigned char* base = static_cast<const unsigned char*>(array);
    cx_size_t low = 0;
    cx_size_t high = count;
    while (low < high) {
        cx_size_t middle = low + (high - low) / 2;
        const void* element = base + middle * width;
        int order = compare(key, element, context);
        if (order < 0) {
            high = middle;
        } else if (order > 0) {
            low = middle + 1;
        } else {
            return const_cast<void*>(element);
        }
    }
    return nullptr;
}

}  // extern "C"
