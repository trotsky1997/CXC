#include <istream>
#include <ostream>
void f(std::istream& in,std::ostream& out) {
    signed char sc{};
    unsigned char uc[2]{};
    in>>sc>>uc;
    out<<sc<<uc;
}
