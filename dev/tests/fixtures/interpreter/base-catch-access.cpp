struct Base { int value; Base() : value(42) {} };
struct Private : private Base {};
struct Left : Base {};
struct Right : Base {};
struct Ambiguous : Left, Right {};
int main() {
    int count = 0;
    try { throw Private(); }
    catch (const Base&) { return 1; }
    catch (...) { ++count; }
    try { throw Ambiguous(); }
    catch (const Base&) { return 2; }
    catch (...) { ++count; }
    return count == 2 ? 42 : 3;
}
