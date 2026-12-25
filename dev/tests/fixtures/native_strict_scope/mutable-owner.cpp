// SPDX-License-Identifier: Apache-2.0
int main() {
    int owner=7;
    const int& view=owner;
    owner=8;
    return view==8 ? 0 : 1;
}
