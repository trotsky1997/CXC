// SPDX-License-Identifier: Apache-2.0
int main() {
    int value=7;
    bool ready=true;
    if (!ready || +value!=7) return 1;
    return 0;
}
