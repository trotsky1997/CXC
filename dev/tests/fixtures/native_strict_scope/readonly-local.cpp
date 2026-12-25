// SPDX-License-Identifier: Apache-2.0
int main() {
    const int owner=7;
    const int& view=owner;
    return view==7 ? 0 : 1;
}
