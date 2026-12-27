// SPDX-License-Identifier: Apache-2.0
#include <cx/native_pinned_regular_read_linux.hpp>
// Test-only controlled fixture mutation. No writer is exported by the role.
#include "kernel.hpp"
using namespace cx::native;
namespace {
pinned_size count(const char* p){pinned_size n=0;while(p[n])++n;return n;}
bool walk(const char* path,pinned_size n,PinnedReadDirectory& out,PinnedReadWork& w){
    if(!n||path[0]!='/'||out.root(w))return false;
    pinned_size i=1;
    while(i<n){
        char part[256];pinned_size k=0;
        while(i<n&&path[i]!='/'){if(k==255)return false;part[k++]=path[i++];}
        part[k]=0;
        PinnedReadDirectory next;
        if(!k||next.child(out,part,k,w))return false;
        out=static_cast<PinnedReadDirectory&&>(next);
        if(next.valid())return false;
        if(i<n)++i;
    }
    return out.valid();
}
bool pin(PinnedRegularRead& f,const PinnedReadDirectory& d,const char* name,PinnedReadWork& w){
    return f.pin(d,name,count(name),w)==0;
}
bool equal(const unsigned char* a,const unsigned char* b,pinned_size n){
    for(pinned_size i=0;i<n;++i)if(a[i]!=b[i])return false;
    return true;
}
}
int main(int argc,char** argv){
    if(argc!=6)return 1;
    PinnedReadWork w;PinnedReadDirectory root;
    if(!walk(argv[1],count(argv[1]),root,w))return 2;
    {
        PinnedReadDirectory cwd,sub;
        if(cwd.cwd(w)||!cwd.valid()||sub.child(root,"sub",3,w))return 3;
        PinnedReadDirectory moved(static_cast<PinnedReadDirectory&&>(sub));
        if(sub.valid()||!moved.valid())return 4;
        if(!sub.child(root,"linked_dir",10,w)||sub.valid()||
           !sub.child(root,".",1,w)||!sub.child(root,"..",2,w)||
           !sub.child(root,"sub/file",8,w))return 5;
    }
    {
        PinnedRegularRead f;
        const unsigned char want[4]={'a',0,255,'z'};unsigned char data[4]{};
        if(!pin(f,root,"bytes",w)||!f.pinned()||f.readable()||f.metadata().size!=4||f.metadata().executable)return 6;
        if(f.open(4,w)||!f.readable()||f.metadata().executable)return 7;
        auto before=w.bytes;
        if(f.read_exact(data,2,w)||f.finish(w)==0||f.read_exact(data+2,2,w)||
           f.finish(w)||!equal(data,want,4)||w.bytes!=before+4)return 8;
        PinnedRegularRead moved(static_cast<PinnedRegularRead&&>(f));
        if(f.pinned()||!moved.readable()||moved.read_exact(data,0,w)==0)return 9;
    }
    {
        PinnedRegularRead f;unsigned char data[2]{};
        if(!pin(f,root,"bytes",w)||f.open(4,w)||f.read_exact(data,2,w))return 10;
        // Prefix-only consumer: no EOF admission or complete-data claim.
        if(data[0]!='a'||data[1]!=0)return 11;
    }
    {
        PinnedRegularRead f;
        if(!pin(f,root,"empty",w)||f.metadata().size!=0||f.open(0,w)||
           f.read_exact(nullptr,0,w)||f.finish(w))return 12;
        if(!pin(f,root,"bytes",w)||f.open(3,w)!=-27||f.pinned())return 13;
        const char bad[4]={'a',0,'b',0};
        if(pin(f,root,"missing",w)||pin(f,root,"sub",w)||pin(f,root,"linked",w)||
           pin(f,root,"fifo",w)||!f.pin(root,bad,3,w)||f.pinned())return 14;
    }
    {
        PinnedRegularRead f;unsigned char data[4]{};
        const unsigned char old[4]={'o','l','d','!'},replacement[4]={'n','e','w','?'};
        if(!pin(f,root,"swap",w))return 15;
        const auto inode=f.metadata().inode,device=f.metadata().device;
        if(kernel(82,reinterpret_cast<long>(argv[3]),reinterpret_cast<long>(argv[2]))!=0)return 16;
        if(f.open(4,w)||f.metadata().device!=device||f.metadata().inode!=inode||
           f.read_exact(data,4,w)||f.finish(w)||!equal(data,old,4))return 17;
        PinnedRegularRead fresh;
        if(!pin(fresh,root,"swap",w)||(fresh.metadata().device==device&&fresh.metadata().inode==inode)||
           fresh.open(4,w)||fresh.read_exact(data,4,w)||fresh.finish(w)||!equal(data,replacement,4))return 18;
    }
    {
        PinnedRegularRead f;unsigned char data[4]{};
        if(!pin(f,root,"short",w)||f.open(4,w)||kernel(76,reinterpret_cast<long>(argv[4]),1)!=0)return 19;
        auto before=w.bytes;
        if(f.read_exact(data,4,w)==0||f.pinned()||w.bytes!=before+1)return 20;
        if(!pin(f,root,"grow",w)||f.open(4,w)||kernel(76,reinterpret_cast<long>(argv[5]),5)!=0)return 21;
        before=w.bytes;
        if(f.read_exact(data,4,w)||f.finish(w)==0||f.pinned()||w.bytes!=before+5)return 22;
    }
    {
        PinnedReadDirectory parent;PinnedRegularRead f,wrong;
        const char* image=argv[0];pinned_size length=count(image),slash=length;
        while(slash&&image[slash-1]!='/')--slash;
        if(!slash||!walk(image,slash,parent,w)||!pin(f,parent,image+slash,w)||
           !f.metadata().executable||pinned_read_current_image(f.metadata(),w)||!pin(wrong,root,"bytes",w)||
           !pinned_read_current_image(wrong.metadata(),w))return 23;
        unsigned char elf[64]{};
        if(f.open(static_cast<pinned_size>(f.metadata().size),w)||!f.metadata().executable||f.read_exact(elf,64,w)||
           elf[0]!=127||elf[1]!='E'||elf[2]!='L'||elf[3]!='F')return 24;
    }
    return 42;
}
