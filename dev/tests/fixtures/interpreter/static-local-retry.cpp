extern "C" int puts(const char*);
int attempts = 0;
struct Error {};
struct Resource {
    int value;
    Resource() : value(0) {
        ++attempts;
        if (attempts == 1) throw Error();
        value = 42;
        puts("constructed");
    }
    ~Resource() { puts("destroyed"); }
};
Resource& resource() { static Resource value; return value; }
int main() {
    try { resource(); return 1; } catch (const Error&) {}
    Resource& first = resource();
    Resource& second = resource();
    if (&first != &second || attempts != 2 || first.value != 42) return 2;
    puts("main");
    return 42;
}
