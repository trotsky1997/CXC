#include "raw_literal_regions.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace cxc { namespace gpu_compile { namespace {

bool ident(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

bool delimiter_byte(unsigned char c) {
    return c > 0x20 && c != 0x7f && c != '(' && c != ')' && c != '\\';
}

bool has_trigraph(const char* p, std::size_t n, std::size_t i) {
    return i + 2 < n && p[i] == '?' && p[i + 1] == '?' &&
           p[i + 2] != '\0' && std::strchr("=/'()!<>-", p[i + 2]) != nullptr;
}

bool has_splice(const char* p, std::size_t n, std::size_t i) {
    return i + 1 < n && p[i] == '\\' &&
           (p[i + 1] == '\n' || (p[i + 1] == '\r' && i + 2 < n && p[i + 2] == '\n'));
}

struct Parsed {
    bool found = false;
    RawLiteralRegion region;
    RawLiteralUnsupportedCase issue;
    bool has_issue = false;
};

Parsed parse_candidate(const std::string& s, std::size_t r) {
    Parsed out;
    const char* p = s.data();
    const std::size_t n = s.size();
    auto issue = [&](RawLiteralUnsupportedKind kind, std::size_t at) {
        if (!out.has_issue) {
            out.has_issue = true;
            out.issue = {kind, at};
        }
    };

    if (r >= n || p[r] != 'R') {
        issue(RawLiteralUnsupportedKind::malformed_candidate, r);
        return out;
    }

    // Resolve an optional encoding prefix only when it forms a complete token.
    std::size_t begin = r;
    if (r >= 2 && p[r - 2] == 'u' && p[r - 1] == '8') {
        begin = r - 2;
    } else if (r >= 1 && (p[r - 1] == 'u' || p[r - 1] == 'U' || p[r - 1] == 'L')) {
        begin = r - 1;
    }
    if (begin != 0 && ident(static_cast<unsigned char>(p[begin - 1]))) {
        issue(RawLiteralUnsupportedKind::malformed_candidate, r);
        return out;
    }
    if (begin != 0) {
        const auto previous = static_cast<unsigned char>(p[begin - 1]);
        if (previous >= 0x80 || previous == '\\' || previous == '?') {
            issue(RawLiteralUnsupportedKind::preprocessing_boundary, begin - 1);
            return out;
        }
    }
    const std::size_t open = r + 1;
    if (open >= n || p[open] != '"') {
        issue(RawLiteralUnsupportedKind::malformed_candidate, r);
        return out;
    }

    const std::size_t delimiter_begin = open + 1;
    std::size_t paren = delimiter_begin;
    for (; paren < n && p[paren] != '('; ++paren) {
        if (paren - delimiter_begin >= 16 || !delimiter_byte(static_cast<unsigned char>(p[paren]))) {
            issue(RawLiteralUnsupportedKind::malformed_candidate, paren);
            return out;
        }
    }
    if (paren == n) {
        issue(RawLiteralUnsupportedKind::malformed_candidate, r);
        return out;
    }
    if (paren - delimiter_begin > 16) {
        issue(RawLiteralUnsupportedKind::malformed_candidate, r);
        return out;
    }

    // A candidate crossing any preprocessing-sensitive spelling is not safe to
    // interpret as an independent byte-oriented raw literal.
    for (std::size_t i = begin; i <= paren; ++i) {
        if (has_trigraph(p, n, i)) {
            issue(RawLiteralUnsupportedKind::trigraph, i);
        }
        if (has_splice(p, n, i)) {
            issue(RawLiteralUnsupportedKind::line_splice, i);
        }
    }

    const std::string delimiter(p + delimiter_begin, paren - delimiter_begin);
    const std::size_t content = paren + 1;
    for (std::size_t i = content; i < n; ++i) {
        if (has_trigraph(p, n, i)) {
            issue(RawLiteralUnsupportedKind::trigraph, i);
        }
        if (has_splice(p, n, i)) {
            issue(RawLiteralUnsupportedKind::line_splice, i);
        }
        if (p[i] != ')') continue;
        const std::size_t close_size = delimiter.size() + 2;
        if (close_size > n - i) continue;
        if (std::memcmp(p + i + 1, delimiter.data(), delimiter.size()) != 0 ||
            p[i + 1 + delimiter.size()] != '"') continue;

        out.found = true;
        out.region = {begin, content, i, i + close_size, delimiter};
        return out;
    }
    issue(RawLiteralUnsupportedKind::unterminated_literal, r);
    return out;
}

Outcome<RawLiteralRegions> candidates_cpu(const std::string& source,
                                          const std::vector<std::size_t>& starts) {
    Outcome<RawLiteralRegions> out;
    out.used = Device::cpu;
    std::vector<std::size_t> sorted = starts;
    std::sort(sorted.begin(), sorted.end());
    for (std::size_t r : sorted) {
        Parsed parsed = parse_candidate(source, r);
        if (parsed.found) out.value.regions.push_back(std::move(parsed.region));
        if (parsed.has_issue) out.value.unsupported.push_back(parsed.issue);
    }
    return out;
}

} // namespace

