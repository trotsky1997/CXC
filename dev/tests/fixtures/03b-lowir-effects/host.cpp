// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned optimizer_probe(unsigned, volatile unsigned*);
extern "C" unsigned optimizer_conditional(unsigned);
static unsigned selected, other;
extern "C" unsigned selected_marker(unsigned input) {
    ++selected; return input*3U+1U;
}
extern "C" unsigned other_marker(unsigned input) {
    ++other; return input*5U+2U;
}
int main() {
    volatile unsigned observed = 9;
    unsigned inputs[] = {0U, 1U, 8U, 0xffffffffU};
    for (unsigned x : inputs) {
        unsigned prior_selected = selected, prior_other = other;
        if (optimizer_probe(x, &observed) != (x+7U)*3U+1U ||
            selected != prior_selected+1 || other != prior_other || observed != 9U)
            return 1;
        prior_selected=selected; prior_other=other;
        unsigned got=optimizer_conditional(x);
        if (x & 1U) {
            if (got != x*3U+1U || selected != prior_selected+1 || other != prior_other)
                return 2;
        } else {
            if (got != x*5U+2U || selected != prior_selected || other != prior_other+1)
                return 3;
        }
    }
    return 0;
}
