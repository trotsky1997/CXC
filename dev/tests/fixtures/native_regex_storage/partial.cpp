#include <cx/core/regex_storage.hpp>
int main(){
  cx::RegexStateStorage states{1,2};
  return states[63];
}
