// expect exit 0
// Table-generated switches can have thousands of labels on one statement.
// Reach the first and last cases in a template copy and in constant evaluation.
#define ROW(n) case n##0: case n##1: case n##2: case n##3: \
               case n##4: case n##5: case n##6: case n##7: \
               case n##8: case n##9: case n##a: case n##b: \
               case n##c: case n##d: case n##e: case n##f:
#define PAGE(n) ROW(n##0) ROW(n##1) ROW(n##2) ROW(n##3) \
                ROW(n##4) ROW(n##5) ROW(n##6) ROW(n##7) \
                ROW(n##8) ROW(n##9) ROW(n##a) ROW(n##b) \
                ROW(n##c) ROW(n##d) ROW(n##e) ROW(n##f)
#define GROUP(n) PAGE(n##0) PAGE(n##1) PAGE(n##2) PAGE(n##3) \
                 PAGE(n##4) PAGE(n##5) PAGE(n##6) PAGE(n##7) \
                 PAGE(n##8) PAGE(n##9) PAGE(n##a) PAGE(n##b) \
                 PAGE(n##c) PAGE(n##d) PAGE(n##e) PAGE(n##f)

template<class T> constexpr int lookup(T x) {
    switch (x) {
    GROUP(0x1) GROUP(0x2) return 7;
    default: return 3;
    }
}
static_assert(lookup(0x1000) == 7 && lookup(0x2fff) == 7, "case");
static_assert(lookup(0x3000) == 3, "default");
int main() {
    return lookup(0x1000) + lookup(0x2fff) + lookup(0) == 17 ? 0 : 1;
}
