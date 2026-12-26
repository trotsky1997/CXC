#include <limits>
struct Unsupported {};
int main(){ return std::numeric_limits<Unsupported>::max(),0; }
