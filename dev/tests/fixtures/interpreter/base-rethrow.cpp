int destroyed_head = 0;
struct Prefix { int marker; Prefix() : marker(91) {} };
struct Error { int code; explicit Error(int value) : code(value) {} };
struct Failure : Prefix, Error {
    explicit Failure(int value) : Prefix(), Error(value) {}
    ~Failure() { destroyed_head = marker; }
};
void raise() { throw Failure(41); }
void forward() {
    try { raise(); }
    catch (Error& error) { ++error.code; throw; }
}
int main() {
    int answer = 0;
    try { forward(); }
    catch (const Failure& failure) {
        if (failure.marker != 91) return 1;
        answer = failure.code;
    }
    return answer == 42 && destroyed_head == 91 ? 42 : 2;
}
