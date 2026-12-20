#include <atomic>
consteval bool trace() {
    int arr[3]{};
    std::atomic<int*> value(arr);
    if (value.fetch_add(1) != arr || value.load() != arr+1) return false;
    return value.exchange(arr) == arr+1 && value.load() == arr;
}
static_assert(trace());
int main() { return !trace(); }
