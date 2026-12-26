// SPDX-License-Identifier: Apache-2.0
export module cx.sdk;

// Small, fixed-width scalar utility interface; no std module claim.
export extern "C" int cx_sdk_min(int left, int right) noexcept {
    if (left < right) return left;
    return right;
}
export extern "C" int cx_sdk_max(int left, int right) noexcept {
    if (left > right) return left;
    return right;
}
