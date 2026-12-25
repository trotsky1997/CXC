// SPDX-License-Identifier: Apache-2.0
namespace types {
    using Value=int;
    using Frozen=const Value;
    using View=const Value&;
}
int main() {
    types::Frozen owner=7;
    {
        using types::View;
        View view=owner;
        if (view!=7) return 1;
    }
    return owner==7 ? 0 : 2;
}
