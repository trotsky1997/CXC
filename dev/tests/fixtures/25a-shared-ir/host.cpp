// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned shared_ir_entry(unsigned);
extern "C" unsigned shared_ir_controls();
int main() {
    unsigned inputs[] = {0U, 1U, 42U, 0xffffffffU};
    for (unsigned x : inputs)
        if (shared_ir_entry(x) != x*2U+24U) return 1;
    return shared_ir_controls() == 262U ? 0 : 2;
}
