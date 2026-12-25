// SPDX-License-Identifier: Apache-2.0
int main() {
    int value=7;
    unsigned int converted=0u;
    converted=value;
    return converted==7u ? 0 : 1;
}
