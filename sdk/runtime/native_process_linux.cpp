// SPDX-License-Identifier: Apache-2.0
#include "kernel.hpp"
#include "native_pinned_exec_linux.hpp"
namespace {
#include "native_descriptor_linux.hpp"
}
#include "include/cx/linux_wait_status.hpp"
#include "include/cx/native_process_linux.hpp"

namespace {
constexpr int invalid=-22, child_missing=-10;
constexpr std::size_t max_args=4096,max_environment=4096,max_arg_extent=131072,max_argv_extent=2*1024*1024;
bool valid_arguments(const char* const* argv,const std::size_t* extents,std::size_t count) noexcept {
    if(!argv||!extents||!count||count>max_args||argv[count])return false;
    std::size_t total=0;
    for(std::size_t n=0;n<count;++n) {
        const char* arg=argv[n];const std::size_t extent=extents[n];
        if(!arg||!extent||extent>max_arg_extent||extent>max_argv_extent-total||
           (n==0&&(extent<2||extent>4096))||arg[extent-1]!=0)return false;
        for(std::size_t i=0;i<extent-1;++i)if(!arg[i])return false;
        total+=extent;
    }
    return true;
}
bool valid_environment(const char* const* environment,std::size_t count) noexcept {
    if(!environment||count>max_environment||environment[count])return false;
    for(std::size_t i=0;i<count;++i)if(!environment[i])return false;
    return true;
}
}
namespace cx::native {
int run_interpreter_component(const char* const* argv,const std::size_t* extents,std::size_t count,
                              const char* const* environment,std::size_t environment_count,
                              int& exit_status,ComponentLaunchStage& phase) noexcept {
    phase=ComponentLaunchStage::validation;
    if(!valid_arguments(argv,extents,count)||!valid_environment(environment,environment_count))return invalid;
    phase=ComponentLaunchStage::executable;
    const long file=cxc_native_exec::open_pinned(-100,argv[0]);
    if(file<0)return cxc_native_descriptor::checked_descriptor_result(file);
    phase=ComponentLaunchStage::fork;
    const long pid=kernel(57);
    if(pid==0) {
        // All pointer arrays already exist before fork. Child does not
        // allocate, touch inherited FILE state, mutate environment or log.
        (void)cxc_native_exec::execute_pinned(file,argv,environment);
        (void)kernel(60,127);
        for(;;){}
    }
    (void)kernel(3,file); // close exactly once; no retry on Linux
    if(pid<0)return cxc_native_descriptor::checked_descriptor_result(pid);
    phase=ComponentLaunchStage::wait;
    int status=0;long waited;
    do { waited=kernel(61,pid,reinterpret_cast<long>(&status),0,0); } while(waited==-4);
    if(waited<0)return cxc_native_descriptor::checked_descriptor_result(waited);
    if(waited!=pid)return child_missing;
    exit_status=cx::rt::decode_linux_wait_status(status);
    phase=ComponentLaunchStage::finished;
    return 0;
}
}

#include "include/cx/native_formal_process_linux.hpp"

