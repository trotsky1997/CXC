#include "support/pptoken_io.h"
static_assert(cxc::pptoken_io::exit_status(true)==0);
static_assert(cxc::pptoken_io::exit_status(false)==1);
int main() {
    return cxc::pptoken_io::exit_status(cxc::pptoken_io::unsupported_batch(stdin));
}
