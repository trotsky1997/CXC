// SPDX-License-Identifier: Apache-2.0
#include "driver/native_sdk_discovery.h"
#include "driver/native_sdk_manifest_budget.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
namespace fs=std::filesystem;
using driver::NativeSdkDiscovery;
const std::string old_manifest=R"({"schema":"cxc.sdk.v1","profile":"native-minimal","version":"0.1.0","host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc","sysroot":"sysroot","files":{"bin/cxc":{"kind":"native-driver"}}})";
std::string current_manifest()
{
    std::string out=old_manifest.substr(0,old_manifest.size()-2);
    for(const char* name:driver::kNativeSdkHeaderNames)
        out+=",\"sysroot/usr/include/"+std::string(name)+"\":{\"kind\":\"native-header\"}";
    out+=",\"sysroot/usr/lib/libcxrt-minimal.a\":{\"kind\":\"native-runtime-archive\"}}}";
    return out;
}
const std::string manifest=current_manifest();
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
    fs::path root, meta, driver, sysroot, include, runtime;
    Fixture(const fs::path& arena,const fs::path& installed):root(arena/"SDK 空格"),
        meta(root/"share/cxc/sdk.json"),driver(root/"bin/cxc"),sysroot(root/"sysroot"),
        include(sysroot/"usr/include"),runtime(sysroot/"usr/lib/libcxrt-minimal.a")
    {
        fs::create_directories(meta.parent_path());
        fs::create_directories(driver.parent_path());
        fs::create_directories(include);
        fs::create_directories(runtime.parent_path());
        for(const char* name: ::driver::kNativeSdkHeaderNames)
            fs::copy_file(installed/"sysroot/usr/include"/name,include/name);
        fs::copy_file(installed/"sysroot/usr/lib/libcxrt-minimal.a",runtime);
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
            out.manifest.empty() && out.include_dir.empty() && out.runtime_archive.empty() &&
            out.error.find(needle)!=std::string::npos,name);
    }
    void manifest_rejected(const char* name,const std::string& value,const std::string& needle)
    {
        write(meta,value);rejected(name,needle);write(meta,manifest);
    }
};
}
int main(int argc,char** argv)
{
    if(argc!=3)return 2;
    try {
        Arena arena(fs::absolute(argv[1]));
        Fixture f(arena.path,fs::absolute(argv[2]));
        const auto good=f.discover();
        require(good.accepted() && good.root==f.root.string() && good.manifest==f.meta.string() &&
            good.driver==f.driver.string() && good.sysroot==f.sysroot.string() &&
            good.manifest_bytes==manifest.size() && good.driver_bytes==64 &&
            good.path_probes>0 && good.headers_dir && good.libraries_dir &&
            good.include_dir==f.include.string() && good.runtime_archive==f.runtime.string() &&
            good.header_files==driver::kNativeSdkHeaderCount && good.archive_members==2 && good.archive_bytes==fs::file_size(f.runtime) &&
            good.header_bytes==0 && good.header_inputs.empty() && good.archive_image.empty(),
            "actual-same-file-minimal");
        const auto consumed=driver::discover_native_sdk(f.root.string(),"0.1.0",true);
        uint64_t expected_header_bytes=0;
        bool exact_headers=consumed.header_inputs.size()==driver::kNativeSdkHeaderCount;
        if(exact_headers)for(size_t i=0;i<driver::kNativeSdkHeaderCount;++i) {
            const auto path=f.include/driver::kNativeSdkHeaderNames[i];
            std::ifstream file(path,std::ios::binary);
            const std::string actual((std::istreambuf_iterator<char>(file)),{});
            const auto& header=consumed.header_inputs[i];
            exact_headers=exact_headers && header.path==path.string() && header.text==actual && header.inode!=0;
            expected_header_bytes+=actual.size();
        }
        require(consumed.accepted() && exact_headers && consumed.header_bytes==expected_header_bytes &&
            consumed.archive_image.size()==consumed.archive_bytes &&
            consumed.path_probes==good.path_probes+driver::kNativeSdkHeaderCount,
            "pinned-consume-exact-header-and-archive-inputs");
        // The consumed bytes are owned by the result, not a future path
        // reader. Mutate only the fixture's own header, then restore it.
        const auto first=f.include/driver::kNativeSdkHeaderNames[0];
        const auto before=consumed.header_inputs.front().text;
        write(first,"fixture-owned changed text");
        require(consumed.header_inputs.front().text==before,"consumed-header-snapshot-retained");
        write(first,before);
        // Unrequested descendants must not even be traversed.
        fs::create_directory_symlink(arena.path,f.sysroot/"include");
        fs::create_directory_symlink(arena.path,f.sysroot/"lib");
        const auto deferred=f.discover();
        require(deferred.accepted() && deferred.path_probes==good.path_probes &&
            deferred.headers_dir && deferred.libraries_dir,"unrequested-material-not-probed");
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
        f.manifest_rejected("old-driver-only-profile",old_manifest,"files are missing required components");
        f.manifest_rejected("header-kind-mismatch",replace(manifest,"native-header","hosted-header"),"component kind mismatch");
        f.manifest_rejected("missing-component",replace(manifest,"\"bin/cxc\":{\"kind\":\"native-driver\"},",""),"files are missing required components");
        f.manifest_rejected("unexpected-component",replace(manifest,"\"bin/cxc\":","\"bin/gcc\":"),"unexpected native SDK component path");
        f.manifest_rejected("duplicate-fields",replace(manifest,"\"version\":\"0.1.0\"","\"version\":\"0.1.0\",\"version\":\"0.1.0\""),"duplicate native SDK manifest field");
        f.manifest_rejected("escaped-duplicate-field",replace(manifest,"\"version\":\"0.1.0\"","\"version\":\"0.1.0\",\"\\u0076ersion\":\"0.1.0\""),"duplicate native SDK manifest field");
        f.manifest_rejected("extra-field",manifest.substr(0,manifest.size()-1)+",\"availability\":true}","unexpected native SDK manifest field");
        f.manifest_rejected("missing-field",replace(manifest,"\"host\":\"linux\",",""),"missing a required field");
        f.manifest_rejected("nonstring-value",replace(manifest,"\"host\":\"linux\"","\"host\":true"),"not a valid minimal JSON object");
        f.manifest_rejected("trailing-json",manifest+"{}","trailing content");
        f.manifest_rejected("malformed-json",manifest.substr(0,manifest.size()-1),"not a valid minimal JSON object");
        const auto at_limit=manifest+std::string(driver::kNativeSdkManifestLimit-manifest.size(),' ');
        write(f.meta,at_limit);
        const auto limit_ok=f.discover();
        require(limit_ok.accepted() && limit_ok.manifest_bytes==driver::kNativeSdkManifestLimit,"manifest-at-limit");
        f.manifest_rejected("manifest-size-bound",at_limit+" ","bounded size");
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
        fs::rename(f.sysroot,arena.path/"saved-sysroot");
        f.rejected("missing-sysroot","sysroot is missing");
        fs::create_directory_symlink(arena.path,f.sysroot);
        f.rejected("sysroot-symlink","sysroot is missing");
        fs::remove(f.sysroot);write(f.sysroot,"not a directory");
        f.rejected("sysroot-file","sysroot is missing");
        fs::remove(f.sysroot);fs::rename(arena.path/"saved-sysroot",f.sysroot);
        const auto header=f.include/"cstdint";
        const auto saved_header=arena.path/"saved-header";
        fs::rename(header,saved_header);
        f.rejected("header-missing","bounded regular file: cstdint");
        fs::create_symlink(saved_header,header);
        f.rejected("header-symlink","bounded regular file: cstdint");
        fs::remove(header);fs::create_directory(header);
        f.rejected("header-directory","bounded regular file: cstdint");
        fs::remove(header);write(header,"");
        f.rejected("header-empty","bounded regular file: cstdint");
        write(header,std::string(65537,' '));
        f.rejected("header-oversize","bounded regular file: cstdint");
        fs::remove(header);fs::rename(saved_header,header);
        fs::rename(f.include,arena.path/"saved-include");
        fs::create_directory_symlink(arena.path/"saved-include",f.include);
        f.rejected("include-directory-link","include directory is missing");
        fs::remove(f.include);fs::rename(arena.path/"saved-include",f.include);
        fs::rename(f.runtime,arena.path/"saved-runtime");
        f.rejected("runtime-missing","runtime archive is missing");
        fs::create_symlink(arena.path/"saved-runtime",f.runtime);
        f.rejected("runtime-link","runtime archive is missing");
        fs::remove(f.runtime);fs::rename(arena.path/"saved-runtime",f.runtime);
        const auto recovered=f.discover();
        require(recovered.accepted() && recovered.manifest_bytes==good.manifest_bytes &&
            recovered.driver_bytes==64 && recovered.path_probes==good.path_probes &&
            recovered.archive_bytes==good.archive_bytes && recovered.header_files==driver::kNativeSdkHeaderCount &&
            recovered.archive_members==2,"valid-recovery");
        std::cout<<"NATIVE_SDK_DISCOVERY_UNIT_PASS cases="<<passed<<" manifestBytes="<<good.manifest_bytes
            <<" driverBytes="<<good.driver_bytes<<" pathProbes="<<good.path_probes
            <<" headerFiles="<<good.header_files<<" archiveBytes="<<good.archive_bytes
            <<" archiveMembers="<<good.archive_members<<'\n';
    } catch(const std::exception& e) {std::cerr<<e.what()<<" FAILED\n";return 1;}
}
