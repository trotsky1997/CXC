// SPDX-License-Identifier: Apache-2.0
int seen;
bool mark(int n)
{
    seen = 10 * seen + n;
    return true;
}

struct Base
{
    int state = 1;
    virtual int compute(int x)
        pre(state == 1 && x == 7 && mark(1))
        post(r: r == 42 && mark(5)) = 0;
};

struct Middle : Base
{
    int compute(int n) override pre(mark(9)) post(mark(9)) { return n; }
};

struct Final : Middle
{
    int compute(int y) override
        pre(y == 7 && this->state == 1 && mark(2))
        post(result: result == 42 && mark(4))
    {
        mark(3);
        return 6 * y;
    }
};

int call(Base& object, int& ticks)
{
    return object.compute(++ticks);
}

int main()
{
    Final object;
    int ticks = 6;
    if (call(object, ticks) != 42 || ticks != 7 || seen != 12345)
        return 1;
    seen = 0;
    if (object.Final::compute(7) != 42 || seen != 234)
        return 2;
    seen = 0;
    int (Base::*pm)(int) = &Base::compute;
    return (object.*pm)(7) == 42 && seen == 234 ? 42 : 3;
}
