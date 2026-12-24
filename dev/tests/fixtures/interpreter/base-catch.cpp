// Multiple non-virtual bases require an actual adjusted catch reference.
int destroyed_head = 0;
int guard_closed = 0;
struct Prefix { int marker; Prefix() : marker(91) {} };
struct Error { int code; explicit Error(int value) : code(value) {} };
struct Failure : Prefix, Error {
    explicit Failure(int value) : Prefix(), Error(value) {}
    ~Failure() { destroyed_head = marker; }
};
struct Other {};
struct Guard { ~Guard() { ++guard_closed; } };
int main() {
    int answer = 0;
    try { Guard guard; throw Failure(42); }
    catch (const Other&) { return 1; }
    catch (const Error& error) { answer = error.code; }
    catch (...) { return 2; }
    return answer == 42 && destroyed_head == 91 && guard_closed == 1 ? 42 : 3;
}
