#include "resident_session_cli.hpp"

#include "resident_session.hpp"
#include "resident_batch_stage.hpp"
#include "resident_lowir_analysis_jobs.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cstdint>
#include <istream>
#include <limits>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
constexpr std::size_t max_script_bytes = 16u * 1024u * 1024u;
constexpr std::size_t max_operations = 100000;
constexpr std::size_t max_material_bytes = 8u * 1024u * 1024u;
constexpr std::size_t max_line_bytes = 16u * 1024u;
constexpr std::size_t max_reply_bytes = 32u * 1024u * 1024u;

const char* device_name(Device d) { return d == Device::gpu ? "gpu" : d == Device::cpu ? "cpu" : "auto"; }

void json_string(std::ostream& out, const std::string& s) {
    static constexpr char hex[] = "0123456789abcdef";
    out << '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        default:
            if (c < 0x20) out << "\\u00" << hex[c >> 4] << hex[c & 15];
            else out << static_cast<char>(c);
        }
    }
    out << '"';
}

std::uint64_t unsigned_number(const std::string& s) {
    if (s.empty() || s[0] == '+' || s[0] == '-') throw std::runtime_error("expected unsigned integer");
    std::uint64_t value = 0;
    auto parsed = std::from_chars(s.data(), s.data() + s.size(), value, 10);
    if (parsed.ec != std::errc{} || parsed.ptr != s.data() + s.size())
        throw std::runtime_error("invalid or overflowing unsigned integer");
    return value;
}

struct Row { std::size_t line; std::vector<std::string> words; };

Row parse_line(const std::string& line, std::size_t number) {
    std::istringstream in(line);
    Row row{number, {}};
    std::string word;
    while (in >> word) row.words.push_back(word);
    if (!row.words.empty() && row.words[0][0] == '#') row.words.clear();
    return row;
}

std::vector<Row> parse_rows(const std::string& script) {
    if (script.size() > max_script_bytes) throw std::runtime_error("script exceeds 16 MiB");
    std::vector<Row> rows;
    std::size_t pos = 0, line = 1;
    while (pos < script.size()) {
        const auto end = script.find('\n', pos);
        const auto stop = end == std::string::npos ? script.size() : end;
        if (stop - pos > max_line_bytes) throw std::runtime_error("line " + std::to_string(line) + " exceeds 16 KiB");
        auto row = parse_line(script.substr(pos, stop - pos), line);
        if (!row.words.empty()) {
            if (rows.size() >= max_operations + 1) throw std::runtime_error("script exceeds operation limit");
            rows.push_back(std::move(row));
        }
        pos = end == std::string::npos ? script.size() : end + 1;
        ++line;
    }
    return rows;
}

void exact(const Row& r, std::size_t n) {
    if (r.words.size() != n) throw std::runtime_error("line " + std::to_string(r.line) + ": wrong number of fields");
}
std::uint64_t field(const Row& r, std::size_t i) {
    try { return unsigned_number(r.words.at(i)); }
    catch (const std::exception& e) { throw std::runtime_error("line " + std::to_string(r.line) + ": " + e.what()); }
}

std::size_t parse_budget(const Row& row) {
    if (row.words.empty()) throw std::runtime_error("script requires first row: budget <bytes>");
    exact(row, 2);
    if (row.words[0] != "budget") throw std::runtime_error("first row must be budget <bytes>");
    const auto budget = field(row, 1);
    if (budget > max_material_bytes) throw std::runtime_error("budget exceeds 8 MiB");
    return static_cast<std::size_t>(budget);
}

std::vector<std::uint8_t> decode_hex(const Row& r, const std::string& hex) {
    if (hex == "-") return {};
    if ((hex.size() & 1u) != 0 || hex.size() / 2 > max_material_bytes)
        throw std::runtime_error("line " + std::to_string(r.line) + ": hex payload must be even-length and at most 8 MiB");
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::vector<std::uint8_t> bytes;
    bytes.reserve(hex.size() / 2);
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        const int a = digit(hex[i]), b = digit(hex[i + 1]);
        if (a < 0 || b < 0) throw std::runtime_error("line " + std::to_string(r.line) + ": invalid hex payload");
        bytes.push_back(static_cast<std::uint8_t>((a << 4) | b));
    }
    return bytes;
}

