// SPDX-License-Identifier: Apache-2.0
// Keep the throwing operator[] case live, including the original class RHS.
struct Item
{
	int data;
	Item& operator=(Item&& other) noexcept
	{
		data = other.data;
		return *this;
	}
};
struct Index
{
	int calls;
	Item item;
	Item& operator[](int)
	{
		++calls;
		return item;
	}
};
Item throwing_value() { throw 7; }

int events = 0;
void note(int n) { events = events * 10 + n; }
bool check(int trace)
{
	const bool match = events == trace;
	events = 0;
	return match;
}

struct Argument
{
	Argument() { note(2); }
	~Argument() { note(4); }
};
struct Number
{
	operator int() const
	{
		note(2);
		return 17;
	}
};
struct Cell
{
	int value;
	Cell& operator=(int v)
	{
		note(3);
		value = v;
		return *this;
	}
	Cell& operator=(const Argument&)
	{
		note(3);
		throw 9;
	}
	Cell& operator+=(int v)
	{
		note(3);
		value += v;
		return *this;
	}
};
Cell& operator-=(Cell& cell, int v)
{
	note(3);
	cell.value -= v;
	return cell;
}
Cell& lhs(Cell& cell)
{
	note(1);
	return cell;
}
Cell& bad_lhs()
{
	note(1);
	throw 8;
}
int rhs()
{
	note(2);
	return 5;
}

#if __cplusplus >= 201703L
struct Plain
{
	int value;
};
Plain& select(Plain& object, int tag)
{
	note(tag);
	return object;
}

struct Large
{
	long long words[5];
};
struct Report
{
	Large operator=(int v)
	{
		note(3);
		return Large{{v, 6, 7, 8, 9}};
	}
};
Report& target(Report& object)
{
	note(1);
	return object;
}

struct Base
{
	virtual int operator+=(int v) { return v; }
};
struct Derived : Base
{
	int operator+=(int v) override
	{
		note(3);
		return v + 1;
	}
};
Base& receiver(Base& object)
{
	note(1);
	return object;
}

struct Holder
{
	Holder() { note(1); }
	~Holder() { note(5); }
	void operator=(const Argument&) { note(3); }
};
#endif

int main()
{
	Index index{};
	try
	{
		index[0] = throwing_value();
		return 1;
	}
	catch (int n)
	{
		if (n != 7 || index.calls != (__cplusplus >= 201703L ? 0 : 1))
			return 2;
	}

	Cell cell{0};
	// Pre-C++17 operand order was unspecified. Pin this implementation's
	// earlier receiver-first behavior separately from the C++17 control.
	const int order = __cplusplus >= 201703L ? 213 : 123;
	if (&(lhs(cell) = rhs()) != &cell || cell.value != 5 || !check(order))
		return 3;
	if (&(lhs(cell) += rhs()) != &cell || cell.value != 10 || !check(order))
		return 4;
	if (&(lhs(cell) -= rhs()) != &cell || cell.value != 5 || !check(order))
		return 5;
	if (&(lhs(cell) = Number{}) != &cell || cell.value != 17 || !check(order))
		return 6;

	// Explicit member syntax is an ordinary call, not an assignment expression.
	if (&lhs(cell).operator=(rhs()) != &cell || cell.value != 5 || !check(123))
		return 7;
	try
	{
		index[0].operator=(throwing_value());
		return 8;
	}
	catch (int n)
	{
		if (n != 7 || index.calls != (__cplusplus >= 201703L ? 1 : 2))
			return 9;
	}

	try
	{
		bad_lhs() = Argument{};
		return 10;
	}
	catch (int n)
	{
		if (n != 8 || !check(__cplusplus >= 201703L ? 214 : 1))
			return 11;
	}
	try
	{
		lhs(cell) = Argument{};
		return 12;
	}
	catch (int n)
	{
		if (n != 9 || !check(order * 10 + 4))
			return 13;
	}
#if __cplusplus >= 201703L
	Plain a{0}, b{0}, c{11};
	if (&(select(a, 1) = select(b, 2) = select(c, 3)) != &a ||
		a.value != 11 || b.value != 11 || !check(321))
		return 14;
	Report report;
	Large result = (target(report) = rhs());
	if (result.words[0] != 5 || result.words[4] != 9 || !check(213))
		return 15;
	Derived derived;
	if ((receiver(derived) += rhs()) != 6 || !check(213))
		return 16;
	Holder{} = Argument{};
	if (!check(21354))
		return 17;
#endif
	return 42;
}
