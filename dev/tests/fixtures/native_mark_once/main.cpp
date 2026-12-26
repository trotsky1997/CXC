#include "support/mark_once.h"
int main() {
    bool final_seen=false;
    bool override_seen=false;
    if(!mark_once(final_seen))return 1;
    if(!final_seen||override_seen)return 2;
    if(mark_once(final_seen))return 3;
    if(!mark_once(override_seen))return 4;
    if(!final_seen||!override_seen)return 5;
    if(mark_once(override_seen))return 6;
    return 42;
}
