struct Base { virtual auto execute() const volatile & noexcept -> int; };
struct Derived : Base {
    auto execute() const volatile & noexcept -> int override final;
    auto reversed() volatile const && noexcept(false) -> long;
};
template<class T>
struct Generic {
    auto item(T&& value) const & noexcept(sizeof(T)>0) -> T requires (sizeof(T)>0);
};
using F = auto (*)(int, ...) noexcept -> int;
