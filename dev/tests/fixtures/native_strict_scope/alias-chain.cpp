// SPDX-License-Identifier: Apache-2.0
int main() {
    const int owner=7;
    const int& view=owner;
    const int& another=view;
    return another==7 ? 0 : 1;
}