struct Result {
    std::string op;
    bool ok = false;
    std::string error;
    std::string extra;
    Device allocation = Device::cpu;
    Device execution = Device::cpu;
    bool host_copy = false;
};

void emit(std::ostream& out, Device requested, const std::vector<Result>& results,
          std::size_t retained, bool parse_error = false) {
    const bool ok = !parse_error && std::all_of(results.begin(), results.end(), [](const Result& result) { return result.ok; });
    out << "{\"schema\":\"cxc.gpu-stage.v1\",\"ok\":" << (ok ? "true" : "false")
        << ",\"stage\":\"resident-session\",\"requested\":";
    json_string(out, device_name(requested));
    out << ",\"retainedBytes\":" << retained << ",\"operations\":[";
    for (std::size_t i = 0; i < results.size(); ++i) {
        if (i) out << ',';
        const auto& r = results[i];
        out << "{\"op\":"; json_string(out, r.op); out << ",\"ok\":" << (r.ok ? "true" : "false");
        if (!r.ok) { out << ",\"error\":"; json_string(out, r.error); }
        if (!r.extra.empty()) out << ',' << r.extra;
        if (r.op == "classify") {
            out << ",\"allocation\":"; json_string(out, device_name(r.allocation));
            out << ",\"execution\":"; json_string(out, device_name(r.execution));
            out << ",\"hostCopyPerformed\":" << (r.host_copy ? "true" : "false");
        }
        out << '}';
    }
    out << "]}\n";
}

