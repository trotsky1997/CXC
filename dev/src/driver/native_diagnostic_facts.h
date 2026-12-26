// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class SourcePositions;
namespace driver {
struct NativeDiagnosticPoint {
    std::string file;
    uint64_t line=0,column=0;
    std::optional<bool> system;
};
struct NativeDiagnosticRange {
    NativeDiagnosticPoint start,end; // actual inclusive token bytes
};
struct NativeDiagnostic {
    std::string stage,severity,message,code;
    std::optional<NativeDiagnosticPoint> location;
    std::optional<NativeDiagnosticRange> range;
};
struct NativeDiagnosticReport {
    static constexpr size_t record_limit=4096;
    static constexpr size_t field_limit=65536;
    static constexpr size_t data_limit=2*1024*1024;
    std::string source;
    std::vector<NativeDiagnostic> diagnostics;
    uint64_t omitted=0;
    uint64_t location_queries=0,range_queries=0;
    bool complete() const {return omitted==0;}
    void add(std::string_view stage,std::string_view severity,std::string_view message,
             const SourcePositions* positions=nullptr,uint32_t location=UINT32_MAX,std::string_view code={});
    void add_at(std::string_view stage,std::string_view severity,std::string_view message,
                std::optional<NativeDiagnosticPoint> location={},std::string_view code={});
    void write(std::ostream&,bool accepted) const;
    static void observe(void*,const SourcePositions&,uint32_t,const char* stage,
                        const char* severity,const char* message);
private:
    size_t data_bytes_=0;
    bool append(std::string_view stage,std::string_view severity,std::string_view message,
                std::optional<NativeDiagnosticPoint>,std::optional<NativeDiagnosticRange>,
                std::string_view code);
};
}