Outcome<RawLiteralRegions> raw_literal_candidates_cpu(
    const std::string& source, const std::vector<std::size_t>& starts) {
    return candidates_cpu(source, starts);
}

Outcome<RawLiteralRegions> raw_literal_regions_cpu(const std::string& source) {
    Outcome<RawLiteralRegions> out;
    out.used = Device::cpu;
    for (std::size_t i = 0; i < source.size();) {
        if (source.compare(i, 2, "//") == 0) {
            const auto end = source.find('\n', i + 2);
            i = end == std::string::npos ? source.size() : end + 1;
            continue;
        }
        if (source.compare(i, 2, "/*") == 0) {
            const auto end = source.find("*/", i + 2);
            i = end == std::string::npos ? source.size() : end + 2;
            continue;
        }
        if (source[i] == 'R' && i + 1 < source.size() && source[i + 1] == '"') {
            std::size_t begin = i;
            if (i >= 2 && source.compare(i - 2, 2, "u8") == 0) begin = i - 2;
            else if (i && (source[i - 1] == 'u' || source[i - 1] == 'U' || source[i - 1] == 'L')) begin = i - 1;
            if (!begin || !ident(static_cast<unsigned char>(source[begin - 1]))) {
                auto parsed = parse_candidate(source, i);
                if (parsed.has_issue) out.value.unsupported.push_back(parsed.issue);
                if (parsed.found) {
                    i = parsed.region.end;
                    out.value.regions.push_back(std::move(parsed.region));
                    continue;
                }
            }
        }
        if (source[i] == '\'' && i && i + 1 < source.size() &&
            ident(static_cast<unsigned char>(source[i + 1]))) {
            std::size_t token_begin = i;
            while (token_begin && (source[token_begin - 1] == '\'' ||
                   ident(static_cast<unsigned char>(source[token_begin - 1])))) --token_begin;
            if (source[token_begin] >= '0' && source[token_begin] <= '9') {
                ++i;
                continue;
            }
        }
        if (source[i] == '"' || source[i] == '\'') {
            const char quote = source[i++];
            while (i < source.size()) {
                if (source[i] == '\\' && i + 1 < source.size()) { i += 2; continue; }
                if (source[i++] == quote) break;
            }
            continue;
        }
        ++i;
    }
    return out;
}

} } // namespace cxc::gpu_compile

#if defined(__CUDACC__)
#include <cuda_runtime.h>

