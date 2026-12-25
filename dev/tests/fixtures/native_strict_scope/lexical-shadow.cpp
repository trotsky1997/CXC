// SPDX-License-Identifier: Apache-2.0
int main() {
    const int owner=7;
    {
        const int& view=owner;
        if (view!=7) return 1;
        {
            const int owner=8;
            const int& inner=owner;
            if (inner!=8) return 2;
        }
        if (view!=7) return 3;
    }
    return owner==7 ? 0 : 4;
}
