struct count {
    int& calls;
    int& objects;
    int x;
    count(int& c, int& o, int n) : calls(c), objects(o), x(n) { ++calls; ++objects; }
    ~count() { --objects; }
    count(const count&) = delete;
};
int main() {
    int calls = 0, objects = 0;
    int answer = match (count{calls,objects,42}) {
        case const auto& c if (c.x < 0) => 0;
        case auto&& c => c.x + c.objects;
    };
    int a = 3, b = 1;
    match (a) { case auto& x => x += b; }
    return calls != 1 || objects != 0 || answer != 43 || a != 4;
}
