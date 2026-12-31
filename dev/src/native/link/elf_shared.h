// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace native {
struct ExecutableLayout;
namespace link {

// Public C allocation functions have a common ownership domain. A
// Linux shared link imports the used subset from one x86-64 glibc.
struct HeapFunction {
    const char* name;
    const char* version;
};
inline constexpr HeapFunction kSystemHeap[] = {
    {"malloc", "GLIBC_2.2.5"}, {"free", "GLIBC_2.2.5"},
    {"calloc", "GLIBC_2.2.5"}, {"realloc", "GLIBC_2.2.5"},
    {"aligned_alloc", "GLIBC_2.16"}
};

// Explicit ELF64 Linux shared inputs. Library selection never searches the
// build host, runs a helper or opens a library in the compiler process.
struct SharedInputs {
    std::vector<std::string> libraries;
    std::string runtime_path;
};
struct SharedProvider {
    std::string path, soname, sha256;
    uint64_t bytes=0, exports=0;
};
struct SharedFunction {
    std::string name, version;
    uint32_t provider=0;
};
struct SharedReport {
    std::vector<SharedProvider> providers;
    std::vector<SharedFunction> functions;
    std::string runtime_path;
    bool readback=false;
};

class ElfSharedImage {
public:
    explicit ElfSharedImage(SharedReport& report) : report_(report) {}
    bool read(const SharedInputs& inputs,std::string& error);
    bool active() const {return !report_.providers.empty();}
    bool bind(const std::string& name,uint64_t& offset);
    uint64_t stub(uint64_t index) const {return stubs_+index*8;}
    bool place(std::vector<uint8_t>& code,std::vector<uint8_t>& data,uint64_t limit,std::string& error);
    bool resolve(ExecutableLayout& layout,std::vector<uint8_t>& code,std::vector<uint8_t>& data,std::string& error);
    bool verify(const std::string& path,const ExecutableLayout& layout,const std::vector<uint8_t>& code,
                const std::vector<uint8_t>& data,std::string& error);

private:
    struct Definition {uint32_t provider;std::string version;};
    SharedReport& report_;
    std::map<std::string,Definition> definitions_;
    uint64_t stubs_=0,protected_start_=0,got_=0,dynamic_=0,dynamic_size_=0,end_=0;
    std::vector<uint64_t> pointers_;
    bool read_provider(const std::string& path,uint64_t budget,std::string& error);
};
}
}
