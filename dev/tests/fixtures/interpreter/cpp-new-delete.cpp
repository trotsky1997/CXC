int alive = 0;
struct Owned {
    int value;
    explicit Owned(int number) : value(number) { ++alive; }
    ~Owned() { --alive; }
};
int main() {
    for (int i = 0; i < 300; ++i) {
        Owned* object = new Owned(42);
        const int value = object->value;
        delete object;
        if (value != 42 || alive != 0) return 1;
    }
    return 42;
}
