// SPDX-License-Identifier: Apache-2.0
extern "C" int negative_path(int);
extern "C" int checked_quotient(int x)
{
    if (x >= 0)
        return x / 16;
    return negative_path(x);
}
extern "C" int checked_remainder(int x)
{
    if (x >= 0)
        return x % 16;
    return negative_path(x);
}
// No dominating sign test: both signs must retain signed semantics.
extern "C" int signed_quotient(int x) { return x / 16; }
extern "C" int signed_remainder(int x) { return x % 16; }
// Non-power-of-two control, even on a nonnegative path.
extern "C" int checked_other(int x)
{
    if (x >= 0)
        return x % 15;
    return negative_path(x);
}
