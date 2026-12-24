#include "gpu_compile/native_identifier_run_lookup.hpp"

#include <cassert>
#include <string>
#include <string_view>
#include <vector>

using cxc::gpu_compile::IdentifierByte;
using cxc::gpu_compile::IdentifierRun;
using cxc::gpu_compile::IdentifierRuns;
using cxc::gpu_compile::NativeIdentifierRunLookup;

namespace {

IdentifierRuns ascii_runs(const std::string& source) {
    std::vector<IdentifierByte> classes;
    classes.reserve(source.size());
    for (unsigned char ch : source) {
        const bool part = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                          ch == '_' || (ch >= '0' && ch <= '9');
        classes.push_back(part ? IdentifierByte::ascii_part : IdentifierByte::other);
    }
    IdentifierRuns result;
    result.byte_count = classes.size();
    std::size_t i = 0;
    while (i < classes.size()) {
        if (classes[i] != IdentifierByte::ascii_part) { ++i; continue; }
        const std::size_t begin = i++;
        while (i < classes.size() && classes[i] == IdentifierByte::ascii_part) ++i;
        result.runs.push_back(IdentifierRun{begin, i});
    }
    return result;
}

bool has_candidate(const NativeIdentifierRunLookup& lookup, std::size_t at,
                   std::string_view expected) {
    std::string_view actual;
    return lookup.find(at, actual) && actual == expected;
}

bool rejected(const std::string& source, std::size_t at) {
    NativeIdentifierRunLookup lookup(source, ascii_runs(source));
    std::string_view candidate;
    return !lookup.find(at, candidate) && candidate.empty();
}

} // namespace

int main() {
    {
        const std::string source = "alpha beta_2 _gamma";
        NativeIdentifierRunLookup lookup(source, ascii_runs(source));
        assert(has_candidate(lookup, 0, "alpha"));
        assert(has_candidate(lookup, 6, "beta_2"));
        assert(has_candidate(lookup, 13, "_gamma"));
        std::string_view candidate;
        assert(!lookup.find(1, candidate)); // Physical start must match exactly.
        assert(candidate.empty());
        assert(lookup.source() == source); // The index owns its source snapshot.
    }
    {
        const std::string source = "\\name name\\ \"name\" name' name9 .name name.";
        NativeIdentifierRunLookup lookup(source, ascii_runs(source));
        assert(!has_candidate(lookup, 1, "name"));
        assert(!has_candidate(lookup, 6, "name"));
        assert(!has_candidate(lookup, 12, "name"));
        assert(!has_candidate(lookup, 19, "name"));
        assert(!has_candidate(lookup, 24, "name"));
        assert(!has_candidate(lookup, 30, "name"));
        assert(!has_candidate(lookup, 36, "name"));
    }
    {
        const std::string source = "x\\\ny x\\\r\ny";
        NativeIdentifierRunLookup lookup(source, ascii_runs(source));
        assert(!has_candidate(lookup, 0, "x"));
        assert(!has_candidate(lookup, 5, "x"));
    }
    {
        std::string source = "a";
        source.push_back(static_cast<char>(0xC3));
        source += "name name";
        NativeIdentifierRunLookup lookup(source, ascii_runs(source));
        assert(!has_candidate(lookup, 2, "name")); // Unicode byte on the left.
        assert(!has_candidate(lookup, 7, "name")); // Adjacent ASCII identifier part.
    }
    {
        const std::string source = "ordinary, next";
        auto runs = ascii_runs(source);
        runs.byte_count = source.size() + 4; // Inconsistent metadata cannot authorize reads.
        NativeIdentifierRunLookup lookup(source, std::move(runs));
        assert(has_candidate(lookup, 0, "ordinary"));
        assert(has_candidate(lookup, 10, "next"));
    }
    {
        const std::string source = "dangling";
        auto runs = ascii_runs(source);
        runs.runs.push_back(IdentifierRun{source.size(), source.size() + 3});
        NativeIdentifierRunLookup lookup(source, std::move(runs));
        assert(!rejected(source, source.size()));
    }
    return 0;
}
