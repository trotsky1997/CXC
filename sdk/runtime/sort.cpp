extern "C" {

typedef __SIZE_TYPE__ cx_size_t;

typedef int (*cx_compare_fn)(const void *, const void *);

static void cx_swap_bytes(unsigned char *left, unsigned char *right, cx_size_t width) {
    for (cx_size_t i = 0; i < width; ++i) {
        unsigned char value = left[i];
        left[i] = right[i];
        right[i] = value;
    }
}

static void cx_sift_down(unsigned char *base, cx_size_t root, cx_size_t count,
                         cx_size_t width, cx_compare_fn compare) {
    while (root < count / 2) {
        cx_size_t child = root * 2 + 1;
        if (child + 1 < count &&
            compare(base + child * width, base + (child + 1) * width) < 0) {
            ++child;
        }
        if (compare(base + root * width, base + child * width) >= 0) {
            return;
        }
        cx_swap_bytes(base + root * width, base + child * width, width);
        root = child;
    }
}

void qsort(void *array, cx_size_t count, cx_size_t width,
           cx_compare_fn compare) {
    if (count < 2 || width == 0) return;

    unsigned char *base = static_cast<unsigned char *>(array);
    for (cx_size_t start = count / 2; start != 0; --start) {
        cx_sift_down(base, start - 1, count, width, compare);
    }

    for (cx_size_t end = count; end > 1; --end) {
        cx_swap_bytes(base, base + (end - 1) * width, width);
        cx_sift_down(base, 0, end - 1, width, compare);
    }
}

void *bsearch(const void *key, const void *array, cx_size_t count,
              cx_size_t width, cx_compare_fn compare) {
    if (count == 0 || width == 0) return 0;

    const unsigned char *base = static_cast<const unsigned char *>(array);
    cx_size_t low = 0;
    cx_size_t high = count;
    while (low < high) {
        cx_size_t middle = low + (high - low) / 2;
        const void *element = base + middle * width;
        int order = compare(key, element);
        if (order < 0) {
            high = middle;
        } else if (order > 0) {
            low = middle + 1;
        } else {
            return const_cast<void *>(element);
        }
    }
    return 0;
}

}
