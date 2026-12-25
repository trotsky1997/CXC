// SPDX-License-Identifier: Apache-2.0
int main() {
    const int owner=7;
    {
        const int& view=owner;
        int observed=view;
        if (observed!=7) return 1;
    }
    return owner==7 ? 0 : 2;
}
