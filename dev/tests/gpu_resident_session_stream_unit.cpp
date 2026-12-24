#include "../src/gpu_compile/resident_session_cli.hpp"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

namespace {
using cxc::gpu_compile::Device;
using cxc::gpu_compile::run_resident_session_stream;

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

class FlushedOutput final : public std::stringbuf {
public:
    std::size_t flushes = 0;
    int sync() override { ++flushes; return std::stringbuf::sync(); }
};

std::string operation_line(std::istream& input, const char* op, bool ok,
                           std::size_t retained) {
    std::string line;
    require(static_cast<bool>(std::getline(input, line)), "missing reply");
    require(line.find("\"schema\":\"cxc.gpu-stage.v1\"") != std::string::npos, "schema");
    require(line.find("\"stage\":\"resident-session\"") != std::string::npos, "stage");
    require(line.find("\"requested\":\"cpu\"") != std::string::npos, "device");
    require(line.find(std::string("\"op\":\"") + op + "\"") != std::string::npos, "operation");
    const std::string flag = ok ? "\"ok\":true" : "\"ok\":false";
    const auto first = line.find(flag);
    require(first != std::string::npos && line.find(flag, first + flag.size()) != std::string::npos, "operation status");
    require(line.find("\"retainedBytes\":" + std::to_string(retained) + ",") != std::string::npos, "retained bytes");
    return line;
}

void successive_operations() {
    std::istringstream input(
        "budget 8\n"
        "put 17 1 0041ff\n"
        "info 17\n"
        "read 17 1 1 2\n"
        "classify 17 1\n"
        "drop 17\n"
        "close\n"
        "put 99 1 aa\n");
    FlushedOutput buffer;
    std::ostream output(&buffer);
    require(run_resident_session_stream(input, Device::cpu, output) == 0, "successful session");
    require(buffer.flushes == 6, "each reply flushed");
    std::istringstream replies(buffer.str());
    operation_line(replies, "put", true, 3);
    auto info = operation_line(replies, "info", true, 3);
    require(info.find("\"generation\":1,\"size\":3") != std::string::npos, "info fields");
    auto read = operation_line(replies, "read", true, 3);
    require(read.find("\"bytes\":\"41ff\"") != std::string::npos, "read bytes");
    auto classify = operation_line(replies, "classify", true, 3);
    require(classify.find("\"byteCount\":3") != std::string::npos, "classification length");
    require(classify.find("\"execution\":\"cpu\"") != std::string::npos, "classification device");
    operation_line(replies, "drop", true, 0);
    operation_line(replies, "close", true, 0);
    std::string extra;
    require(!std::getline(replies, extra), "no replies after close");
    std::string remaining;
    require(static_cast<bool>(std::getline(input, remaining)) && remaining == "put 99 1 aa", "input after close remains caller owned");
}

void malformed_recovery() {
    std::istringstream input(
        "# header\n\n budget 4\n"
        "put 2 1 ab\n"
        "put 2 2 zz\n"
        "read 2 1\n"
        "unknown\n" + std::string(17000, 'x') + "\n"
        "read 2 1 0 1\n"
        "close extra\n"
        "close\n");
    FlushedOutput buffer;
    std::ostream output(&buffer);
    require(run_resident_session_stream(input, Device::cpu, output) != 0, "errors affect exit status");
    require(buffer.flushes == 8, "recovery replies flushed");
    std::istringstream replies(buffer.str());
    operation_line(replies, "put", true, 1);
    operation_line(replies, "put", false, 1);
    operation_line(replies, "read", false, 1);
    operation_line(replies, "unknown", false, 1);
    operation_line(replies, "line", false, 1);
    auto read = operation_line(replies, "read", true, 1);
    require(read.find("\"bytes\":\"ab\"") != std::string::npos, "failed put preserves generation");
    operation_line(replies, "close", false, 1);
    operation_line(replies, "close", true, 0);
}

void eof_close() {
    std::istringstream input("budget 4\nput 1 7 cafe\ninfo 1");
    FlushedOutput buffer;
    std::ostream output(&buffer);
    require(run_resident_session_stream(input, Device::cpu, output) == 0, "EOF completes session");
    require(buffer.flushes == 2, "EOF has no synthetic command reply");
    std::istringstream replies(buffer.str());
    operation_line(replies, "put", true, 2);
    auto info = operation_line(replies, "info", true, 2);
    require(info.find("\"generation\":7,\"size\":2") != std::string::npos, "unterminated final line");
}

void cancel_and_generation() {
    std::istringstream input(
        "budget 4\nput 1 2 aa\nput 1 2 bb\n"
        "read 1 1 0 1\ncancel\nclassify 1 2\n"
        "clear-cancel\nread 1 2 0 1\nclose\n");
    std::ostringstream output;
    require(run_resident_session_stream(input, Device::cpu, output) != 0, "operation failures");
    std::istringstream replies(output.str());
    operation_line(replies, "put", true, 1);
    operation_line(replies, "put", false, 1);
    operation_line(replies, "read", false, 1);
    operation_line(replies, "cancel", true, 1);
    operation_line(replies, "classify", false, 1);
    operation_line(replies, "clear-cancel", true, 1);
    auto read = operation_line(replies, "read", true, 1);
    require(read.find("\"bytes\":\"aa\"") != std::string::npos, "generation preserved");
    operation_line(replies, "close", true, 0);
}

void invalid_budget() {
    std::istringstream input("budget 8388609\nput 1 1 aa\n");
    std::ostringstream output;
    require(run_resident_session_stream(input, Device::cpu, output) != 0, "invalid budget");
    std::istringstream replies(output.str());
    operation_line(replies, "script", false, 0);
    std::string remaining;
    require(static_cast<bool>(std::getline(input, remaining)) && remaining == "put 1 1 aa", "budget failure stops input");
}
} // namespace

int main() {
    successive_operations();
    malformed_recovery();
    eof_close();
    cancel_and_generation();
    invalid_budget();
    return 0;
}
