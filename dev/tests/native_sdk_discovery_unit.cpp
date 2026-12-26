// SPDX-License-Identifier: Apache-2.0
#include "driver/native_sdk_discovery.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
namespace fs=std::filesystem;
using driver::NativeSdkDiscovery;
const std::string manifest=R"({"schema":"cxc.sdk.v1","profile":"native-minimal","version":"0.1.0","host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc","sysroot":"sysroot","files":{"bin/cxc":{"kind":"native-driver"}}})";
unsigned passed=0;
void require(bool yes,const char* name)
{
    if(!yes)throw std::runtime_error(name);
    ++passed;std::cout<<name<<" PASS\n";
}
void write(const fs::path& path,const std::string& value)
{
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(value.data(),value.size());
    if(!out)throw std::runtime_error("fixture write");
}
std::string replace(std::string value,const std::string& from,const std::string& to)
{
    const auto pos=value.find(from);
    if(pos==std::string::npos)throw std::runtime_error("fixture replace");
    value.replace(pos,from.size(),to);
    return value;
}
struct Arena
{
    fs::path path;
    explicit Arena(const fs::path& base)
    {
        const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
        for(unsigned i=0;i<64;++i) {
            auto candidate=base/("native-sdk-discovery-"+std::to_string(stamp)+"-"+std::to_string(i));
            std::error_code error;
            if(fs::create_directory(candidate,error)) {path=std::move(candidate);return;}
        }
        throw std::runtime_error("cannot create controlled fixture directory");
    }
    ~Arena(){if(!path.empty()){std::error_code error;fs::remove_all(path,error);}}
};
struct Fixture
{
    fs::path root, meta, driver, sysroot;
    explicit Fixture(const fs::path& arena):root(arena/"SDK 空格"),
        meta(root/"share/cxc/sdk.json"),driver(root/"bin/cxc"),sysroot(root/"sysroot")
    {
        fs::create_directories(meta.parent_path());
        fs::create_directories(driver.parent_path());
        fs::create_directory(sysroot);
        const auto current=fs::read_symlink("/proc/self/exe");
        fs::create_hard_link(current,driver);
        write(meta,manifest);
    }
    NativeSdkDiscovery discover(const std::string& path="",const std::string& version="0.1.0") const
    {
        return ::driver::discover_native_sdk(path.empty()?root.string():path,version);
    }
    void rejected(const char* name,const std::string& needle,const std::string& path="",const std::string& version="0.1.0") const
    {
        const auto out=discover(path,version);
        if(out.error.find(needle)==std::string::npos)std::cerr<<name<<": "<<out.error<<"\n";
        require(!out.accepted() && out.root.empty() && out.driver.empty() && out.sysroot.empty() &&
            out.manifest.empty() && out.error.find(needle)!=std::string::npos,name);
    }
    void manifest_rejected(const char* name,const std::string& value,const std::string& needle)
    {
        write(meta,value);rejected(name,needle);write(meta,manifest);
    }
};
}
int main(int argc,char** argv)
{
    if(argc!=2)return 2;
    try {
        Arena arena(fs::absolute(argv[1]));
        Fixture f(arena.path);
        const auto good=f.discover();
        require(good.accepted() && good.root==f.root.string() && good.manifest==f.meta.string() &&
            good.driver==f.driver.string() && good.sysroot==f.sysroot.string() &&
            good.manifest_bytes==manifest.size() && good.driver_bytes==64 &&
            good.path_probes>0 && !good.headers_dir && !good.libraries_dir,"actual-same-file-minimal");
        // Undeclared future directories must not even be traversed.
        fs::create_directory_symlink(arena.path,f.sysroot/"include");
        fs::create_directory_symlink(arena.path,f.sysroot/"lib");
        const auto deferred=f.discover();
        require(deferred.accepted() && deferred.path_probes==good.path_probes &&
            !deferred.headers_dir && !deferred.libraries_dir,"deferred-material-not-probed");
        fs::remove(f.sysroot/"include");fs::remove(f.sysroot/"lib");
        const auto escaped=replace(manifest,"\"schema\"","\"sch\\u0065ma\"");
        write(f.meta,escaped);
        const auto escaped_ok=f.discover();
        require(escaped_ok.accepted() && escaped_ok.manifest_bytes==escaped.size() &&
            escaped_ok.driver_bytes==64,"json-ascii-escape-identity");
        write(f.meta,manifest);
        f.rejected("relative-root","absolute normalized","relative");
        f.rejected("dot-root","absolute normalized",f.root.string()+"/.");
        f.rejected("dotdot-root","absolute normalized",f.root.string()+"/../SDK 空格");
        f.rejected("trailing-separator","absolute normalized",f.root.string()+"/");
        f.rejected("duplicate-separator","absolute normalized",arena.path.string()+"//SDK 空格");
        f.rejected("filesystem-root","absolute normalized","/");
        f.rejected("embedded-nul-root","absolute normalized",f.root.string()+std::string("\0x",2));
        f.rejected("missing-root","unavailable", (arena.path/"missing").string());
        const auto alias=arena.path/"root-link";
        fs::create_directory_symlink(f.root,alias);
        f.rejected("root-link","linked or non-directory",alias.string());
        const auto nested=arena.path/"parent-link";
        fs::create_directory_symlink(arena.path,nested);
        f.rejected("root-ancestor-link","linked or non-directory",(nested/f.root.filename()).string());
        f.rejected("version-mismatch","version mismatch","","0.2.0");
        f.manifest_rejected("schema-mismatch",replace(manifest,"cxc.sdk.v1","unknown"),"schema mismatch");
        f.manifest_rejected("profile-mismatch",replace(manifest,"native-minimal","hosted"),"profile mismatch");
        f.manifest_rejected("host-mismatch",replace(manifest,"\"linux\"","\"windows\""),"host mismatch");
        f.manifest_rejected("triple-mismatch",replace(manifest,"x86_64-pc-linux-gnu","aarch64-pc-linux-gnu"),"triple mismatch");
        f.manifest_rejected("frontend-escape",replace(manifest,"\"frontend\":\"bin/cxc\"","\"frontend\":\"../cxc\""),"frontend mismatch");
        f.manifest_rejected("sysroot-escape",replace(manifest,"\"sysroot\":\"sysroot\"","\"sysroot\":\"../outside\""),"sysroot mismatch");
        f.manifest_rejected("wrong-component-kind",replace(manifest,"native-driver","hosted-driver"),"component kind mismatch");
        f.manifest_rejected("missing-component",replace(manifest,"\"bin/cxc\":{\"kind\":\"native-driver\"}",""),"component is missing");
        f.manifest_rejected("unexpected-component",replace(manifest,"\"bin/cxc\":","\"bin/gcc\":"),"exactly bin/cxc");
        f.manifest_rejected("duplicate-fields",replace(manifest,"\"version\":\"0.1.0\"","\"version\":\"0.1.0\",\"version\":\"0.1.0\""),"duplicate native SDK manifest field");
        f.manifest_rejected("escaped-duplicate-field",replace(manifest,"\"version\":\"0.1.0\"","\"version\":\"0.1.0\",\"\\u0076ersion\":\"0.1.0\""),"duplicate native SDK manifest field");
        f.manifest_rejected("extra-field",manifest.substr(0,manifest.size()-1)+",\"availability\":true}","unexpected native SDK manifest field");
        f.manifest_rejected("missing-field",replace(manifest,"\"host\":\"linux\",",""),"missing a required field");
        f.manifest_rejected("nonstring-value",replace(manifest,"\"host\":\"linux\"","\"host\":true"),"not a valid minimal JSON object");
        f.manifest_rejected("trailing-json",manifest+"{}","trailing content");
        f.manifest_rejected("malformed-json",manifest.substr(0,manifest.size()-1),"not a valid minimal JSON object");
        f.manifest_rejected("manifest-size-bound",std::string(16385,' '),"bounded size");
        fs::rename(f.meta,arena.path/"manifest-outside");
        f.rejected("missing-manifest","manifest share/cxc/sdk.json is missing");
        fs::create_symlink(arena.path/"manifest-outside",f.meta);
        f.rejected("manifest-symlink","manifest share/cxc/sdk.json is missing");
        fs::remove(f.meta);fs::create_directory(f.meta);
        f.rejected("manifest-directory","manifest share/cxc/sdk.json is missing");
        fs::remove(f.meta);fs::rename(arena.path/"manifest-outside",f.meta);
        fs::rename(f.root/"share",arena.path/"share-outside");
        fs::create_directory_symlink(arena.path/"share-outside",f.root/"share");
        f.rejected("manifest-ancestor-symlink","share is unavailable or linked");
        fs::remove(f.root/"share");fs::rename(arena.path/"share-outside",f.root/"share");
        fs::rename(f.driver,arena.path/"real-driver");
        f.rejected("missing-driver","bin/cxc is missing");
        fs::create_symlink(arena.path/"real-driver",f.driver);
        f.rejected("driver-symlink","bin/cxc is missing");
        fs::remove(f.driver);
        write(f.driver,"ordinary non-ELF bytes");
        f.rejected("driver-not-executable","regular executable");
        fs::permissions(f.driver,fs::perms::owner_exec,fs::perm_options::add);
        f.rejected("driver-wrong-file-type","not a Linux x86-64 ELF64 executable");
        fs::remove(f.driver);
        fs::copy_file(arena.path/"real-driver",f.driver);
        f.rejected("driver-different-inode","not the running CXC executable");
        fs::remove(f.driver);fs::rename(arena.path/"real-driver",f.driver);
        fs::remove(f.sysroot);
        f.rejected("missing-sysroot","sysroot is missing");
        fs::create_directory_symlink(arena.path,f.sysroot);
        f.rejected("sysroot-symlink","sysroot is missing");
        fs::remove(f.sysroot);write(f.sysroot,"not a directory");
        f.rejected("sysroot-file","sysroot is missing");
        fs::remove(f.sysroot);fs::create_directory(f.sysroot);
        const auto recovered=f.discover();
        require(recovered.accepted() && recovered.manifest_bytes==good.manifest_bytes &&
            recovered.driver_bytes==64 && recovered.path_probes==good.path_probes,"valid-recovery");
        std::cout<<"NATIVE_SDK_DISCOVERY_UNIT_PASS cases="<<passed<<" manifestBytes="<<good.manifest_bytes
            <<" driverBytes="<<good.driver_bytes<<" pathProbes="<<good.path_probes<<'\n';
    } catch(const std::exception& e) {std::cerr<<e.what()<<" FAILED\n";return 1;}
}
