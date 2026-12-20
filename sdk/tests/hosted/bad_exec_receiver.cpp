#include <execution>
struct missing{};
int main(){auto x=std::execution::connect(std::execution::just(1),missing{});}
