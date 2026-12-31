// SPDX-License-Identifier: Apache-2.0
struct Reader { int read() { return 0; } };
template<class T> T fixed(T (Reader::*method)() noexcept) {
    Reader object;
    return (object.*method)();
}
int main() { return fixed(&Reader::read); }
