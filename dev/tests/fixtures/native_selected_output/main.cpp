// SPDX-License-Identifier: Apache-2.0
#include <cx/native_output.hpp>
// Test-local descriptor operations on this task-owned process only.
namespace cxc_native_descriptor {
static long call(long number,long a,long b=0,long c=0) noexcept {
    long r;
    asm volatile("syscall":"=a"(r):"a"(number),"D"(a),"S"(b),"d"(c):"rcx","r11","cc","memory");
    return r;
}
static int duplicate_cloexec(int fd) noexcept { return static_cast<int>(call(72,fd,1030,3)); }
static int replace(int from,int to) noexcept { return static_cast<int>(call(33,from,to)); }
static int close_owned(int& fd) noexcept {
    int old=fd; fd=-1; return static_cast<int>(call(3,old));
}
}

int main() {
    using namespace cx::native;
    OutputStream& out=standard_output();
    OutputStream& err=standard_error();
    out.text("pre-out\n");
    err.text("pre-err\n");
    if(::fputs("pre-c-out\n",stdout)==EOF || !flush_standard_output())return 1;
    FILE* target_out=::fopen("redirect-out.bin","w+b");
    FILE* target_err=::fopen("redirect-err.bin","w+b");
    if(!target_out||!target_err)return 2;
    int saved_out=cxc_native_descriptor::duplicate_cloexec(1);
    int saved_err=cxc_native_descriptor::duplicate_cloexec(2);
    if(saved_out<3||saved_err<3)return 3;
    if(cxc_native_descriptor::replace(fileno(target_out),1)!=1)return 4;
    if(cxc_native_descriptor::replace(fileno(target_err),2)!=2) {
        (void)cxc_native_descriptor::replace(saved_out,1);return 5;
    }

    out.text("value:").signed_decimal(-2147483647LL-1).character(',')
       .unsigned_decimal(4294967295ULL).character(',')
       .signed_decimal(-9223372036854775807LL-1).character(',')
       .unsigned_decimal(18446744073709551615ULL).character('\n');
    const char bytes[3]={'A','\0','B'};
    out.text("bytes:").write(bytes,3).character('\n').text("bool:")
       .boolean(true).character(',').boolean(false).character('\n');
    err.text("diag:").signed_decimal(42).character('\n');
    if(::fputs("c-out\n",stdout)==EOF||::fputs("c-err\n",stderr)==EOF||
       !flush_standard_output())return 6;

    if(cxc_native_descriptor::replace(saved_out,1)!=1 ||
       cxc_native_descriptor::replace(saved_err,2)!=2)return 7;
    if(cxc_native_descriptor::close_owned(saved_out)!=0 || saved_out!=-1 ||
       cxc_native_descriptor::close_owned(saved_err)!=0 || saved_err!=-1)return 8;
    if(::fclose(target_out)!=0||::fclose(target_err)!=0)return 9;
    out.text("post-out\n");
    err.text("post-err\n");
    if(!flush_standard_output())return 10;

    FILE* read_only=::fopen("redirect-out.bin","rb");
    if(!read_only)return 11;
    bool failed=false;
    {
        OutputStream borrowed(read_only);
        borrowed.text("must not write").character('!').flush();
        failed=!borrowed.good()&&borrowed.status()==OutputStatus::io_error;
    }
    if(!failed||::fclose(read_only)!=0)return 12;
    FILE* untouched=::fopen("untouched.bin","w+b");
    if(!untouched)return 13;
    {
        OutputStream borrowed(untouched);
        borrowed.write(nullptr,0);
        if(!borrowed.good())return 14;
        borrowed.write(nullptr,1).text("must not write").flush();
        if(borrowed.good()||borrowed.status()!=OutputStatus::invalid_input)return 15;
    }
    if(::fclose(untouched)!=0)return 16;
    return 42;
}
