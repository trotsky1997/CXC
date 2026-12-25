// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned selected_marker(unsigned);
extern "C" unsigned other_marker(unsigned);
extern "C" unsigned optimizer_probe(unsigned input, volatile unsigned* source) {
    unsigned unused = input * 1234567U;
    (void)unused;
    // The value is dead but the volatile observation is not.
    unsigned observed = *source;
    (void)observed;
    unsigned known = 3;
    known *= 5;
    if (known == 15)
        return selected_marker(input + 7U);
    return other_marker(input);
}
extern "C" unsigned optimizer_conditional(unsigned input) {
    // Ordinary runtime-dependent control is not an always-live/dead case.
    if (input & 1U)
        return selected_marker(input);
    return other_marker(input);
}
