int order = 0;
int incomplete_destroyed = 0;
struct Error {};
struct Member {
    int tag;
    explicit Member(int value) : tag(value) { order = order * 10 + tag; }
    ~Member() { order = order * 10 + tag + 5; }
};
struct Owner {
    Member first;
    Member second;
    Owner() : first(1), second(2) { throw Error(); }
    ~Owner() { ++incomplete_destroyed; }
};
int main() {
    try { Owner owner; }
    catch (const Error&) { return order == 1276 && incomplete_destroyed == 0 ? 42 : 1; }
    return 2;
}
