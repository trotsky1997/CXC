// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned shared_ir_helper(unsigned input) {
    return input*2U+3U;
}
extern "C" unsigned shared_ir_entry(unsigned input) {
    unsigned local = input;
    return shared_ir_helper(local) + shared_ir_helper(9U);
}
extern "C" unsigned shared_ir_narrow(unsigned char input) { return unsigned(input)+1U; }
extern "C" unsigned shared_ir_wide(unsigned long input) {
    return input == 0x8000000000000000UL ? 1U : 0U;
}
extern "C" unsigned shared_ir_wide_max(unsigned long input) {
    return input == 0xffffffffffffffffUL ? 1U : 0U;
}
extern "C" unsigned shared_ir_negative(long input) { return input == -1L ? 1U : 0U; }
extern "C" unsigned shared_ir_pointer(const unsigned* input) { return input == nullptr ? 1U : 0U; }
extern "C" unsigned shared_ir_float(double input) { return input == 1.5 ? 1U : 0U; }
extern "C" unsigned shared_ir_controls() {
    return shared_ir_narrow(255) + shared_ir_wide(0x8000000000000000UL) +
           shared_ir_wide_max(0xffffffffffffffffUL) +
           shared_ir_negative(static_cast<long>(0xffffffffffffffffUL)) + shared_ir_negative(-1L) +
           shared_ir_pointer(nullptr) + shared_ir_float(1.5);
}
