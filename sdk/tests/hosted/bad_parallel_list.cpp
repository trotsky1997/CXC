#include <execution>
#include <algorithm>
#include <list>
void bad(std::list<int>& values){std::ranges::sort(std::execution::par,values);}
