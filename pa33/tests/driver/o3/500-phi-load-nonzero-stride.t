// Preheader reads followed by a mutating call and a pointer backedge must
// keep the two endpoint loads distinct after moving them onto that edge.
struct Point { int x, y; };
__attribute__((noinline)) void mutate(Point* p) {
  p[3].x = 17;
  p[6].x = 41;
}
__attribute__((noinline)) int walk(Point* p) {
  int first = p[0].x, last = p[3].x;
  for (int i = 0;; ++i) {
    int diff = p[3].x - p[0].x;
    if (i == 1) return diff + first - last;
    mutate(p);
    p += 3;
  }
}
int main() {
  Point points[7] = {};
  return walk(points) != 24;
}