// Shared by the script and stream entry points. reply_bytes tracks the existing
// script payload allowance, and is reset for each streaming operation.
Result dispatch(const Row& row, ResidentSession& session, Device requested,
                std::size_t& reply_bytes) {
    const auto& cmd = row.words[0];
    Result r; r.op = cmd;
    std::string error;
    try {
        if (cmd == "put") {
            exact(row, 4); const auto id = field(row, 1), gen = field(row, 2);
            auto bytes = decode_hex(row, row.words[3]);
            r.ok = session.put({id}, gen, bytes.empty() ? nullptr : bytes.data(), bytes.size(), error);
            if (!r.ok) r.error = error;
        } else if (cmd == "info") {
            exact(row, 2); ResidentSession::MaterialInfo info;
            r.ok = session.info({field(row, 1)}, info, error);
            if (r.ok) {
                std::ostringstream x; x << "\"generation\":" << info.generation << ",\"size\":" << info.size << ",\"allocation\":\"" << device_name(info.allocation) << "\",\"selectedDevice\":" << info.selected_device;
                r.extra = x.str();
            } else r.error = error;
        } else if (cmd == "read") {
            exact(row, 5); const auto id = field(row, 1), gen = field(row, 2), off = field(row, 3), len = field(row, 4);
            if (len > max_material_bytes || off > (std::numeric_limits<std::size_t>::max)()) throw std::runtime_error("read range exceeds supported capacity");
            if (len > (max_reply_bytes - reply_bytes) / 2) throw std::runtime_error("script read reply budget exhausted");
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(len));
            r.ok = session.read({id}, gen, static_cast<std::size_t>(off), bytes.empty() ? nullptr : bytes.data(), bytes.size(), error);
            if (r.ok) {
                static constexpr char h[] = "0123456789abcdef"; std::string encoded; encoded.reserve(bytes.size() * 2);
                for (auto b : bytes) { encoded.push_back(h[b >> 4]); encoded.push_back(h[b & 15]); }
                reply_bytes += encoded.size();
                r.extra = "\"bytes\":\"" + encoded + "\"";
            } else r.error = error;
        } else if (cmd == "classify") {
            exact(row, 3); auto classified = session.classify_retained({field(row, 1)}, field(row, 2), requested);
            r.ok = static_cast<bool>(classified);
            if (r.ok) { r.execution = classified.used; r.allocation = classified.value.allocation; r.host_copy = classified.value.host_copy_performed; r.extra = "\"byteCount\":" + std::to_string(classified.value.bytes.size()); }
            else r.error = classified.error;
        } else if (cmd == "classify-batch") {
            if (row.words.size() < 3 || (row.words.size() - 1) % 2 || row.words.size() > 129)
                throw std::runtime_error("classify-batch expects one to 64 explicit id/generation pairs");
            std::vector<ResidentBatchStage::Request> requests;
            for (std::size_t index = 1; index < row.words.size(); index += 2)
                requests.push_back({{field(row, index)}, field(row, index + 1)});
            auto batch = ResidentBatchStage(session, 64).execute(requests, requested);
            std::ostringstream data; data << "\"items\":[";
            r.ok = true;
            for (std::size_t i = 0; i < batch.size(); ++i) {
                if (i) data << ',';
                const auto& item = batch[i];
                const bool classified = item.status == ResidentBatchStage::Status::classified;
                if (!classified) r.ok = false;
                data << "{\"id\":" << item.request.id.value << ",\"generation\":" << item.request.generation << ",\"status\":";
                json_string(data, classified ? "classified" :
                    item.status == ResidentBatchStage::Status::stale_generation ? "stale-generation" :
                    item.status == ResidentBatchStage::Status::missing_material ? "missing-material" :
                    item.status == ResidentBatchStage::Status::cancelled ? "cancelled" :
                    item.status == ResidentBatchStage::Status::session_closed ? "session-closed" :
                    item.status == ResidentBatchStage::Status::batch_limit_exceeded ? "batch-limit-exceeded" : "failed");
                data << ",\"byteCount\":" << item.bytes.size() << ",\"execution\":";
                json_string(data, device_name(item.execution));
                data << ",\"allocation\":"; json_string(data, device_name(item.allocation));
                data << ",\"hostCopyPerformed\":" << (item.host_copy_performed ? "true" : "false");
                if (!item.error.empty()) { data << ",\"error\":"; json_string(data, item.error); }
                data << '}';
            }
            data << ']'; r.extra = data.str();
            if (!r.ok) r.error = "one or more batch materials could not be classified";
        } else if (cmd == "lowir-facts") {
            exact(row, 3);
            ResidentLowirAnalysisJob job(session, {field(row, 1)}, field(row, 2));
            r.ok = job.execute(requested);
            if (r.ok) {
                std::string report;
                if (!write_lowir_facts_json(report, max_reply_bytes - reply_bytes,
                                           *job.report(), "<resident-lowir>"))
                    throw std::runtime_error("resident LowIR report exceeds reply budget");
                reply_bytes += report.size();
                r.extra = "\"hostCopyPerformed\":" + std::string(job.host_transfer_performed() ? "true" : "false") + ",\"facts\":" + report;
            } else r.error = job.error();
        } else if (cmd == "drop") {
            exact(row, 2); r.ok = session.drop({field(row, 1)}, error); if (!r.ok) r.error = error;
        } else if (cmd == "cancel") {
            exact(row, 1); session.request_cancel(); r.ok = true;
        } else if (cmd == "clear-cancel") {
            exact(row, 1); session.clear_cancel(); r.ok = true;
        } else if (cmd == "close") {
            exact(row, 1); r.ok = session.close(error); if (!r.ok) r.error = error;
        } else throw std::runtime_error("line " + std::to_string(row.line) + ": unknown operation " + cmd);
    } catch (const std::exception& e) { r.ok = false; r.error = e.what(); }
    return r;
}

