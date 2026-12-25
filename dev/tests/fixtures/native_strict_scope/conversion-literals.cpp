// SPDX-License-Identifier: Apache-2.0
int main() {
    unsigned int u=7;
    int s=7u;
    int maximum=2147483647u;
    unsigned int b=true;
    if (u!=7u || s!=7 || maximum!=2147483647 || b!=1u) return 1;
    return 0;
}
