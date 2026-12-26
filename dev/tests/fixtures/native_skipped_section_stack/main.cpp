// SPDX-License-Identifier: Apache-2.0
#include "preprocess/skipped_section_stack.h"

int main(){
    SkippedSectionStack nested;
    if(!nested.empty())return 1;
    nested.push_back(false);
    if(nested.back()||nested.back()!=0)return 2;
    nested.back()=true;
    if(!nested.back()||nested.back()!=1)return 3;
    nested.push_back(false);
    if(nested.size()!=2||nested.back()||nested[0]!=1)return 4;
    nested.back()=false;
    nested.pop_back();
    if(nested.size()!=1||!nested.back())return 5;
    nested.pop_back();
    if(!nested.empty())return 6;
    for(unsigned i=0;i<256;++i){
        nested.push_back(false);
        nested.back()=(i%2)==0;
    }
    if(nested.size()!=256)return 7;
    for(unsigned i=256;i!=0;--i){
        if(nested.back()!=static_cast<uint8_t>(((i-1)%2)==0))return 8;
        nested.pop_back();
    }
    if(!nested.empty())return 9;
    nested.push_back(false);
    nested.clear();
    if(!nested.empty())return 10;
    return 42;
}
