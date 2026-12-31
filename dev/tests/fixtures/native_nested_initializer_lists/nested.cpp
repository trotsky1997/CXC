// SPDX-License-Identifier: Apache-2.0
// Each successful run determines how many throw sites to exercise. Each
// subsequent run throws at exactly one of them, including the final call.
// Compare the complete event stream with the independently compiled host.
#include <initializer_list>
#include <unistd.h>

static unsigned char logbuf[1024];
static int pos, requested, step, live, errors;
static bool alive[64];
#ifdef EXTRA
static bool throwing_destructor;
#endif

void event(int n) {
    if (pos >= 1024) ++errors;
    else logbuf[pos++] = static_cast<unsigned char>(n);
}

void check(int tag) {
    event(tag);
    if (++step == requested) throw step;
}

bool valid(int id) {
    return id > 0 && id < 64 && alive[id];
}

int create(int tag) {
    check(tag);
    if (step >= 64 || alive[step]) {
        ++errors;
        return 0;
    }
    ++live;
    alive[step] = true;
    return step;
}

void release(int id) {
    if (!valid(id)) {
        ++errors;
        return;
    }
    event(64 + id);
    alive[id] = false;
    --live;
}

struct Value {
    int number;
    int id;
    Value(int n) : number(n), id(create(91 + n)) {}
    Value(const Value& other) : number(other.number), id(create(108)) {}
    ~Value() { release(id); }
};

Value make(const Value& v) {
    check(109);
    return Value(v.number + 1);
}

struct Node {
    int id;
    Node(int n) : id(create(n)) {}
    Node(std::initializer_list<Node> children) : id(0) {
        for (const auto& c : children) if (!valid(c.id)) ++errors;
        id = create(40 + children.size());
    }
    Node(const Value& v) : id(create(v.number)) {}
    Node(const Node&) = delete;
#ifdef EXTRA
    ~Node() noexcept(false) {
        release(id);
        // Test an exception leaving a destructor on a normal exit only.
        // Once a site has thrown, the remaining destructors must unwind.
        if (throwing_destructor && (requested == 0 || step < requested)) check(171);
    }
#else
    ~Node() { release(id); }
#endif
};

void consume(std::initializer_list<Node> args) {
    for (const Node& n : args) if (!valid(n.id)) ++errors;
    check(120);
}

struct Tracker { ~Tracker() { event(127); } };

int val(int i) {
    check(150 + i);
    return i;
}

void run(int shape, bool b) {
    Tracker marker;
#ifdef INNER_TRY
    try {
#endif
    switch (shape) {
#ifdef EXTRA
    case 16: // The entire array can be skipped.
        if (b && (consume({1, b ? make(Value(2)) : Value(4), 7}), true)) val(9);
        else val(8);
        break;
    case 17:
        consume(b ? std::initializer_list<Node>{1, b ? make(Value(2)) : Value(4), 7}
                  : std::initializer_list<Node>{4, b ? Value(5) : make(Value(6)), 8});
        break;
    case 18: {
        Value alias(5);
        std::initializer_list<Node> local = {{1, b ? 2 : 3}, {4, !b ? make(Value(3)) : alias}};
        consume(local);
        break;
    }
    case 19:
        consume({{1, b ? val(2) : val(3)}, {4, b ? make(Value(5)) : make(Value(6))},
                 {7, b ? val(8) : val(9)}, {10, b ? make(Value(11)) : make(Value(12))}});
        break;
    case 20:
        consume({1, b ? val(2) : val(3), 4});
        break;
    case 21:
        consume({1, b ? make(Value(2)) : Value(3), 4});
        break;
    case 22:
        consume({{1, b ? make(Value(2)) : Value(3)}, {4, 5}});
        break;
    case 23:
        consume({1, 2, 3, 4, 5, 6, 7, 8, b ? make(Value(9)) : Value(10)});
        break;
    case 24:
        consume({1, 2, 3, 4, 5, 6, 7, 8, b ? val(9) : val(10)});
        break;
#else
    case 1:
        consume({{1, b ? 2 : 3}, {4, 5}});
        break;
    case 2: // last individually addressed element
        consume({{1, b ? val(2) : val(3)}, {4, 5}, {6, 7}, {8, 9},
                 {10, 11}, {12, 13}, {14, 15}, {16, 17}});
        break;
    case 3: // first element count that uses the loop
        consume({{1, b ? val(2) : val(3)}, {4, 5}, {6, 7}, {8, 9},
                 {10, 11}, {12, 13}, {14, 15}, {16, 17}, {18, 19}});
        break;
    case 4:
        consume({{{1, 2}, {3, b ? 4 : 5}}, {{6, b ? val(7) : val(8)}, {9, 10}}});
        break;
    case 5:
        consume({1, 2, 3, 4, b ? val(5) : val(6), 7, 8, 9, 10});
        break;
    case 6:
        consume({1, b ? val(2) : val(3), 4});
        break;
    case 7:
        consume({{1, b ? val(2) : val(3)}, {4, 5, 6, 7, b ? val(8) : val(9), 10, 11, 12, 13}});
        break;
    case 8:
        consume({{{{1, 2}, {3, b ? val(4) : val(5)}}, {{6, 7}, {8, 9}}}, {{10, 11}, {12, 13}}});
        break;
    case 9: // branch-free control
        consume({{1, 2}, {3, 4}});
        break;
    case 10: {
        Value alias(5);
        consume({{1, b ? 2 : 3}, {4, !b ? make(Value(3)) : alias}});
        break;
    }
    case 11:
        consume({{1, b ? make(Value(2)) : make(Value(3))}, {4, 5, 6, 7, 8, 9, 10, 11, 12}});
        break;
    case 12:
        consume({{1, 2}, {3, b ? 4 : 5}, {6, 7}, {8, 9}, {10, 11}, {12, 13}, {14, 15},
                 {16, 17}, {18, b ? make(Value(1)) : Value(3)}});
        break;
    case 13:
        consume({1, b && val(2) ? 3 : 4, b || val(5) ? 6 : 7});
        break;
    case 14: {
        std::initializer_list<Node> local = {{1, b ? val(2) : val(3)}, {4, 5}};
        consume(local);
        break;
    }
    case 15:
        consume({{{1, b ? 2 : 3}, {4, 5}}, {{6, 7}, {8, b ? make(Value(3)) : Value(7)}}});
        break;
#endif
    default:
        ++errors;
    }
#ifdef INNER_TRY
    } catch (...) {
        event(122);
        throw;
    }
#endif
}

int main() {
#ifdef EXTRA
    for (int shape = 16; shape <= 24; ++shape) {
        throwing_destructor = shape >= 20;
#else
    for (int shape = 1; shape <= 15; ++shape) {
#endif
        for (int branch = 0; branch != 2; ++branch) {
            int limit = 0;
            for (requested = 0; requested <= limit; ++requested) {
                bool caught = false;
                pos = step = 0;
                try {
                    run(shape, branch == 1);
                } catch (int i) {
                    caught = true;
                    if (i != requested) ++errors;
                }
                event(128 + requested);
                event(200 + live);
                event(220 + errors);
                if (write(1, logbuf, pos) != pos) return 7;
                if (requested == 0) limit = step;
                if (caught != (requested != 0) || live != 0 || errors) return 8;
            }
        }
    }
    return 42;
}
