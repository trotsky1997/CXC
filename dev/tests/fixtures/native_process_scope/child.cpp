// SPDX-License-Identifier: Apache-2.0
#include <cstring>
#include "../../../../sdk/runtime/kernel.hpp"

// The actual Native internal startup supplies all three arguments.
int main(int argc,char** argv,char** envp) {
    if(argc!=5||!argv||!envp||argv[argc])return 1;
    if(::strcmp(argv[0],"./child.app")||::strcmp(argv[2],"two words")||argv[3][0]||
       static_cast<unsigned char>(argv[4][0])!=255||argv[4][1])return 2;
    bool inherited=false;
    for(unsigned i=0;i<4&&envp[i];++i)
        if(::strcmp(envp[i],"CX_NATIVE_PROCESS_WITNESS=owned-env")==0)inherited=true;
    if(!inherited)return 3;
    if(::strcmp(argv[1],"normal")==0)return 42;
    if(::strcmp(argv[1],"signal")==0) {
        const long self=kernel(39);
        if(self<=0)return 4;
        (void)kernel(62,self,15); // this task-owned child signals itself
        return 5;
    }
    return 6;
}