// Consume an entire physical line while keeping at most max_line_bytes.
// An oversized command can therefore be rejected without losing the next one.
enum class LineStatus { line, oversized, end, failure };
LineStatus read_line(std::istream& input, std::string& line) {
    line.clear();
    bool oversized = false;
    for (;;) {
        const auto ch = input.get();
        if (ch == std::char_traits<char>::eof()) {
            if (input.bad() || (!input.eof() && input.fail())) return LineStatus::failure;
            if (oversized) return LineStatus::oversized;
            return line.empty() ? LineStatus::end : LineStatus::line;
        }
        if (ch == '\n') return oversized ? LineStatus::oversized : LineStatus::line;
        if (line.size() == max_line_bytes) oversized = true;
        else if (!oversized) line.push_back(static_cast<char>(ch));
    }
}

Result failure_result(const std::string& op, const std::string& error) {
    Result r; r.op = op; r.error = error; return r;
}

// Buffer a bounded reply before writing it, so an oversized result never leaves
// a partial JSON line on the caller's stream.
bool emit_line(std::ostream& output, Device requested, const Result& result,
               std::size_t retained) {
    std::ostringstream reply;
    emit(reply, requested, {result}, retained);
    auto line = reply.str();
    if (line.size() > max_reply_bytes) {
        std::ostringstream replacement;
        emit(replacement, requested, {failure_result("reply", "reply exceeds 32 MiB")}, retained);
        line = replacement.str();
        output << line << std::flush;
        return false;
    }
    output << line << std::flush;
    return static_cast<bool>(output);
}
} // namespace

int run_resident_session_cli(const std::string& script, Device requested, std::ostream& output) {
    std::vector<Result> results;
    std::size_t retained = 0;
    try {
        const auto rows = parse_rows(script);
        if (rows.empty()) throw std::runtime_error("script requires first row: budget <bytes>");
        ResidentSession session(parse_budget(rows.front()), requested);
        std::size_t reply_bytes = 0;
        for (std::size_t ri = 1; ri < rows.size(); ++ri) {
            results.push_back(dispatch(rows[ri], session, requested, reply_bytes));
            retained = session.resident_bytes();
        }
        retained = session.resident_bytes();
        emit(output, requested, results, retained);
        for (const auto& r : results) if (!r.ok) return 1;
        return output ? 0 : 1;
    } catch (const std::exception& e) {
        results.clear(); results.push_back(failure_result("script", e.what()));
        emit(output, requested, results, retained, true);
        return 1;
    }
}

int run_resident_session_stream(std::istream& input, Device requested, std::ostream& output) {
    std::string line;
    std::size_t number = 0;
    std::size_t budget = 0;
    try {
        for (;;) {
            const auto status = read_line(input, line);
            ++number;
            if (status == LineStatus::failure) throw std::runtime_error("input read failed");
            if (status == LineStatus::end) throw std::runtime_error("script requires first row: budget <bytes>");
            if (status == LineStatus::oversized) throw std::runtime_error("line " + std::to_string(number) + " exceeds 16 KiB");
            auto row = parse_line(line, number);
            if (row.words.empty()) continue;
            budget = parse_budget(row);
            break;
        }
    } catch (const std::exception& e) {
        emit_line(output, requested, failure_result("script", e.what()), 0);
        return 1;
    }

    ResidentSession session(budget, requested);
    bool failed = false;
    for (;;) {
        const auto status = read_line(input, line);
        if (status == LineStatus::end) break;
        ++number;
        if (status == LineStatus::failure) {
            emit_line(output, requested, failure_result("stream", "input read failed"), session.resident_bytes());
            failed = true;
            break;
        }
        Result result;
        if (status == LineStatus::oversized) {
            result = failure_result("line", "line " + std::to_string(number) + " exceeds 16 KiB");
        } else {
            auto row = parse_line(line, number);
            if (row.words.empty()) continue;
            std::size_t reply_bytes = 0;
            result = dispatch(row, session, requested, reply_bytes);
        }
        const bool closed = result.op == "close" && result.ok;
        if (!result.ok) failed = true;
        if (!emit_line(output, requested, result, session.resident_bytes())) {
            failed = true;
            if (!output) break;
        }
        if (closed) break;
    }
    return failed || !output ? 1 : 0;
}

} } // namespace cxc::gpu_compile
