#include "support/source_language_is_c.h"
int main(){
    if(cxc::support::source_is_c(SourceLanguage::Cxx))return 1;
    if(!cxc::support::source_is_c(SourceLanguage::C))return 2;
    return 42;
}
