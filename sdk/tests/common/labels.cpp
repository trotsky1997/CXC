constexpr int labels(int stop) {
  int hits = 0;
  outer: outer: for (int n = 0; n != 5; ++n) {
    dispatch: switch (int copy = n; copy) {
      default:
        for (int k = 0; k < 3; ++k) {
          if (n == stop) break outer;
          ++hits;
          if (k == 1) continue outer;
        }
        break dispatch;
    }
    return -1;
  }
  return hits;
}
constexpr int repeat() {
  int count = 0;
  again: do {
    again: while (true) { ++count; break again; }
    if (count == 5) break again;
    continue again;
  } while (true);
  again: for (;;) { ++count; break again; }
  return count;
}
constexpr int nested_switch() {
  int n = 0;
  pick: switch(int y = 1; y) {
    default: while (true) { ++n; break pick; }
    ++n;
  }
  return n;
}
template<int N> constexpr int triple() {
  int sum = 0;
  sum_loop: for (int i = 0; i < N; ++i)
    for (int j = 0; j < N; ++j) {
      if (j == 3) continue sum_loop;
      ++sum;
    }
  return sum;
}
int exits;
struct Guard {
  int digit;
  ~Guard(){ exits = 10 * exits + digit; }
};
void unwind() {
  outer: for (int n = 0; n != 4; ++n) {
    Guard a{1};
    for (;;) {
      Guard b{2};
      if (n == 1) break outer;
      continue outer;
    }
  }
}
static_assert(repeat() == 6);
static_assert(labels(2) == 4);
static_assert(labels(5) == 10);
static_assert(nested_switch() == 1);
static_assert(triple<6>() == 18);
int main() {
  unwind();
  return labels(1)!=2 || repeat()!=6 || triple<7>()!=21 || nested_switch()!=1 || exits!=2121;
}