namespace {
bool canonical_absolute_path(const char* path,std::size_t extent) noexcept {
    if(!path||extent<3||extent>4096||path[0]!='/'||path[extent-1]!=0)return false;
    std::size_t start=1;
    for(std::size_t i=1;i<extent;++i){
        if(path[i]==0&&i!=extent-1)return false;
        if(path[i]!='/'&&path[i]!=0)continue;
        const auto length=i-start;
        if(!length||(length==1&&path[start]=='.')||
           (length==2&&path[start]=='.'&&path[start+1]=='.'))return false;
        start=i+1;
    }
    return true;
}
bool compiler_path(const char* path,std::size_t extent) noexcept {
    if(!canonical_absolute_path(path,extent)||extent<9)return false;
    constexpr char suffix[]="/bin/cxc";
    for(std::size_t i=0;i<8;++i)if(path[extent-9+i]!=suffix[i])return false;
    return true;
}
// Formal-only executable-kind admission. The actual CP117 maintenance
// producer is a Linux x64 dynamic PIE. This is a bounded executable
// shape check, not a generic ELF loader or a certification of its code.
unsigned long little(const unsigned char* bytes,unsigned n) noexcept {
    unsigned long value=0;for(unsigned i=0;i<n;++i)value|=static_cast<unsigned long>(bytes[i])<<(8*i);
    return value;
}
bool bounded_read(long fd,unsigned long file_size,unsigned long at,unsigned char* out,unsigned long size) noexcept {
    if(at>file_size||size>file_size-at)return false;
    return kernel(17,fd,reinterpret_cast<long>(out),size,at)==static_cast<long>(size);
}
bool formal_pie(long fd,const cxc_native_exec::KernelStat& st,const unsigned char* elf) noexcept {
    if(st.size<64||elf[6]!=1||elf[7]!=3||little(elf+20,4)!=1||
       little(elf+52,2)!=64||little(elf+54,2)!=56)return false;
    const auto size=static_cast<unsigned long>(st.size);
    const auto phoff=little(elf+32,8),phnum=little(elf+56,2),entry=little(elf+24,8);
    if(!entry||phoff<64||!phnum||phnum>64||phoff>size||phnum*56>size-phoff)return false;
    bool entry_found=false,interp_found=false,dynamic_found=false,pie=false;
    for(unsigned long i=0;i<phnum;++i){
        unsigned char ph[56];
        if(!bounded_read(fd,size,phoff+i*56,ph,sizeof(ph)))return false;
        const auto type=little(ph,4),flags=little(ph+4,4),offset=little(ph+8,8);
        const auto vaddr=little(ph+16,8),filesz=little(ph+32,8),memsz=little(ph+40,8);
        if(offset>size||filesz>size-offset)return false;
        if(type==1){
            if((flags&3)==3||filesz>memsz)return false;
            if((flags&1)&&entry>=vaddr&&entry-vaddr<filesz)entry_found=true;
        }
        if(type==0x6474e551&&(flags&1))return false; // executable stack refused
        if(type==3){
            constexpr char loader[]="/lib64/ld-linux-x86-64.so.2";
            if(interp_found||filesz!=sizeof(loader))return false;
            unsigned char actual[sizeof(loader)];
            if(!bounded_read(fd,size,offset,actual,sizeof(actual)))return false;
            for(unsigned n=0;n<sizeof(loader);++n)if(actual[n]!=static_cast<unsigned char>(loader[n]))return false;
            interp_found=true;
        }
        if(type==2){
            if(dynamic_found||!filesz||filesz%16||filesz/16>4096)return false;
            dynamic_found=true;bool terminated=false,flags_found=false;
            for(unsigned long j=0;j<filesz/16;++j){
                unsigned char row[16];
                if(!bounded_read(fd,size,offset+j*16,row,sizeof(row)))return false;
                const auto tag=little(row,8),value=little(row+8,8);
                if(!tag){terminated=true;break;}
                if(tag==0x6ffffffb){
                    if(flags_found)return false;
                    flags_found=true;pie=(value&0x08000000)!=0;
                }
            }
            if(!terminated)return false;
        }
    }
    return entry_found&&interp_found&&dynamic_found&&pie;
}
long open_formal_pinned(const char* path) noexcept {
    cxc_native_exec::KernelStat st;unsigned char elf[64];
    const long fd=cxc_native_exec::open_pinned_header(-100,path,st,elf);
    if(fd<0)return fd;
    if(elf[17]==0&&(elf[16]==2||(elf[16]==3&&formal_pie(fd,st,elf))))return fd;
    (void)kernel(3,fd);return -8;
}
bool same_arg(const char* arg,std::size_t extent,const char* literal,std::size_t expected) noexcept {
    if(extent!=expected)return false;
    for(std::size_t n=0;n<extent;++n)if(arg[n]!=literal[n])return false;
    return true;
}
bool matches_directory_stat(const cxc_native_exec::KernelStat& info) noexcept {
    return (info.mode&0170000)==0040000&&(info.mode&07777)==0700&&
           static_cast<long>(info.uid)==kernel(107);
}
long directory_identity(int fd,const char* path,unsigned long device,unsigned long inode) noexcept {
    cxc_native_exec::KernelStat open_status,path_status;
    const long a=kernel(5,fd,reinterpret_cast<long>(&open_status));
    if(a<0)return a;
    const long b=kernel(262,-100,reinterpret_cast<long>(path),reinterpret_cast<long>(&path_status),0x100);
    if(b<0)return b;
    if(!matches_directory_stat(open_status)||!matches_directory_stat(path_status)||
       open_status.dev!=device||open_status.ino!=inode||path_status.dev!=device||path_status.ino!=inode)return invalid;
    return 0;
}
bool formal_argv(const char* const* argv,const std::size_t* extents,std::size_t count,
                 cx::native::FormalCompilerCapture role,const char* output) noexcept {
    using C=cx::native::FormalCompilerCapture;
    if(!valid_arguments(argv,extents,count)||!compiler_path(argv[0],extents[0]))return false;
    if(role==C::version)
        return count==4&&same_arg(argv[1],extents[1],"--backend=native",17)&&
               same_arg(argv[2],extents[2],"--version",10)&&same_arg(argv[3],extents[3],"--json",7);
    if(role==C::sdk){
        if(count!=10||!same_arg(argv[1],extents[1],"sdk",4)||!same_arg(argv[2],extents[2],"inspect",8)||
           !same_arg(argv[3],extents[3],"--root",7)||!same_arg(argv[5],extents[5],"--target",9)||
           !same_arg(argv[6],extents[6],"linux-x64",10)||!same_arg(argv[7],extents[7],"--json",7)||
           !same_arg(argv[8],extents[8],"--component",12)||!same_arg(argv[9],extents[9],"freestanding-runtime",21)||
           extents[4]!=extents[0]-8)return false;
        for(std::size_t i=0;i<extents[4]-1;++i)if(argv[4][i]!=argv[0][i])return false;
        return true;
    }
    if(role!=C::compiler||count<8||
       !same_arg(argv[1],extents[1],"--backend=native",17)||
       !same_arg(argv[2],extents[2],"--target=linux",15)||
       !same_arg(argv[3],extents[3],"--compile-device=cpu",21)||
       !same_arg(argv[count-2],extents[count-2],"-o",3))return false;
    std::size_t compile_at=count;
    for(std::size_t i=4;i<count-2;++i)if(same_arg(argv[i],extents[i],"-c",3)){
        if(compile_at!=count)return false;compile_at=i;
    }
    if(compile_at>=count-3)return false;
    // The transport does not duplicate the caller's compiler grammar, but
    // requires a compile-only role and a direct output leaf in its own dir.
    std::size_t length=0;
    while(output[length])++length;
    const auto extent=extents[count-1];const auto* object=argv[count-1];
    if(extent<=length+2||!canonical_absolute_path(object,extent))return false;
    for(std::size_t i=0;i<length;++i)if(object[i]!=output[i])return false;
    if(object[length]!='/')return false;
    for(std::size_t i=length+1;i<extent-1;++i)if(object[i]=='/')return false;
    return true;
}
struct FormalLaunchError { int kind; int error; };
static_assert(sizeof(FormalLaunchError)==8);
// Only the child writes this bounded record. Successful exec closes the
// CLOEXEC writer; actual exit status 127 then remains a normal child exit.
void launch_error(int fd,int kind,long error,int exit_code) noexcept {
    FormalLaunchError record{kind,cxc_native_descriptor::checked_descriptor_result(error)};
    long written;
    do{written=kernel(1,fd,reinterpret_cast<long>(&record),sizeof(record));}while(written==-4);
    (void)kernel(60,written==sizeof(record)?exit_code:125);
    for(;;){}
}
int open_formal_capture(int directory,const char* name) noexcept {
    constexpr long flags=1|0100|0200|0400000|02000000; // WRONLY|CREAT|EXCL|NOFOLLOW|CLOEXEC
    const long fd=kernel(257,directory,reinterpret_cast<long>(name),flags,0600);
    if(fd>=0&&fd<3){(void)kernel(3,fd);return invalid;}
    return cxc_native_descriptor::checked_descriptor_result(fd);
}
}
namespace cx::native {
FormalCompilerOutputDirectory::~FormalCompilerOutputDirectory() noexcept {
    if(descriptor_>=0){(void)kernel(3,descriptor_);descriptor_=-1;}
}
int create_formal_compiler_output(const char* path,std::size_t extent,FormalCompilerOutputDirectory& out) noexcept {
    if(out.descriptor_>=0||!canonical_absolute_path(path,extent))return invalid;
    for(std::size_t i=0;i<extent;++i)out.path_[i]=path[i];
    const long made=kernel(258,-100,reinterpret_cast<long>(out.path_),0700);
    if(made<0)return cxc_native_descriptor::checked_descriptor_result(made);
    cxc_native_exec::KernelStat created;
    const long inspected=kernel(262,-100,reinterpret_cast<long>(out.path_),reinterpret_cast<long>(&created),0x100);
    if(inspected<0)return cxc_native_descriptor::checked_descriptor_result(inspected);
    if(!matches_directory_stat(created))return invalid;
    constexpr long flags=0200000|0400000|02000000; // DIRECTORY|NOFOLLOW|CLOEXEC
    const long fd=kernel(257,-100,reinterpret_cast<long>(out.path_),flags,0);
    if(fd<0)return cxc_native_descriptor::checked_descriptor_result(fd);
    const long identity=directory_identity(static_cast<int>(fd),out.path_,created.dev,created.ino);
    if(fd<3||identity<0){(void)kernel(3,fd);return identity<0?cxc_native_descriptor::checked_descriptor_result(identity):invalid;}
    out.descriptor_=static_cast<int>(fd);out.device_=created.dev;out.inode_=created.ino;
    return 0;
}
int run_formal_compiler(const char* const* argv,const std::size_t* extents,std::size_t count,
                        FormalCompilerOutputDirectory& out,FormalCompilerCapture role,
                        int& exit_status,FormalCompilerLaunchStage& phase) noexcept {
    phase=FormalCompilerLaunchStage::validation;
    if(out.descriptor_<3||!formal_argv(argv,extents,count,role,out.path_))return invalid;
    long identity=directory_identity(out.descriptor_,out.path_,out.device_,out.inode_);
    if(identity<0)return cxc_native_descriptor::checked_descriptor_result(identity);
    phase=FormalCompilerLaunchStage::executable;
    const long executable=open_formal_pinned(argv[0]);
    if(executable<0)return cxc_native_descriptor::checked_descriptor_result(executable);
    phase=FormalCompilerLaunchStage::capture;
    const char* stdout_name=role==FormalCompilerCapture::version?"version.stdout":
                            role==FormalCompilerCapture::sdk?"sdk.stdout":"compiler.stdout";
    const char* stderr_name=role==FormalCompilerCapture::version?"version.stderr":
                            role==FormalCompilerCapture::sdk?"sdk.stderr":"compiler.stderr";
    const int stdout_fd=open_formal_capture(out.descriptor_,stdout_name);
    if(stdout_fd<0){(void)kernel(3,executable);return stdout_fd;}
    const int stderr_fd=open_formal_capture(out.descriptor_,stderr_name);
    if(stderr_fd<0){(void)kernel(3,stdout_fd);(void)kernel(3,executable);return stderr_fd;}
    // Fixed, clean, counted role environment; never read the parent envp.
    const char* environment[]={"LC_ALL=C","NO_COLOR=1",nullptr};
    // Small CLOEXEC launch-error channel, not a stdout/stderr pipe. A
    // child can publish at most eight bytes before exit, so waiting first
    // cannot block it on a full pipe. EOF after exec is distinct from 127.
    phase=FormalCompilerLaunchStage::launch_channel;
    int channel[2];
    const long pipe=kernel(293,reinterpret_cast<long>(channel),02000000);
    if(pipe<0){(void)kernel(3,stdout_fd);(void)kernel(3,stderr_fd);(void)kernel(3,executable);return cxc_native_descriptor::checked_descriptor_result(pipe);}
    if(channel[0]<3||channel[1]<3){
        (void)kernel(3,channel[0]);(void)kernel(3,channel[1]);
        (void)kernel(3,stdout_fd);(void)kernel(3,stderr_fd);(void)kernel(3,executable);return invalid;
    }
    phase=FormalCompilerLaunchStage::fork;
    const long pid=kernel(57);
    if(pid==0){
        (void)kernel(3,channel[0]);
        const int initial=cxc_native_descriptor::replace(stdout_fd,1);
        if(initial<0)launch_error(channel[1],1,initial,126);
        const int second=cxc_native_descriptor::replace(stderr_fd,2);
        if(second<0)launch_error(channel[1],1,second,126);
        (void)kernel(3,stdout_fd);(void)kernel(3,stderr_fd);
        const long executed=cxc_native_exec::execute_pinned(executable,argv,environment);
        launch_error(channel[1],2,executed,127);
    }
    (void)kernel(3,channel[1]);
    (void)kernel(3,stdout_fd);(void)kernel(3,stderr_fd);(void)kernel(3,executable);
    if(pid<0){(void)kernel(3,channel[0]);return cxc_native_descriptor::checked_descriptor_result(pid);}
    phase=FormalCompilerLaunchStage::wait;
    int status=0;long waited;
    do{waited=kernel(61,pid,reinterpret_cast<long>(&status),0,0);}while(waited==-4);
    if(waited<0||waited!=pid){
        (void)kernel(3,channel[0]);return waited<0?cxc_native_descriptor::checked_descriptor_result(waited):child_missing;
    }
    FormalLaunchError error;long got;
    do{got=kernel(0,channel[0],reinterpret_cast<long>(&error),sizeof(error));}while(got==-4);
    (void)kernel(3,channel[0]);
    identity=directory_identity(out.descriptor_,out.path_,out.device_,out.inode_);
    if(identity<0)return cxc_native_descriptor::checked_descriptor_result(identity);
    phase=FormalCompilerLaunchStage::launch_channel;
    if(got<0)return cxc_native_descriptor::checked_descriptor_result(got);
    if(got!=0){
        if(got!=sizeof(error)||error.error>=0||(error.kind!=1&&error.kind!=2))return invalid;
        phase=error.kind==1?FormalCompilerLaunchStage::redirect:FormalCompilerLaunchStage::exec;
        return error.error;
    }
    const int normalized=cx::rt::decode_linux_wait_status(status);
    // 125 without a launch record is ambiguous (channel-write failure or
    // actual child125). Fail closed, do not claim a normal compiler exit.
    if((status&0x7f)==0&&normalized==125)return invalid;
    exit_status=normalized;
    phase=(status&0x7f)?FormalCompilerLaunchStage::signaled:FormalCompilerLaunchStage::finished;
    return 0;
}
}
