// SPDX-License-Identifier: Apache-2.0
constexpr int choose_mode() {
    if consteval { return 7; }
    else { return 11; }
}
static_assert(choose_mode()==7);

int main() {
    // A const integral initializer can itself be manifestly constant
    // evaluated. The ordinary automatic non-const initialization checks
    // the runtime branch instead of that distinct constexpr context.
    int runtime=choose_mode();
    if (using Value=int; runtime==11) {
        const Value local=11;
        if (local!=runtime) return 1;
    } else {return 2;}
    for (using LoopValue=int; runtime==11;) {
        const LoopValue local=runtime;
        if (local!=11) return 3;
        break;
    }
    switch (using Tag=int; runtime) {
        case 11: {
            const Tag value=11;
            if (value!=runtime) return 4;
            break;
        }
        default: return 5;
    }
    const auto lambda=[]() noexcept(true){return 3;};
    return lambda()==3 ? 0 : 6;
}
