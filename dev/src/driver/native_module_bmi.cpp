// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_bmi.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <unordered_set>

namespace driver {
namespace {
constexpr char magic[]="CXCBMI17";
constexpr uint32_t version=1, linux_x64_sysv=1;
constexpr uint32_t string_limit=4096,parameter_limit=64;
bool id(const std::string& s) {
    auto alpha=[](unsigned char x){return (x>='a'&&x<='z')||(x>='A'&&x<='Z')||x=='_';};
    if(s.empty()||s.size()>string_limit||!alpha(s[0])||s.front()=='_'||s.find("__")!=std::string::npos)return false;
    for(unsigned char x:s)if(!alpha(x)&&!(x>='0'&&x<='9'))return false;
    return true;
}
bool source_name(const std::string& s) {
    return !s.empty() && s.size()<=string_limit &&
        std::none_of(s.begin(),s.end(),[](unsigned char x){return x<32||x==127;});
}
bool edition(uint32_t n) {return n==20||n==23||n==26||n==29;}
bool record_ok(const NativeModuleBmiRecord& r){
    if(!id(r.name)||r.name=="main"||r.name!=r.symbol||!source_name(r.file)||!r.line||!r.column||
        r.result>3||r.parameters.size()>parameter_limit)return false;
    return std::all_of(r.parameters.begin(),r.parameters.end(),[](uint8_t t){return t>=1&&t<=3;});
}
bool header_ok(const NativeModuleBmi& b,uint32_t count) {
    return native_module_name(b.module)&&edition(b.edition)&&count>0&&count<=kNativeModuleBmiRecordLimit&&
        b.private_functions<=kNativeModuleBmiRecordLimit-count&&b.typed_declarations==count+b.private_functions;
}
struct Writer {
    std::vector<uint8_t> v;
    bool good=true;
    void byte(uint8_t x){if(v.size()==kNativeModuleBmiByteLimit){good=false;return;}v.push_back(x);}
    void word(uint32_t x){for(unsigned i=0;i<4;++i)byte(uint8_t(x>>(8*i)));}
    void string(const std::string& s){word(static_cast<uint32_t>(s.size()));for(unsigned char x:s)byte(x);}
};
struct Reader {
    const std::vector<uint8_t>& v;size_t pos=0;bool good=true;
    uint8_t byte(){if(pos>=v.size()){good=false;return 0;}return v[pos++];}
    uint32_t word(){uint32_t n=0;for(unsigned i=0;i<4;++i)n|=uint32_t(byte())<<(8*i);return n;}
    std::string string(){
        const auto n=word();
        if(!good||n>string_limit||n>v.size()-pos){good=false;return {};}
        std::string s(reinterpret_cast<const char*>(v.data()+pos),n);pos+=n;return s;
    }
};
void quoted(std::ostream& o,const std::string& s) {
    const char* digits="0123456789abcdef";
    o.put('"');
    for(unsigned char c:s){
        if(c=='"'||c=='\\')o.put('\\'),o.put(char(c));
        else if(c<32)o<<"\\u00"<<digits[c>>4]<<digits[c&15];
        else o.put(char(c));
    }
    o.put('"');
}
const char* type(uint8_t t){const char* names[]={"void","i32","u32","bool"};return t<=3?names[t]:"invalid";}
}
bool native_module_name(const std::string& s) {
    if(s.empty()||s.size()>string_limit)return false;
    size_t first=0;
    for(;;){auto dot=s.find('.',first);auto part=s.substr(first,dot-first);
        if(!id(part)||part=="module"||part=="import")return false;
        if(first==0&&part.starts_with("std")&&
           std::all_of(part.begin()+3,part.end(),[](char c){return c>='0'&&c<='9';}))return false;
        if(dot==std::string::npos)return true;
        first=dot+1;}
}
bool encode_native_module_bmi(const NativeModuleBmi& b,std::vector<uint8_t>& image,NativeModuleBmiWork& work,std::string& error) {
    image.clear();work={};error.clear();
    if(b.exports.size()>kNativeModuleBmiRecordLimit||!header_ok(b,static_cast<uint32_t>(b.exports.size()))){
        error="invalid native module BMI header";return false;}
    Writer w;for(unsigned i=0;i<8;++i)w.byte(magic[i]);
    w.word(version);w.word(linux_x64_sysv);w.word(b.edition);w.word(b.typed_declarations);w.word(b.private_functions);
    w.word(static_cast<uint32_t>(b.exports.size()));w.string(b.module);
    std::unordered_set<std::string> names;
    for(const auto& r:b.exports){
        if(!record_ok(r)||!names.insert(r.name).second){error="invalid or duplicate native module BMI export";return false;}
        w.string(r.name);w.string(r.symbol);w.string(r.file);w.word(r.line);w.word(r.column);
        w.byte(r.result);w.byte(r.is_noexcept?1:0);w.word(static_cast<uint32_t>(r.parameters.size()));
        for(auto t:r.parameters)w.byte(t);
        if(!w.good){error="native module BMI byte budget exceeded";return false;}
        ++work.records;
    }
    work.bytes=w.v.size();image=std::move(w.v);return true;
}
bool decode_native_module_bmi(const std::vector<uint8_t>& image,NativeModuleBmi& result,NativeModuleBmiWork& work,std::string& error) {
    result={};work={};error.clear();
    if(image.size()>kNativeModuleBmiByteLimit||image.size()<36){error="invalid native module BMI byte extent";return false;}
    Reader r{image};
    for(unsigned i=0;i<8;++i)if(r.byte()!=uint8_t(magic[i])){error="invalid native module BMI magic";return false;}
    if(r.word()!=version){error="unsupported native module BMI version";return false;}
    if(r.word()!=linux_x64_sysv){error="unsupported native module BMI target";return false;}
    NativeModuleBmi b;b.edition=r.word();b.typed_declarations=r.word();b.private_functions=r.word();
    const uint32_t count=r.word();b.module=r.string();
    if(!r.good||!header_ok(b,count)){error="invalid native module BMI header";return false;}
    b.exports.reserve(count);
    std::unordered_set<std::string> names;
    for(uint32_t i=0;i<count;++i){
        NativeModuleBmiRecord x;x.name=r.string();x.symbol=r.string();x.file=r.string();
        x.line=r.word();x.column=r.word();x.result=r.byte();const auto flags=r.byte();x.is_noexcept=flags==1;
        auto num=r.word();
        if(!r.good||flags>1||num>parameter_limit||num>image.size()-r.pos){error="invalid native module BMI record extent";return false;}
        x.parameters.reserve(num);for(uint32_t j=0;j<num;++j)x.parameters.push_back(r.byte());
        if(!record_ok(x)||!names.insert(x.name).second){error="invalid or duplicate native module BMI export";return false;}
        b.exports.push_back(std::move(x));++work.records;
    }
    if(!r.good||r.pos!=image.size()){error="native module BMI trailing or truncated record";return false;}
    work.bytes=image.size();result=std::move(b);return true;
}
bool read_native_module_bmi(const std::string& path,NativeModuleBmi& b,NativeModuleBmiWork& w,std::string& error,uint64_t max_bytes) {
    b={};w={};std::error_code ec;
    if(std::filesystem::symlink_status(path,ec).type()!=std::filesystem::file_type::regular||ec){error="native module BMI is not a regular file";return false;}
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    const auto n=f.tellg();
    if(!f||n<0||uint64_t(n)>std::min<uint64_t>(max_bytes,kNativeModuleBmiByteLimit)){error="invalid native module BMI file extent";return false;}
    std::vector<uint8_t> v(static_cast<size_t>(n));
    f.seekg(0);if(!f.read(reinterpret_cast<char*>(v.data()),v.size())||f.peek()!=std::char_traits<char>::eof()){
        error="cannot read exact native module BMI extent";return false;}
    return decode_native_module_bmi(v,b,w,error);
}
void write_native_module_bmi_json(std::ostream& o,const NativeModuleBmi& b,const NativeModuleBmiWork& work,
                                  const std::string& source,const std::string& object,const std::string& bmi,
                                  uint64_t object_bytes,uint64_t written_records){
    const bool provider=!source.empty();
    o<<"{\"schema\":\""<<(provider?"cxc.native-module-provider.v1":"cxc.native-module-bmi.v1")<<"\",\"scope\":\"native-module-provider-v1\",\"accepted\":true,\"validatedBmi\":true,\"module\":";
    quoted(o,b.module);o<<",\"target\":\"linux-x64\",\"cxxEdition\":"<<b.edition<<",\"typedDeclarations\":"<<b.typed_declarations
      <<",\"privateFunctions\":"<<b.private_functions<<",\"exportedFunctions\":"<<b.exports.size()
      <<",\"bmiBytes\":"<<work.bytes<<",\"bmiReadRecords\":"<<work.records;
    if(provider){o<<",\"source\":";quoted(o,source);o<<",\"object\":";quoted(o,object);o<<",\"bmi\":";quoted(o,bmi);
        o<<",\"objectBytes\":"<<object_bytes<<",\"bmiWriteRecords\":"<<written_records<<",\"validatedObject\":true";}
    o<<",\"exportRecords\":"; write_native_module_exports_json(o,b.exports);
    o<<"}\n";
}
void write_native_module_exports_json(std::ostream& o,const std::vector<NativeModuleBmiRecord>& records){
    o<<'[';
    bool first=true;for(const auto& r:records){if(!first)o<<',';first=false;
        o<<"{\"name\":";quoted(o,r.name);o<<",\"symbol\":";quoted(o,r.symbol);
        o<<",\"returnType\":";quoted(o,type(r.result));o<<",\"parameterTypes\":[";
        for(size_t i=0;i<r.parameters.size();++i){if(i)o<<',';quoted(o,type(r.parameters[i]));}
        o<<"],\"file\":";quoted(o,r.file);o<<",\"line\":"<<r.line<<",\"column\":"<<r.column
          <<",\"linkage\":\"C\",\"attachment\":\"global-module\",\"noexcept\":"<<(r.is_noexcept?"true":"false")<<'}';
    }
    o<<']';
}
}
