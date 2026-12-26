#include <cx/logging/log_storage.hpp>
int main(){
  cx::NativeLogSlotStorage slots{1,2,3,0};
  return slots[4];
}
