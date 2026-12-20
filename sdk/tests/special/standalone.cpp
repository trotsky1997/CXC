#include <thread>
#include <string>
#include <format>
int main() {
    std::string s;
    std::thread worker([&]{s=std::format("{}",1e5);});
    worker.join();
    return s!="100000";
}
