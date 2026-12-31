// SPDX-License-Identifier: Apache-2.0
struct Value
{
	int value;
	constexpr Value& operator=(int v)
	{
		value = v;
		return *this;
	}
	constexpr Value& operator+=(int v)
	{
		value += v;
		return *this;
	}
};
constexpr Value& operator-=(Value& cell, int v)
{
	cell.value -= v;
	return cell;
}
constexpr Value& left(Value& cell, int& trace)
{
	trace = trace * 10 + 1;
	return cell;
}
constexpr int right(int& trace)
{
	trace = trace * 10 + 2;
	return 5;
}
constexpr bool scalar_and_copy()
{
	int trace = 0;
	Value cell{0}, other{0};
	Value& first = (left(cell, trace) = right(trace));
	Value& second = (left(cell, trace) += right(trace));
	Value& third = (left(cell, trace) -= right(trace));
	Value& fourth = left(cell, trace).operator=(right(trace));
	if (&first != &cell || &second != &cell || &third != &cell || &fourth != &cell ||
		cell.value != 5 || trace != (__cplusplus >= 201703L ? 21212112 : 12121212))
		return false;
	trace = 0;
	Value& copy = (left(other, trace) = (left(cell, trace) = right(trace)));
	return &copy == &other && other.value == 5 && trace == (__cplusplus >= 201703L ? 211 : 112);
}
static_assert(scalar_and_copy(), "assignment and explicit call sequencing");

#if __cplusplus >= 201703L
struct Input
{
	int value;
	constexpr Input(int& trace) : value(right(trace)) {}
};
struct ByValue
{
	int value;
	constexpr ByValue& operator=(Input input)
	{
		value = input.value;
		return *this;
	}
};
constexpr ByValue& destination(ByValue& object, int& trace)
{
	trace = trace * 10 + 1;
	return object;
}
constexpr bool class_argument()
{
	int trace = 0;
	ByValue object{0};
	ByValue& result = (destination(object, trace) = Input(trace));
	return &result == &object && object.value == 5 && trace == 21;
}
static_assert(class_argument(), "value parameter initialized before receiver");
#endif

#if __cplusplus > 202002L
struct Explicit
{
	int value;
	template<class Self, class T>
	constexpr int operator+=(this Self&& self, T increment)
	{
		self.value += increment;
		return self.value;
	}
};
constexpr Explicit& select(Explicit& cell, int& trace)
{
	trace = trace * 10 + 1;
	return cell;
}
constexpr bool explicit_object()
{
	int trace = 0;
	Explicit cell{1};
	const int result = select(cell, trace) += right(trace);
	return result == 6 && cell.value == 6 && trace == 21;
}
static_assert(explicit_object(), "explicit object parameter order");
#endif

int main()
{
	if (!scalar_and_copy())
		return 1;
#if __cplusplus >= 201703L
	if (!class_argument())
		return 2;
#endif
#if __cplusplus > 202002L
	if (!explicit_object())
		return 3;
#endif
	return 42;
}
