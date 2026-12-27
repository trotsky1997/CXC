#include "gpu_compile/physical_decimal_runs.hpp"

using namespace cxc::gpu_compile;

static bool match(const PhysicalDecimalRuns& result, std::size_t i,
                  std::uint32_t begin, std::uint32_t end) {
    return i < result.runs.size() && result.runs[i].first == begin &&
           result.runs[i].second == end;
}

int main() {
    namespace detail = physical_decimal_detail;
    {
        // Physical source includes counted NUL and non-ASCII separators.
        const char bytes[] = {'0','1','a','2','\0','3','4',char(0xff),'5','\n','6'};
        const std::string source(bytes, sizeof(bytes));
        const auto result = physical_decimal_runs_cpu(source);
        if (!result || result.used != Device::cpu || result.value.runs.size()!=5 ||
            !match(result.value,0,0,2) || !match(result.value,1,3,4) ||
            !match(result.value,2,5,7) || !match(result.value,3,8,9) ||
            !match(result.value,4,10,11) || source.size()!=11) return 1;
        for (std::size_t i=0;i<source.size();++i) if (source[i]!=bytes[i]) return 2;
        const auto routed = physical_decimal_runs(source,Device::cpu);
        if (!routed || routed.used != Device::cpu || routed.value.runs.size()!=5) return 3;
        for (std::size_t i=0;i<5;++i)
            if (!match(routed.value,i,result.value.runs[i].first,result.value.runs[i].second)) return 4;
        const auto empty = physical_decimal_runs_cpu(std::string{});
        const auto nondigit = physical_decimal_runs_cpu(std::string("abc"));
        const auto digits = physical_decimal_runs_cpu(std::string("000123456789"));
        if (!empty || !empty.value.runs.empty() || !nondigit || !nondigit.value.runs.empty() ||
            !digits || digits.value.runs.size()!=1 || !match(digits.value,0,0,12)) return 5;
    }
    {
        // Real boundary flags and real collect API, including a one-byte run.
        std::vector<std::uint8_t> flags{detail::run_begin,detail::run_end,0,
            static_cast<std::uint8_t>(detail::run_begin|detail::run_end),0,
            detail::run_begin,0,detail::run_end};
        PhysicalDecimalRuns collected;
        if (!detail::collect_runs(flags,collected) || collected.runs.size()!=3 ||
            !match(collected,0,0,2) || !match(collected,1,3,4) ||
            !match(collected,2,5,8)) return 6;
        // Actual refusal clears previous/partially collected output.
        const std::vector<std::uint8_t> bad[] = {
            {static_cast<std::uint8_t>(detail::run_begin|detail::run_end),4},
            {detail::run_begin,detail::run_begin,detail::run_end},
            {detail::run_end},
            {static_cast<std::uint8_t>(detail::run_begin|detail::run_end),detail::run_begin}
        };
        for (std::size_t j=0;j<4;++j) {
            if (!detail::collect_runs(flags,collected) ||
                detail::collect_runs(bad[j],collected) || !collected.runs.empty()) return 7;
        }
        if (!detail::collect_runs(flags,collected) ||
            !detail::collect_runs(std::vector<std::uint8_t>{},collected) ||
            !collected.runs.empty()) return 8;
    }
    {
        // Actual owner growth and identical classified/collected physical ranges.
        std::string source(128,'x');
        for (std::size_t i=0;i<128;i+=2) source[i]='9';
        const auto direct = physical_decimal_runs_cpu(source);
        if (!direct || direct.value.runs.size()!=64) return 9;
        std::vector<std::uint8_t> flags(128,0);
        for (std::size_t i=0;i<128;++i)
            flags[i]=detail::classify_byte(source.data(),source.size(),i);
        PhysicalDecimalRuns collected;
        if (!detail::collect_runs(flags,collected) || collected.runs.size()!=64) return 10;
        for (std::uint32_t i=0;i<64;++i)
            if (!match(direct.value,i,2*i,2*i+1) || !match(collected,i,2*i,2*i+1)) return 11;
        if (!detail::valid_source_size(0) || !detail::valid_source_size(0xffffffffULL) ||
            detail::valid_source_size(0x100000000ULL)) return 12;
    }
    return 42;
}
