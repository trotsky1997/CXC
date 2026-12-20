struct Obj { int value = 4; Obj() = default; Obj(const Obj&) = delete; };
int main() {
    Obj x;
    return !match(x, case const Obj&) || !match(x, case Obj& o if (o.value == 4));
}
