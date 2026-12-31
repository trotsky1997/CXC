// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace {
struct Buffer final : std::streambuf {
    bool reject = false;
    bool raise = false;
    int calls = 0;
    std::streamsize xsputn(const char*, std::streamsize n) override {
        ++calls;
        if (raise) throw std::runtime_error("original");
        return reject ? n - 1 : n;
    }
    int_type overflow(int_type c) override {
        if (raise) throw 11;
        return reject ? traits_type::eof() : c;
    }
    int sync() override {
        if (raise) throw 19;
        return reject ? -1 : 0;
    }
    int_type underflow() override { throw 23; }
};

int mask_changes() {
    std::ostream empty(nullptr);
    if (!empty.bad() || empty.exceptions()) return 1;
    try { empty.exceptions(std::ios::badbit); return 2; }
    catch (const std::ios_base::failure& ex) {
        if (ex.code() != std::make_error_code(std::io_errc::stream)) return 3;
    }
    if (empty.exceptions() != std::ios::badbit || !empty.bad()) return 4;
    try { empty.clear(); return 5; } catch (const std::ios_base::failure&) {}
    Buffer buffer;
    if (empty.rdbuf(&buffer) || !empty.good()) return 6;
    empty.setstate(std::ios::failbit);
    try { empty.exceptions(std::ios::failbit); return 7; } catch (const std::ios_base::failure&) {}
    if (empty.rdstate() != std::ios::failbit || empty.exceptions() != std::ios::failbit) return 8;
    empty.exceptions(std::ios::goodbit);
    if (!empty.fail()) return 9;
    empty.clear();
    empty.exceptions(std::ios::eofbit);
    try { empty.setstate(std::ios::eofbit); return 10; } catch (const std::ios_base::failure&) {}
    if (!empty.eof() || empty.fail()) return 11;
    return 0;
}

int output_errors() {
    Buffer buffer;
    std::ostream out(&buffer);
    buffer.reject = true;
    out.write("ab", 2);
    if (out.rdstate() != std::ios::badbit || buffer.calls != 1) return 12;
    out.clear();
    out.exceptions(std::ios::badbit | std::ios::failbit);
    try { out.write("ab", 2); return 13; } catch (const std::ios_base::failure&) {}
    if (out.rdstate() != std::ios::badbit) return 14;
    out.clear();
    try { out.flush(); return 15; } catch (const std::ios_base::failure&) {}
    if (!out.bad()) return 16;
    out.clear();
    buffer.raise = true;
    try { out.write("ab", 2); return 17; }
    catch (const std::runtime_error& ex) { if (std::string(ex.what()) != "original") return 18; }
    if (!out.bad()) return 19;
    out.clear();
    try { out.flush(); return 20; } catch (int code) { if (code != 19) return 21; }
    if (!out.bad()) return 22;
    out.clear();
    try { out.put('x'); return 23; } catch (int code) { if (code != 11) return 24; }
    if (!out.bad()) return 25;
    out.clear();
    out.exceptions(std::ios::failbit);
    out.write("ab", 2);
    if (out.rdstate() != std::ios::badbit) return 26;
    try { out.write("ab", 2); return 39; } catch (const std::ios_base::failure&) {}
    if (out.rdstate() != (std::ios::badbit | std::ios::failbit) || buffer.calls != 4) return 40;
    out.clear();
    try { out << &buffer; return 41; } catch (int code) { if (code != 23) return 43; }
    if (out.rdstate() != std::ios::failbit) return 44;
    out.clear();
    buffer.raise = false;
    buffer.reject = false;
    out.write("ab", 2).flush();
    if (!out.good() || buffer.calls != 5) return 27;
    return 0;
}

int masks_follow_state() {
    std::ostringstream left, right;
    left.exceptions(std::ios::badbit);
    right.exceptions(std::ios::failbit);
    left.setstate(std::ios::failbit);
    left.swap(right);
    if (left.exceptions() != std::ios::failbit || !left.good()) return 28;
    if (right.exceptions() != std::ios::badbit || right.rdstate() != std::ios::failbit) return 29;
    std::ostringstream moved(std::move(right));
    if (moved.exceptions() != std::ios::badbit || moved.rdstate() != std::ios::failbit) return 30;
    moved.clear();
    moved << "ok";
    if (!moved.good() || moved.str() != "ok") return 31;
    return 0;
}

int input_errors() {
    std::istringstream bad_number("q");
    int value = 42;
    bad_number.exceptions(std::ios::failbit);
    try { bad_number >> value; return 32; } catch (const std::ios_base::failure&) {}
    if (bad_number.rdstate() != std::ios::failbit) return 33;
    Buffer buffer;
    std::istream input(&buffer);
    input.exceptions(std::ios::badbit);
    try { input.peek(); return 34; } catch (int code) { if (code != 23) return 35; }
    if (!input.bad()) return 36;
    return 0;
}

int unitbuf_failure() {
    Buffer buffer;
    std::ostream out(&buffer);
    out.exceptions(std::ios::badbit);
    out.setf(std::ios::unitbuf);
    {
        std::ostream::sentry guard(out);
        buffer.reject = true;
    }
    if (!out.bad()) return 37;
    out.clear();
    {
        std::ostream::sentry guard(out);
        buffer.raise = true;
    }
    if (!out.bad()) return 38;
    return 0;
}
}

int main() {
    if (int rc = mask_changes()) return rc;
    if (int rc = output_errors()) return rc;
    if (int rc = masks_follow_state()) return rc;
    if (int rc = input_errors()) return rc;
    if (int rc = unitbuf_failure()) return rc;
    return 42;
}
