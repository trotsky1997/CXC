// SPDX-License-Identifier: Apache-2.0
int seen;
bool mark(int n)
{
    seen = 10 * seen + n;
    return true;
}
struct Guard
{
    ~Guard() { mark(3); }
};
int pre(int n) { return n; }
int post(int n) { return n; }

// Keep declaration parameter identity when the definition uses another name.
int checked(int n) pre(mark(1)) pre(n != 0) post(r: r > 0 && mark(4)) post(mark(5));
int checked(int value)
{
    Guard guard;
    contract_assert(mark(2) && value != 0);
    if (value < 0)
        return -value;
    return value;
}
constexpr int positive(int n)
{
    contract_assert(n > 0);
    return n;
}
static_assert(positive(1) == 1);

int throwing(int n) pre(n > 0) post(mark(7))
{
    throw n;
}
struct Counter
{
    int count = 1;
    int bump(int n) pre(count == 1) post(value: value == 42 && this->count == 2)
    {
        ++count;
        return n;
    }
};

int main()
{
    int (*indirect)(int) = checked;
    if (indirect(-42) != 42 || seen != 12345)
        return 1;
    seen = 0;
    if (post(pre(checked(42))) != 42 || seen != 12345)
        return 2;
    Counter counter;
    if (counter.bump(42) != 42 || counter.count != 2)
        return 3;
    try
    {
        throwing(8);
    }
    catch (int n)
    {
        return n == 8 && seen == 12345 ? 42 : 4;
    }
    return 5;
}
