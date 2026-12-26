#include <cx/logging/log_storage.hpp>
#include <cx/test/native_test_storage.hpp>
int main(){
  cx::NativeLogSlotStorage sequence{1,2,3,0};
  cx::test::NativeTestResultStorage counters{1u,2u,3u,0u};
  sequence[3]=42; counters[1]=7u;
  if(sequence[0]!=1)return 1;
  if(counters[0]!=1u)return 2;
  if(counters[1]!=7u)return 3;
  return sequence[3];
}
