// SPDX-License-Identifier: Apache-2.0
bool throwing() { throw 1; }
int check(int value)
    pre(value != 1)
    pre(value != 4 || throwing())
    post(r: r != 3)
{
    contract_assert(value != 2);
    return value;
}
int main()
{
    try
    {
        return check(VIOLATION);
    }
    catch (...)
    {
        return 5;
    }
}
