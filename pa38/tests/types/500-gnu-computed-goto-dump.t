int dispatch(int condition) {
  void *target = condition ? &&first : &&second;
  goto *target;
first:
  return 1;
second:
  return 2;
}
