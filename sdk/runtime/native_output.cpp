// SPDX-License-Identifier: Apache-2.0
#include "include/cx/native_output.hpp"

namespace cx::native {
namespace {
OutputStream out(StandardOutput::output);
OutputStream err(StandardOutput::error);
}
OutputStream::OutputStream(FILE* file) noexcept
    : borrowed_(file),standard_(StandardOutput::output),is_standard_(false),
      status_(file?OutputStatus::ok:OutputStatus::invalid_input) {}
bool OutputStream::good() const noexcept {return status_==OutputStatus::ok;}
OutputStream::operator bool() const noexcept {return good();}
OutputStatus OutputStream::status() const noexcept {return status_;}
FILE* OutputStream::file() const noexcept {
    if(!is_standard_)return borrowed_;
    if(standard_==StandardOutput::output)return cx_stdio_stdout();
    if(standard_==StandardOutput::error)return cx_stdio_stderr();
    return nullptr;
}
void OutputStream::fail(OutputStatus value) noexcept {
    if(good())status_=value;
}
OutputStream& OutputStream::write(const char* data,__SIZE_TYPE__ count) noexcept {
    if(!good()||!count)return *this;
    if(!data||count>__PTRDIFF_MAX__) {
        fail(OutputStatus::invalid_input);return *this;
    }
    FILE* sink=file();
    if(!sink||::fwrite(data,1,count,sink)!=count)fail(OutputStatus::io_error);
    return *this;
}
OutputStream& OutputStream::text(const char* value) noexcept {
    if(!good())return *this;
    if(!value) {fail(OutputStatus::invalid_input);return *this;}
    __SIZE_TYPE__ count=0;
    while(count<text_limit && value[count])++count;
    if(count==text_limit) {fail(OutputStatus::invalid_input);return *this;}
    return write(value,count);
}
OutputStream& OutputStream::character(char value) noexcept {
    return write(&value,1);
}
OutputStream& OutputStream::decimal(unsigned long long magnitude,bool negative) noexcept {
    if(!good())return *this;
    // At most 20 uint64 decimal digits plus a sign; fixed stack storage,
    // no allocation or sign overflow even for LLONG_MIN.
    char digits[21];unsigned first=sizeof(digits);
    do {
        digits[--first]=char('0'+magnitude%10ULL);
        magnitude/=10ULL;
    } while(magnitude);
    if(negative)digits[--first]='-';
    return write(digits+first,sizeof(digits)-first);
}
OutputStream& OutputStream::signed_decimal(long long value) noexcept {
    const bool negative=value<0;
    const auto unsigned_value=static_cast<unsigned long long>(value);
    return decimal(negative?0ULL-unsigned_value:unsigned_value,negative);
}
OutputStream& OutputStream::unsigned_decimal(unsigned long long value) noexcept {
    return decimal(value,false);
}
OutputStream& OutputStream::boolean(bool value) noexcept {
    return character(value?'1':'0');
}
OutputStream& OutputStream::flush() noexcept {
    FILE* sink=file();
    if(!sink||::fflush(sink)!=0)fail(OutputStatus::io_error);
    return *this;
}
OutputStream& standard_output() noexcept {return out;}
OutputStream& standard_error() noexcept {return err;}
bool output_good(const OutputStream& sink) noexcept {return sink.good();}
bool output_write(OutputStream& sink,const char* data,__SIZE_TYPE__ count) noexcept {
    return sink.write(data,count).good();
}
bool output_text(OutputStream& sink,const char* value) noexcept {
    return sink.text(value).good();
}
bool output_signed_decimal(OutputStream& sink,long long value) noexcept {
    return sink.signed_decimal(value).good();
}
bool output_unsigned_decimal(OutputStream& sink,unsigned long long value) noexcept {
    return sink.unsigned_decimal(value).good();
}
bool output_flush(OutputStream& sink) noexcept {return sink.flush().good();}
bool flush_standard_output() noexcept {
    out.flush();
    err.flush();
    const int all=::fflush(nullptr);
    return out.good()&&err.good()&&all==0;
}
} // namespace cx::native
