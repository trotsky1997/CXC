// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <vector>

struct Watch
{
	int live = 0;
	int moves = 0;
};

struct Tracked
{
	Watch* watch;
	int value;
	Tracked(Watch& state, const int& source, int increment) : watch(&state), value(source + increment)
	{
		if (increment < 0)
			throw 17;
		++watch->live;
	}
	Tracked(const Tracked&) = delete;
	Tracked(Tracked&& other) noexcept : watch(other.watch), value(other.value)
	{
		++watch->live;
		++watch->moves;
		other.value = -1;
	}
	~Tracked() noexcept { --watch->live; }
};

int main()
{
	Watch state;
	{
		std::vector<Tracked> values;
		values.reserve(1);
		auto& first = values.emplace_back(state, 40, 1);
		if (&first != values.data() || state.moves || first.value != 41 || state.live != 1)
			return 1;
		for (unsigned attempt = 0; attempt < 2; ++attempt)
		{
			if (attempt)
				values.reserve(6);
			const auto pointer = values.data();
			const auto capacity = values.capacity();
			const auto moves = state.moves;
			bool caught = false;
			try
			{
				values.emplace_back(state, values.front().value, -1);
			}
			catch (int error)
			{
				caught = error == 17;
			}
			if (!caught || values.data() != pointer || values.capacity() != capacity || values.size() != 1 ||
				state.moves != moves || state.live != 1 || values.front().value != 41)
				return 2;
		}
		values.shrink_to_fit();
		if (values.capacity() != 1 || values.size() != 1 || state.live != 1)
			return 3;
		const int moves = state.moves;
		auto& second = values.emplace_back(state, values.front().value, 1);
		if (&second != &values.back() || second.value != 42 || values.front().value != 41 ||
			state.moves != moves + 1 || state.live != 2)
			return 4;
		values.shrink_to_fit();
		const auto stable = values.data();
		values.shrink_to_fit();
		if (values.capacity() != 2 || values.data() != stable || state.live != 2 || values[1].value != 42)
			return 5;
		values.clear();
		values.shrink_to_fit();
		if (state.live || values.capacity() || !values.empty())
			return 6;
	}
	std::vector<std::string> names;
	names.emplace_back("prefix-xyz");
	names.shrink_to_fit();
	names.emplace_back(names.front().data() + 7, 3);
	if (names.front() != "prefix-xyz" || names.back() != "xyz")
		return 7;
	names.shrink_to_fit();
	names.emplace_back(names.front());
	if (names.back() != names.front() || names.back().data() == names.front().data())
		return 8;
	if (!names.emplace_back().empty() || names.size() != 4)
		return 9;
	return 42;
}
