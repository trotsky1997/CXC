// P3154R3
#include <sstream>
int main(){std::ostringstream s;s<<static_cast<int>(42);return s.str()!="42";}