namespace cxc { namespace gpu_compile { namespace {

struct DeviceRow {
    std::size_t begin;
    std::size_t content_begin;
    std::size_t content_end;
    std::size_t end;
    std::size_t issue_offset;
    unsigned char found;
    unsigned char has_issue;
    unsigned char issue_kind;
};

struct DeviceBuffer {
    void* ptr = nullptr;
    DeviceBuffer() = default;
    ~DeviceBuffer() { if (ptr) cudaFree(ptr); }
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
};

std::string cuda_failure(const char* action, cudaError_t status) {
    return std::string(action) + ": " + cudaGetErrorString(status);
}

__device__ bool device_ident(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

__device__ bool device_delimiter_byte(unsigned char c) {
    return c > 0x20 && c != 0x7f && c != '(' && c != ')' && c != '\\';
}

__device__ bool device_trigraph(const unsigned char* p, std::size_t n, std::size_t i) {
    if (i + 2 >= n || p[i] != '?' || p[i + 1] != '?') return false;
    const unsigned char c = p[i + 2];
    return c == '=' || c == '/' || c == '\'' || c == '(' || c == ')' ||
           c == '!' || c == '<' || c == '>' || c == '-';
}

__device__ bool device_splice(const unsigned char* p, std::size_t n, std::size_t i) {
    return i + 1 < n && p[i] == '\\' &&
           (p[i + 1] == '\n' || (p[i + 1] == '\r' && i + 2 < n && p[i + 2] == '\n'));
}

__device__ void record_issue(DeviceRow& row, RawLiteralUnsupportedKind kind, std::size_t offset) {
    if (!row.has_issue) {
        row.has_issue = 1;
        row.issue_kind = static_cast<unsigned char>(kind);
        row.issue_offset = offset;
    }
}

__global__ void raw_candidates_kernel(const unsigned char* bytes, std::size_t n,
                                      const std::size_t* starts, std::size_t count,
                                      DeviceRow* rows) {
    const std::size_t id = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (id >= count) return;
    DeviceRow row{};
    row.issue_kind = static_cast<unsigned char>(RawLiteralUnsupportedKind::malformed_candidate);
    const std::size_t r = starts[id];
    row.issue_offset = r;
    row.has_issue = 1;
    if (r >= n || bytes[r] != 'R') { rows[id] = row; return; }

    std::size_t begin = r;
    if (r >= 2 && bytes[r - 2] == 'u' && bytes[r - 1] == '8') begin = r - 2;
    else if (r >= 1 && (bytes[r - 1] == 'u' || bytes[r - 1] == 'U' || bytes[r - 1] == 'L')) begin = r - 1;
    if (begin && device_ident(bytes[begin - 1])) { rows[id] = row; return; }
    if (begin && (bytes[begin - 1] >= 0x80 || bytes[begin - 1] == '\\' || bytes[begin - 1] == '?')) {
        row.issue_kind = static_cast<unsigned char>(RawLiteralUnsupportedKind::preprocessing_boundary);
        row.issue_offset = begin - 1;
        rows[id] = row;
        return;
    }
    if (r + 1 >= n || bytes[r + 1] != '"') { rows[id] = row; return; }

    const std::size_t delimiter_begin = r + 2;
    std::size_t paren = delimiter_begin;
    for (; paren < n && bytes[paren] != '('; ++paren) {
        if (paren - delimiter_begin >= 16 || !device_delimiter_byte(bytes[paren])) {
            row.issue_offset = paren;
            rows[id] = row;
            return;
        }
    }
    if (paren == n) { rows[id] = row; return; }
    row.has_issue = 0;
    for (std::size_t i = begin; i <= paren; ++i) {
        if (device_trigraph(bytes, n, i)) {
            record_issue(row, RawLiteralUnsupportedKind::trigraph, i);
        }
        if (device_splice(bytes, n, i)) {
            record_issue(row, RawLiteralUnsupportedKind::line_splice, i);
        }
    }
    const std::size_t delimiter_size = paren - delimiter_begin;
    const std::size_t content = paren + 1;
    for (std::size_t i = content; i < n; ++i) {
        if (device_trigraph(bytes, n, i)) {
            record_issue(row, RawLiteralUnsupportedKind::trigraph, i);
        }
        if (device_splice(bytes, n, i)) {
            record_issue(row, RawLiteralUnsupportedKind::line_splice, i);
        }
        if (bytes[i] != ')') continue;
        const std::size_t close_size = delimiter_size + 2;
        if (close_size > n - i) continue;
        bool match = true;
        for (std::size_t j = 0; j < delimiter_size; ++j)
            if (bytes[i + 1 + j] != bytes[delimiter_begin + j]) { match = false; break; }
        if (!match || bytes[i + 1 + delimiter_size] != '"') continue;
        row.begin = begin;
        row.content_begin = content;
        row.content_end = i;
        row.end = i + close_size;
        row.found = 1;
        rows[id] = row;
        return;
    }
    record_issue(row, RawLiteralUnsupportedKind::unterminated_literal, r);
    rows[id] = row;
}

} // namespace

Outcome<RawLiteralRegions> raw_literal_candidates_gpu(
    const std::string& source, const std::vector<std::size_t>& starts) {
    Outcome<RawLiteralRegions> out;
    out.used = Device::gpu;
    int device_count = 0;
    cudaError_t status = cudaGetDeviceCount(&device_count);
    if (status != cudaSuccess || device_count == 0) {
        out.error = status == cudaSuccess ? "CUDA raw literal candidate scan unavailable: no CUDA device" :
            cuda_failure("query CUDA devices", status);
        return out;
    }
    if (starts.empty()) return out;

    constexpr unsigned threads = 128;
    const std::size_t blocks = 1 + (starts.size() - 1) / threads;
    if (blocks > 2147483647u) {
        out.error = "candidate batch is too large for a CUDA grid";
        return out;
    }

    DeviceBuffer device_source, device_starts, device_rows;
    if (!source.empty()) {
        status = cudaMalloc(&device_source.ptr, source.size());
        if (status != cudaSuccess) { out.error = cuda_failure("allocate source", status); return out; }
        status = cudaMemcpy(device_source.ptr, source.data(), source.size(), cudaMemcpyHostToDevice);
        if (status != cudaSuccess) { out.error = cuda_failure("copy source to device", status); return out; }
    }
    status = cudaMalloc(&device_starts.ptr, starts.size() * sizeof(std::size_t));
    if (status != cudaSuccess) { out.error = cuda_failure("allocate candidate offsets", status); return out; }
    status = cudaMalloc(&device_rows.ptr, starts.size() * sizeof(DeviceRow));
    if (status != cudaSuccess) { out.error = cuda_failure("allocate candidate rows", status); return out; }
    status = cudaMemcpy(device_starts.ptr, starts.data(), starts.size() * sizeof(std::size_t), cudaMemcpyHostToDevice);
    if (status != cudaSuccess) { out.error = cuda_failure("copy candidate offsets to device", status); return out; }

    raw_candidates_kernel<<<static_cast<unsigned>(blocks), threads>>>(
        static_cast<const unsigned char*>(device_source.ptr), source.size(),
        static_cast<const std::size_t*>(device_starts.ptr), starts.size(),
        static_cast<DeviceRow*>(device_rows.ptr));
    status = cudaGetLastError();
    if (status != cudaSuccess) { out.error = cuda_failure("launch raw candidate kernel", status); return out; }
    status = cudaDeviceSynchronize();
    if (status != cudaSuccess) { out.error = cuda_failure("synchronize raw candidate kernel", status); return out; }

    std::vector<DeviceRow> rows(starts.size());
    status = cudaMemcpy(rows.data(), device_rows.ptr, rows.size() * sizeof(DeviceRow), cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) { out.error = cuda_failure("copy candidate rows from device", status); return out; }
    std::vector<std::size_t> order(starts.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return starts[a] < starts[b]; });
    for (std::size_t index : order) {
        const DeviceRow& row = rows[index];
        if (row.found) {
            out.value.regions.push_back({row.begin, row.content_begin, row.content_end, row.end,
                source.substr(starts[index] + 2, row.content_begin - (starts[index] + 2) - 1)});
        }
        if (row.has_issue) {
            out.value.unsupported.push_back({static_cast<RawLiteralUnsupportedKind>(row.issue_kind), row.issue_offset});
        }
    }
    return out;
}

} } // namespace cxc::gpu_compile
#endif

namespace cxc { namespace gpu_compile {
#ifndef CXC_GPU_CUDA
Outcome<RawLiteralRegions> raw_literal_candidates_gpu(
    const std::string&, const std::vector<std::size_t>&) {
    Outcome<RawLiteralRegions> out;
    out.used = Device::gpu;
    out.error = "CUDA raw literal candidate scan unavailable";
    return out;
}
#endif

Outcome<RawLiteralRegions> raw_literal_candidates(
    const std::string& source, const std::vector<std::size_t>& starts, Device requested) {
    if (requested == Device::cpu) return raw_literal_candidates_cpu(source, starts);
    auto gpu = raw_literal_candidates_gpu(source, starts);
    if (gpu || requested == Device::gpu) return gpu;
    return raw_literal_candidates_cpu(source, starts);
}

} } // namespace cxc::gpu_compile
