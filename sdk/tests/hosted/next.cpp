static_assert(__cpp_0o_octals>=202611L);static_assert(0o777==511); constexpr int f(){loop: for(int i=0;;i++) {for(;;) {if (i==4) break loop; continue loop;}}return 42;} static_assert(f()==42);
