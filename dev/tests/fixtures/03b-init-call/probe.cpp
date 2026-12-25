// SPDX-License-Identifier: Apache-2.0
extern "C" int by_value(int) noexcept;
extern "C" void by_pointer(int*) noexcept;
extern "C" int may_throw(int);
extern "C" int call_clean(int x) {
    int value=7;
    int other=by_value(x);
    return value+other;
}
extern "C" int call_missing(int selector) {
    int value;
    if(selector) value=5;
    by_value(0);
    return value; // missing-path
}
extern "C" int exposed_local() {
    int value=5;
    by_pointer(&value);
    return value;
}
extern "C" int pointer_argument(int* p) {
    int value=7;
    by_pointer(p);
    return value;
}
extern "C" int indirect_call(int (*f)(int)) {
    int value=7;
    return f(value);
}
extern "C" int exception_path() {
    int value=7;
    try { return may_throw(value); }
    catch (...) { return value; }
}
