// SPDX-License-Identifier: Apache-2.0
int choose(bool flag) {
    const int owner=7;
    if (flag) {
        const int& view=owner;
        return view;
    } else {
        const int owner=8;
        const int& view=owner;
        return view;
    }
}
int main() {
    if (choose(true)!=7) return 1;
    if (choose(false)!=8) return 2;
    return 0;
}
