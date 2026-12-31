// SPDX-License-Identifier: Apache-2.0
// The next exception after a constructor returns belongs to its caller.
static int events;
static void note(int n) { events = events * 10 + n; }

struct Member {
    int id;
    Member(int n) : id(n) {}
    ~Member() { note(id); }
};

struct Guard {
    bool fail;
    Guard(bool b) : fail(b) {}
    ~Guard() noexcept(false) {
        note(3);
        if (fail) throw 73;
    }
};

struct Shared {
    Member first, second;
    Shared(int mode) : first(1), second(2) {
        Guard local(mode == 2);
        if (mode == 0) return;
        if (mode == 1) return;
        if (mode == 2) return; // local destruction fails at the shared return
        try {
            Member inner(4);
            if (mode == 3) return;
            if (mode == 4) return;
            if (mode == 5) throw 75;
            if (mode == 6) throw 76;
        } catch (int code) {
            note(8);
            if (code == 75) throw;
            return;
        }
    }
    ~Shared() { note(5); }
};

// Control: an early return with no other exit sharing the automatic object.
struct Single {
    Member first;
    Single(int mode) : first(1) {
        Member local(3);
        if (mode == 0) return;
    }
    ~Single() { note(5); }
};

// Control: sharing by itself must not remove the caller's exception region.
struct Plain {
    Plain(int mode) {
        Member local(3);
        if (mode == 0) return;
        if (mode == 1) return;
    }
    ~Plain() { note(5); }
};

int main() {
    for (int mode = 0; mode != 8; ++mode) {
        events = 0;
        try {
            Shared cache(mode);
            note(6);
            throw 81;
        } catch (int code) {
            if (code != (mode == 2 ? 73 : mode == 5 ? 75 : 81)) return 10 + mode;
            note(7);
        }
        int expected = mode < 2 ? 365217 : mode == 2 ? 3217 :
                       mode == 5 ? 483217 : mode == 6 ? 48365217 : 4365217;
        if (events != expected) return 20 + mode;
    }
    for (int mode = 0; mode != 3; ++mode) {
        events = 0;
        try {
            Single object(mode);
            note(6);
            throw 82;
        } catch (int code) {
            if (code != 82) return 30 + mode;
            note(7);
        }
        if (events != 36517) return 40 + mode;
        events = 0;
        try {
            Plain object(mode);
            note(6);
            throw 83;
        } catch (int code) {
            if (code != 83) return 50 + mode;
            note(7);
        }
        if (events != 3657) return 60 + mode;
    }
    return 42;
}
