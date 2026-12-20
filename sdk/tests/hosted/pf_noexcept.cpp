struct A{int x;void operator++() noexcept(false){++x;} A operator++(int)=default;};static_assert(!noexcept(A{}++));
