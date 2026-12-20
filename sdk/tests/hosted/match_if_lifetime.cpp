struct Obj {
    int& live;
    Obj(int& n) : live(n) { ++live; }
    Obj(const Obj&) = delete;
    ~Obj() { --live; }
};
int main() {
    int live = 0, seen = 0;
    if (case const auto& a = Obj(live) && a.live == 1 && case const auto& b = Obj(live))
        seen = b.live;
    if (live || seen != 2) return 1;
    if (false && case auto&& x = Obj(live)) return 2;
    else return live != 0;
}
