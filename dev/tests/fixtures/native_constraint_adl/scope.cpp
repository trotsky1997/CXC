// SPDX-License-Identifier: Apache-2.0
namespace app {
struct Record {};
int encode(Record) { return 42; }
}
template<class T> concept Fixed = requires(app::Record r) { encode(r); };
template<class T> concept Lookup = requires(T t) { encode(t); };
template<class T> concept Shadow = requires(int (*encode)(int)) { encode(1); };
static_assert(Fixed<int> && Lookup<app::Record> && !Lookup<double> && Shadow<void>);
int main() { return encode(app::Record{}); }
