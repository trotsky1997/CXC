// SPDX-License-Identifier: Apache-2.0
int main() {
    int owner=7;
    int& view=owner;
    view=8;
    return owner==8 ? 0 : 1;
}
