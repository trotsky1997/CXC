// SPDX-License-Identifier: Apache-2.0
struct Flags { unsigned x : 3; unsigned y : 7; };
class Owner {
protected:
    int x;
public:
    long y;
private:
    mutable unsigned z;
};
union Choice { unsigned n; long l; };
int bytes() { return sizeof(Flags) + sizeof(Owner) + sizeof(Choice); }
int main() { return bytes() + 6; }
