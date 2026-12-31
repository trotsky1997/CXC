// SPDX-License-Identifier: Apache-2.0
enum class State : int { cold=-3, working=4, alias=4, done=5, broken };
int initial(State x) {
    switch(x) {
    case State::cold: return -3;
    case State::alias:
    case State::done: return 42;
    }
    return 0;
}
int completed(State x) {
    switch(x) {
    case State::cold: return -3;
    case State::working:
    case State::done: return 42;
    case State::broken: return 6;
    }
    return 0;
}
int handled(State x) {
    switch(x) {
    case State::working: return 42;
    default: return -1;
    }
}
enum class Other : int { cold=-3, done=5, broken=6 };
int nested(State x,Other y) {
    switch(x) {
    case State::cold: return 0;
    case State::working:
        switch(y) {
        case Other::broken: return 42;
        default: return -1;
        }
    case State::done: return 2;
    }
    return -1;
}
enum Byte : unsigned char { low=0, high=255 };
int promoted(Byte input) {
    switch(input) {
    case 255: return 42;
    }
    return -1;
}
enum class Opaque : int;
int opaque(Opaque key) {
    switch(key) {
    default: return 42;
    }
}
int integer(int input) {
    switch(input) {
    case 0: return 42;
    }
    return -1;
}
int main() {
    if (initial(State::working)!=42 || initial(State::broken)!=0) return 1;
    if (completed(State::alias)!=42 || completed(State::broken)!=6) return 2;
    if (handled(State::broken)!=-1 || nested(State::alias,Other::broken)!=42) return 3;
    if (nested(State::broken,Other::broken)!=-1 || promoted(high)!=42) return 4;
    if (opaque(static_cast<Opaque>(42))!=42 || integer(0)!=42) return 5;
    return 42;
}
