// VALIDATION: compile-pass
template<class T> struct C {
  bool operator<(const C&) const = default;
  bool operator<=(const C&) const = default;
  bool operator>(const C&) const = default;
  bool operator>=(const C&) const = default;
  bool operator!=(const C&) const = default;
  friend bool operator!=(C, C) = default;
};
int main() { return 0; }
