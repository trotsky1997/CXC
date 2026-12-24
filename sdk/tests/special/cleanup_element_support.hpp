// SPDX-License-Identifier: Apache-2.0
#pragma once
// Public-language lifetime expectations; no host runtime or textual IR matching.
namespace cleanup_unit
{
int events[256];
int event_count;
int argument_count;
int target_attempts;
int alive;
int throw_argument_at;
int throw_constructor_at;
bool overflow;

void append(int value) noexcept
{
    if (event_count < 256) events[event_count++] = value;
    else overflow = true;
}
void reset() noexcept
{
    event_count = argument_count = target_attempts = alive = 0;
    throw_argument_at = throw_constructor_at = 0;
    overflow = false;
}
bool next(int& cursor, int value) noexcept
{
    return cursor < event_count && events[cursor++] == value;
}
struct Scope
{
    ~Scope() noexcept { append(900); }
};
struct Argument
{
    int id;
    Argument() noexcept : id(++argument_count) {}
    ~Argument() noexcept(false)
    {
        append(100 + id);
        if (id == throw_argument_at)
        {
            throw_argument_at = 0;
            throw 300 + id;
        }
    }
};
struct NoThrowElement
{
    int id;
    NoThrowElement(const Argument& = Argument()) noexcept : id(++target_attempts)
    {
        append(id);
        ++alive;
    }
    ~NoThrowElement() noexcept { append(-id); --alive; }
};
struct ThrowingElement
{
    int id;
    ThrowingElement(const Argument& = Argument()) : id(++target_attempts)
    {
        append(id);
        if (id == throw_constructor_at) throw 400 + id;
        ++alive;
    }
    ~ThrowingElement() noexcept { append(-id); --alive; }
};
struct PairedElement
{
    int id;
    PairedElement(const Argument& = Argument(), const Argument& = Argument()) noexcept : id(++target_attempts)
    {
        append(id);
        ++alive;
    }
    ~PairedElement() noexcept { append(-id); --alive; }
};

template<int Count>
bool argument_exception(int failure)
{
    reset();
    throw_argument_at = failure;
    bool caught = false;
    try
    {
        Scope scope;
        NoThrowElement elements[Count];
        append(999);
    }
    catch (int code) { caught = code == 300 + failure; }
    if (!caught || alive || overflow || argument_count != failure || target_attempts != failure) return false;
    int cursor = 0;
    for (int i = 1; i <= failure; ++i)
        if (!next(cursor, i) || !next(cursor, 100 + i)) return false;
    for (int i = failure; i > 0; --i)
        if (!next(cursor, -i)) return false;
    return next(cursor, 900) && cursor == event_count;
}

template<int Count>
bool constructor_exception(int failure)
{
    reset();
    throw_constructor_at = failure;
    bool caught = false;
    try
    {
        Scope scope;
        ThrowingElement elements[Count];
        append(999);
    }
    catch (int code) { caught = code == 400 + failure; }
    if (!caught || alive || overflow || argument_count != failure || target_attempts != failure) return false;
    int cursor = 0;
    for (int i = 1; i <= failure; ++i)
        if (!next(cursor, i) || !next(cursor, 100 + i)) return false;
    // The failed element's destructor must not run.
    for (int i = failure - 1; i > 0; --i)
        if (!next(cursor, -i)) return false;
    return next(cursor, 900) && cursor == event_count;
}

template<int Count>
bool scope_exit(int operation)
{
    reset();
    bool caught = false;
    try
    {
        Scope scope;
        NoThrowElement elements[Count];
        if (operation == 1) throw 700;
        if (operation == 2) goto left_scope;
    }
    catch (int code) { caught = code == 700; }
left_scope:
    if ((operation == 1) != caught || alive || overflow || argument_count != Count || target_attempts != Count)
        return false;
    int cursor = 0;
    for (int i = 1; i <= Count; ++i)
        if (!next(cursor, i) || !next(cursor, 100 + i)) return false;
    for (int i = Count; i > 0; --i)
        if (!next(cursor, -i)) return false;
    return next(cursor, 900) && cursor == event_count;
}
}
