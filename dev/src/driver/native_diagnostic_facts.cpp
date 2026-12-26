// SPDX-License-Identifier: Apache-2.0
#include "driver/native_diagnostic_facts.h"
#include "preprocess/preprocessor.h"
#include <ostream>
#include <utility>

namespace driver {
namespace {
// JSON strings are encoded directly from observed source data. Invalid
// UTF-8 host bytes become U+FFFD, never malformed JSON or executable text.
size_t utf8(std::string_view s,size_t i)
{
    const auto b=static_cast<unsigned char>(s[i]);
    unsigned n=b>=0xc2 && b<=0xdf?2:b>=0xe0 && b<=0xef?3:b>=0xf0 && b<=0xf4?4:0;
    if(!n || n>s.size()-i)return 0;
    const auto second=static_cast<unsigned char>(s[i+1]);
    if((b==0xe0 && second<0xa0)||(b==0xed && second>=0xa0)||
       (b==0xf0 && second<0x90)||(b==0xf4 && second>=0x90))return 0;
    for(unsigned j=1;j<n;++j)if((static_cast<unsigned char>(s[i+j])&0xc0)!=0x80)return 0;
    return n;
}
void quoted(std::ostream& out,std::string_view s)
{
    constexpr char hex[]="0123456789abcdef";
    out.put('"');
    for(size_t i=0;i<s.size();++i) {
        const auto c=static_cast<unsigned char>(s[i]);
        if(c>=0x80) {
            const auto n=utf8(s,i);
            if(n){out.write(s.data()+i,n);i+=n-1;}
            else out<<"\\ufffd";
        } else if(c=='"'||c=='\\') {out.put('\\');out.put(static_cast<char>(c));}
        else if(c<32 || c==127){out<<"\\u00";out.put(hex[c>>4]);out.put(hex[c&15]);}
        else out.put(static_cast<char>(c));
    }
    out.put('"');
}
bool usable(const NativeDiagnosticPoint& p) {return !p.file.empty() && p.line!=0 && p.column!=0;}
void point(std::ostream& out,const NativeDiagnosticPoint& p)
{
    out<<"{\"file\":";quoted(out,p.file);out<<",\"line\":"<<p.line<<",\"column\":"<<p.column
        <<",\"columnUnit\":\"byte\",\"system\":"<<(p.system?(*p.system?"true":"false"):"null")<<'}';
}
std::optional<NativeDiagnosticPoint> locate(const SourcePositions& positions,uint32_t location)
{
    if(!positions.has_diagnostic_location(location))return {};
    NativeDiagnosticPoint p{positions.file_of(location),positions.line_of(location),
                            positions.column_of(location),positions.in_system_header(location)};
    if(!usable(p))return {};
    return p;
}
}
bool NativeDiagnosticReport::append(std::string_view stage,std::string_view severity,std::string_view message,
    std::optional<NativeDiagnosticPoint> p,std::optional<NativeDiagnosticRange> range,std::string_view code)
{
    if(p && !usable(*p))p.reset();
    if(!p)range.reset();
    const auto fits=[](std::string_view s){return s.size()<=field_limit;};
    if(diagnostics.size()>=record_limit || !fits(stage) || !fits(severity) || !fits(message) || !fits(code) ||
       (p && !fits(p->file)) || (range && (!fits(range->start.file) || !fits(range->end.file)))) {
        ++omitted;return false;
    }
    const auto size=stage.size()+severity.size()+message.size()+code.size()+(p?p->file.size():0)+
        (range?range->start.file.size()+range->end.file.size():0);
    if(size>data_limit-data_bytes_){++omitted;return false;}
    diagnostics.push_back({std::string(stage),std::string(severity),std::string(message),std::string(code),
                           std::move(p),std::move(range)});
    data_bytes_+=size;
    return true;
}
void NativeDiagnosticReport::add(std::string_view stage,std::string_view severity,std::string_view message,
    const SourcePositions* positions,uint32_t location,std::string_view code)
{
    if(diagnostics.size()>=record_limit || stage.size()>field_limit || severity.size()>field_limit ||
       message.size()>field_limit || code.size()>field_limit) {++omitted;return;}
    std::optional<NativeDiagnosticPoint> p;
    std::optional<NativeDiagnosticRange> range;
    if(positions && location!=UINT32_MAX) {
        ++location_queries;p=locate(*positions,location);
        if(p) {
            uint32_t last=UINT32_MAX;++range_queries;
            if(positions->diagnostic_token_end(location,last) && last>=location) {
                auto end=locate(*positions,last);
                if(end && end->file==p->file && end->system==p->system &&
                   (end->line>p->line || (end->line==p->line && end->column>=p->column)))
                    range=NativeDiagnosticRange{*p,std::move(*end)};
            }
        }
    }
    append(stage,severity,message,std::move(p),std::move(range),code);
}
void NativeDiagnosticReport::add_at(std::string_view stage,std::string_view severity,std::string_view message,
    std::optional<NativeDiagnosticPoint> location,std::string_view code)
{
    append(stage,severity,message,std::move(location),{},code);
}
void NativeDiagnosticReport::observe(void* ctx,const SourcePositions& positions,uint32_t location,
    const char* stage,const char* severity,const char* message)
{
    static_cast<NativeDiagnosticReport*>(ctx)->add(stage,severity,message,&positions,location);
}
void NativeDiagnosticReport::write(std::ostream& out,bool accepted) const
{
    out<<"{\"schema\":\"cxc.native-diagnostic-facts.v1\",\"scope\":\"native-production-diagnostics-v1\","
       "\"frontend\":\"CXCfronted\",\"target\":\"linux-x64\",\"source\":";
    quoted(out,source);
    out<<",\"accepted\":"<<(accepted&&complete()?"true":"false")
       <<",\"complete\":"<<(complete()?"true":"false")
       <<",\"diagnosticCount\":"<<diagnostics.size()<<",\"omittedDiagnostics\":"<<omitted
       <<",\"locationQueries\":"<<location_queries<<",\"rangeQueries\":"<<range_queries
       <<",\"diagnostics\":[";
    bool first=true;
    for(const auto& d:diagnostics) {
        if(!first)out.put(',');
        first=false;
        out<<"{\"severity\":";quoted(out,d.severity);out<<",\"stage\":";quoted(out,d.stage);
        out<<",\"message\":";quoted(out,d.message);out<<",\"code\":";
        if(d.code.empty())out<<"null";else quoted(out,d.code);
        out<<",\"location\":";if(d.location)point(out,*d.location);else out<<"null";
        out<<",\"range\":";
        if(d.range) {
            out<<"{\"source\":\"written-token\",\"start\":";point(out,d.range->start);
            out<<",\"end\":";point(out,d.range->end);out<<",\"endInclusive\":true}";
        } else out<<"null";
        out.put('}');
    }
    out<<"]}\n";
}
}
