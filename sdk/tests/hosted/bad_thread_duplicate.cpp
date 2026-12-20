#include <thread>
int main(){ std::thread x(std::thread::name_hint("foo"),std::thread::name_hint("bar"),[]{}); x.join(); }
