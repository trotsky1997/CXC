static bool check(const bool& value) { return value; }
static unsigned read(const unsigned& value) { return value; }
int main() {
    const bool ready=true;
    const unsigned number=42u;
    if (!check(ready)) return 1;
    if (read(number)!=42u) return 2;
    return 42;
}
