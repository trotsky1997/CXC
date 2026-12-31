// SPDX-License-Identifier: Apache-2.0
#include <cx/stdio.hpp>
#include <cx/errno.hpp>
#include "native_descriptor_linux.hpp"

int main() {
    FILE* original=fopen("owned.bin","w+b");
    if(!original)return 1;
    const char initial[2]={'A','B'};
    if(fwrite(initial,1,2,original)!=2 || fflush(original)!=0 || ftell(original)!=2)return 2;
    int duplicated=cxc_native_descriptor::duplicate_cloexec(fileno(original));
    if(duplicated<3 || fclose(original)!=0)return 3;
    if(fdopen(duplicated,"bad")!=nullptr || *cx_errno_location()!=CX_EINVAL ||
       cxc_native_descriptor::flags(duplicated)<0)return 4;
    FILE* adopted=fdopen(duplicated,"w+b");
    if(!adopted || fileno(adopted)!=duplicated || ftell(adopted)!=2 ||
       feof(adopted) || ferror(adopted))return 5;
    const char c='C';
    if(fwrite(&c,1,1,adopted)!=1 || fflush(nullptr)!=0 || fclose(adopted)!=0)return 6;
    if(cxc_native_descriptor::flags(duplicated)!=-9)return 7;

    original=fopen("owned.bin","rb");
    if(!original)return 8;
    duplicated=cxc_native_descriptor::duplicate_cloexec(fileno(original));
    if(duplicated<3 || fclose(original)!=0)return 9;
    if(fdopen(duplicated,"w+b")!=nullptr || *cx_errno_location()!=CX_EINVAL ||
       cxc_native_descriptor::flags(duplicated)<0)return 10;
    adopted=fdopen(duplicated,"rb");
    char got[5]={0,0,0,0,0};
    if(!adopted || fileno(adopted)!=duplicated || fread(got,1,5,adopted)!=3 ||
       got[0]!='A'||got[1]!='B'||got[2]!='C'||!feof(adopted)||ferror(adopted))return 11;
    if(fseek(adopted,0,SEEK_SET)!=0 || feof(adopted) || fclose(adopted)!=0)return 12;

    original=fopen("owned.bin","r+b");
    if(!original)return 13;
    duplicated=cxc_native_descriptor::duplicate_cloexec(fileno(original));
    if(duplicated<3 || fclose(original)!=0)return 14;
    adopted=fdopen(duplicated,"a+b");
    const char d='D';
    if(!adopted || fileno(adopted)!=duplicated || fseek(adopted,0,SEEK_SET)!=0 ||
       fwrite(&d,1,1,adopted)!=1 || ftell(adopted)!=4 || fclose(adopted)!=0)return 15;
    if(cxc_native_descriptor::flags(duplicated)!=-9)return 16;
    if(fdopen(-1,"r")!=nullptr || *cx_errno_location()!=CX_EBADF)return 17;
    if(fileno(nullptr)!=-1 || *cx_errno_location()!=CX_EBADF)return 18;
    original=fopen("owned.bin","rb");
    if(!original || fread(got,1,5,original)!=4 || got[0]!='A'||got[1]!='B'||
       got[2]!='C'||got[3]!='D'||!feof(original)||ferror(original)||fclose(original)!=0)return 19;
    return 42;
}
