int closed = 0;
struct Guard { ~Guard() { ++closed; } };
struct Error { int value; explicit Error(int number) : value(number) {} };
void raising_callback() { Guard local; throw Error(42); }
void dispatch(void (*callback)()) { Guard local; callback(); }
int main() {
    try { dispatch(raising_callback); }
    catch (const Error& error) { return closed == 2 ? error.value : 1; }
    return 2;
}
