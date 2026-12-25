// SPDX-License-Identifier: Apache-2.0
int pick(int x) { return x==7 || x==1 ? 11 : 1; }
int pick(unsigned int x) { return x==7u ? 22 : 2; }
int main() {
    if (pick(7)!=11) return 1;
    if (pick(7u)!=22) return 2;
    if (pick(true)!=11) return 3;
    return 0;
}
