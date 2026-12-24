#include "native/link/link_facts_json.h"

#include <cassert>
#include <iomanip>
#include <sstream>
#include <streambuf>
#include <string>

namespace {

class FailingBuffer : public std::streambuf
{
protected:
    int_type overflow(int_type) override { return traits_type::eof(); }
};

void test_sample_report()
{
    native::LinkStats stats;
    stats.device_symbol_cpu = 12;
    stats.device_symbol_gpu = 34;
    stats.device_archive_cpu_queries = 2;
    stats.device_archive_gpu_queries = 3;
    stats.device_archive_selected_members = 7;
    stats.device_relocation_cpu = 100;
    stats.device_relocation_gpu = 200;
    stats.device_relocation_pc64_cpu = 4;
    stats.device_relocation_pc64_gpu = 5;
    stats.device_relocation_fallback_sections = 1;

    native::DeviceRelocationBatch completed;
    completed.section = ".text.\"quoted\"\\path\n";
    completed.requested = native::link::RelocationDevice::gpu;
    completed.used = native::link::RelocationDevice::gpu;
    completed.completed = true;
    stats.device_batches.push_back(completed);

    native::DeviceRelocationBatch fallback;
    fallback.section = ".data";
    fallback.requested = native::link::RelocationDevice::gpu;
    fallback.fallback = true;
    fallback.reason = "bad\t\"input\"\\\n";
    fallback.reason.push_back('\x01');
    stats.device_batches.push_back(fallback);

    std::ostringstream out;
    out << std::hex << std::showbase;
    const bool ok = native::link::emit_link_facts(out, native::link::RelocationDevice::gpu, stats);
    assert(ok);
    const std::string expected =
        "{\"schema\":\"cxc.native-link-facts.v1\",\"requested\":\"gpu\","
        "\"symbols\":{\"cpu\":12,\"gpu\":34},"
        "\"archives\":{\"cpu\":2,\"gpu\":3,\"selectedMembers\":7},"
        "\"relocations\":{\"cpu\":100,\"gpu\":200,\"pc64Cpu\":4,\"pc64Gpu\":5,\"fallbackSections\":1},"
        "\"sectionBatches\":[{\"section\":\".text.\\\"quoted\\\"\\\\path\\u000a\","
        "\"requested\":\"gpu\",\"device\":\"gpu\",\"completed\":true,\"fallback\":false},"
        "{\"section\":\".data\",\"requested\":\"gpu\",\"device\":\"none\","
        "\"completed\":false,\"fallback\":true,\"reason\":\"bad\\u0009\\\"input\\\"\\\\\\u000a\\u0001\"}]}";
    assert(out.str() == expected);
}

void test_empty_report_and_stream_failure()
{
    native::LinkStats stats;
    std::ostringstream out;
    const bool ok = native::link::emit_link_facts(out, native::link::RelocationDevice::cpu, stats);
    assert(ok);
    assert(out.str() ==
        "{\"schema\":\"cxc.native-link-facts.v1\",\"requested\":\"cpu\","
        "\"symbols\":{\"cpu\":0,\"gpu\":0},"
        "\"archives\":{\"cpu\":0,\"gpu\":0,\"selectedMembers\":0},"
        "\"relocations\":{\"cpu\":0,\"gpu\":0,\"pc64Cpu\":0,\"pc64Gpu\":0,\"fallbackSections\":0},"
        "\"sectionBatches\":[]}");

    FailingBuffer buffer;
    std::ostream failing(&buffer);
    const bool written = native::link::emit_link_facts(failing, native::link::RelocationDevice::cpu, stats);
    assert(!written);
}

} // namespace

int main()
{
    test_sample_report();
    test_empty_report_and_stream_failure();
}
