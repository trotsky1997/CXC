// SPDX-License-Identifier: Apache-2.0
struct Reader {
    int x=42;
    int read() noexcept { return x; }
    int other() { return -1; }
};
template<class T> T fixed(T (Reader::*method)() noexcept) {
    Reader object;
    return (object.*method)();
}
template<class T,bool B> T dependent(T (Reader::*method)() noexcept(B)) {
    Reader object;
    return B ? (object.*method)() : 0;
}
int main() {
    if (fixed(&Reader::read)!=42 || dependent(&Reader::other)!=0) return 1;
    return dependent(&Reader::read);
}
