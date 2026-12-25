// SPDX-License-Identifier: Apache-2.0
struct Chunk { unsigned long long a,b,c,d; };
struct Pair { Chunk first,second; };
extern "C" unsigned long long zero_local() {
    unsigned long long local[4]{};
    return local[0];
}
extern "C" unsigned long long copy_local(const Chunk* p) {
    Chunk local=*p;
    return local.a;
}
extern "C" unsigned long long copy_field(const Chunk* p) {
    Pair local;
    local.second=*p;
    return local.second.a;
}
extern "C" unsigned long long copy_dynamic(const Chunk* p,unsigned i) {
    Chunk local[2];
    local[i&1u]=*p;
    return local[i&1u].a;
}
