// SPDX-License-Identifier: Apache-2.0
namespace shapes {
struct Packet { char tag; unsigned width; };
template<class T> requires (sizeof(T) > 0) struct Box { T value; };
Box<int> small;
Box<long> large;
int size() { return sizeof(Packet) + sizeof(Box<int>) + sizeof(Box<long>); }
int score(int n = 7) { return n; }
template<class T> requires (sizeof(T) >= 4)
int head(T n) { return n; }
template<class T> int tail(T n) requires (sizeof(T) > 2) { return n; }
int dispatch() { return score() + score(11) + head(12) + head(2L) + tail(5) + head(5); }
}
int main() { return shapes::dispatch(); }
