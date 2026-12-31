// SPDX-License-Identifier: Apache-2.0
struct Text {};
struct Value { Value(const Text&); operator Text() const; };
bool operator==(const Value&, const Value&);
bool operator==(const Text&, const Text&);
bool test(const Value& value, const Text& text) { return value == text; }
