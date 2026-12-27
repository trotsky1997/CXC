#include "stages.hpp"
#include "utf8_columns.hpp"
#include "source_line_index.hpp"
#include "identifier_runs.hpp"
#include "numeric_token_runs.hpp"
#include "punctuator_columns.hpp"
#include "scope_name_queries.hpp"
#include "lexical_state_columns.hpp"
#include "qualified_type_queries.hpp"
#include "qualified_type_cuda.hpp"
#include "strict_fact_partitions.hpp"
#include "raw_literal_regions.hpp"
#include "lexical_comment_boundaries.hpp"
#include "native_source_positions_gpu.hpp"
#include "fma_codegen.hpp"
#include "integer_mul_add_codegen.hpp"
#include "integer_compare_select_codegen.hpp"
#include "coff_leaf_codegen.hpp"
#include "coff_lowir_leaf.hpp"
#include "elf_lowir_leaf.hpp"
#include "native/object/coff_object.h"
#include "coff_native_symbol_material.hpp"
#include "native/link/coff_pe_link.h"
#include "coff_link_candidate_report.hpp"
#include "coff_native_archive_link_plan.hpp"
#include "native/object/coff_archive_reader.h"
#include "float_minmax_codegen.hpp"
#include "integer_abs_codegen.hpp"
#include "float_copysign_codegen.hpp"
#include "pointer_offset_codegen.hpp"
#include "resident_artifact_leases.hpp"
#include <map>
#include "rotate_codegen.hpp"
#include "byte_swap_codegen.hpp"
#include "float_abs_codegen.hpp"
#include "wide_compare_const_codegen.hpp"
#include "direct_call_codegen.hpp"
#include "direct_call_cuda.hpp"
#include "aarch64_branch_relocation_cuda.hpp"
#include "compound_integer_leaf.hpp"
#include "scalar_load_leaf_codegen.hpp"
#include "scalar_store_leaf_codegen.hpp"
#include "aarch64_branch_relocation.hpp"
#include <type_traits>
#include "reachability.hpp"
#include "relocation.hpp"
#include "use_def.hpp"
#include "brackets.hpp"
#include "type_queries.hpp"
#include "resident.hpp"
#include "lowir_facts.hpp"
#include "support/byte_output.h"
#include "link_symbols_cli.hpp"
#include "resident_session_cli.hpp"
#include "resident_dependency_graph.hpp"
#include "resident_stage_dependencies.hpp"
#include "integer_block_codegen.hpp"
#include "lowir/text_reader.h"

#include <array>
#include <charconv>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <sstream>
#include <string>
#include <vector>

namespace {
using namespace cxc::gpu_compile;
constexpr std::uintmax_t max_source_size = 16u * 1024u * 1024u;
constexpr std::size_t max_nodes = 100000;
constexpr std::size_t max_items = 1000000;
std::string command, input_path, output_path, symbol_name;
std::vector<std::string> import_library_paths;
Device requested = Device::automatic;

const char* device_name(Device value) {
    return value == Device::cpu ? "cpu" : value == Device::gpu ? "gpu" : "auto";
}
const char* class_name(ByteClass value) {
    const char* names[] = {"space", "newline", "identifier", "digit", "quote", "slash", "punctuation", "non_ascii"};
    const auto index = static_cast<std::size_t>(value);
    return index < 8 ? names[index] : "unknown";
}
void json_string(const std::string& value) {
    std::cout << '"';
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char ch : value) {
        switch (ch) {
        case '"': std::cout << "\\\""; break;
        case '\\': std::cout << "\\\\"; break;
        case '\b': std::cout << "\\b"; break;
        case '\f': std::cout << "\\f"; break;
        case '\n': std::cout << "\\n"; break;
        case '\r': std::cout << "\\r"; break;
        case '\t': std::cout << "\\t"; break;
        default:
            if (ch < 0x20) std::cout << "\\u00" << hex[ch >> 4] << hex[ch & 15];
            else std::cout << static_cast<char>(ch);
        }
    }
    std::cout << '"';
}
int fail(const std::string& message) {
    std::cout << "{\"schema\":\"cxc.gpu-stage.v1\",\"ok\":false,\"stage\":";
    json_string(command); std::cout << ",\"input\":"; json_string(input_path);
    std::cout << ",\"requested\":"; json_string(device_name(requested));
    std::cout << ",\"error\":"; json_string(message); std::cout << "}\n";
    return 1;
}
void begin_result(const char* stage, Device used) {
    std::cout << "{\"schema\":\"cxc.gpu-stage.v1\",\"ok\":true,\"stage\":";
    json_string(stage); std::cout << ",\"requested\":"; json_string(device_name(requested));
    std::cout << ",\"device\":"; json_string(device_name(used));
}
template<class T> void number_array(const std::vector<T>& values) {
    std::cout << '[';
    for (std::size_t i = 0; i < values.size(); ++i) { if (i) std::cout << ','; std::cout << static_cast<std::uint64_t>(values[i]); }
    std::cout << ']';
}
void hex_bytes(const std::uint8_t* bytes, std::size_t size) {
    constexpr char hex[] = "0123456789abcdef";
    std::cout << '"';
    for (std::size_t i = 0; i < size; ++i) std::cout << hex[bytes[i] >> 4] << hex[bytes[i] & 15];
    std::cout << '"';
}
std::uint64_t parse_unsigned(std::string token) {
    if (token.empty() || token[0] == '-' || token[0] == '+') throw std::runtime_error("expected unsigned integer");
    int base = 10;
    if (token.size() > 2 && token[0] == '0' && (token[1] == 'x' || token[1] == 'X')) { token.erase(0, 2); base = 16; }
    std::uint64_t value = 0;
    const auto parsed = std::from_chars(token.data(), token.data() + token.size(), value, base);
    if (token.empty() || parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size())
        throw std::runtime_error("invalid or overflowing unsigned integer");
    return value;
}
class Input {
    const std::string& text_;
    std::size_t cursor_ = 0, token_start_ = 0;
public:
    explicit Input(const std::string& text) : text_(text) {}
    [[noreturn]] void error(const std::string& message) const {
        throw std::runtime_error("input byte " + std::to_string(token_start_) + ": " + message);
    }
    void skip() {
        for (;;) {
            while (cursor_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[cursor_]))) ++cursor_;
            if (cursor_ >= text_.size() || text_[cursor_] != '#') return;
            while (cursor_ < text_.size() && text_[cursor_] != '\n') ++cursor_;
        }
    }
    std::string token() {
        skip(); token_start_ = cursor_;
        while (cursor_ < text_.size() && !std::isspace(static_cast<unsigned char>(text_[cursor_])) && text_[cursor_] != '#') ++cursor_;
        if (cursor_ == token_start_) error("unexpected end of input");
        return text_.substr(token_start_, cursor_ - token_start_);
    }
    std::uint64_t unsigned_value() {
        const auto text = token();
        try { return parse_unsigned(text); } catch (const std::exception& ex) { error(ex.what()); }
    }
    std::size_t count(std::size_t maximum, const char* label) {
        const auto value = unsigned_value();
        if (value > maximum) error(std::string(label) + " exceeds supported capacity");
        return static_cast<std::size_t>(value);
    }
    std::int64_t signed_value() {
        auto text = token(); bool negative = !text.empty() && text[0] == '-';
        if (negative || (!text.empty() && text[0] == '+')) text.erase(0, 1);
        std::uint64_t magnitude;
        try { magnitude = parse_unsigned(text); } catch (const std::exception& ex) { error(ex.what()); }
        if (magnitude > (negative ? UINT64_C(9223372036854775808) : UINT64_C(9223372036854775807))) error("signed integer overflows int64");
        if (negative && magnitude == UINT64_C(9223372036854775808)) return INT64_MIN;
        return negative ? -static_cast<std::int64_t>(magnitude) : static_cast<std::int64_t>(magnitude);
    }
    IntegerType integer_type() {
        const auto name = token();
        if (name.size() < 2 || (name[0] != 'i' && name[0] != 'u')) error("integer type must be i8/u8/i16/u16/i32/u32/i64/u64");
        std::uint64_t width;
        try { width = parse_unsigned(name.substr(1)); } catch (const std::exception& ex) { error(ex.what()); }
        if (width != 8 && width != 16 && width != 32 && width != 64) error("unsupported lowered integer width");
        return {name[0] == 'i' ? IntegerSign::signed_integer : IntegerSign::unsigned_integer, static_cast<std::uint8_t>(width)};
    }
    void end() { skip(); token_start_ = cursor_; if (cursor_ != text_.size()) error("unexpected trailing input"); }
};
void usage() {
    std::cout << "Usage: cxc-gpu-stage STAGE [--device cpu|gpu|auto] INPUT\n"
        "  classify       source bytes; --tokens emits per-byte classes\n"
        "  utf8           source bytes; Unicode flag/line/column arrays\n"
        "  source-lines   source bytes; logical line spans\n"
        "  lexical-states source bytes; comment/literal states and unsupported forms\n"
        "  raw-literals   source bytes; raw string body bounds\n"
        "  comment-boundaries source bytes; physical comment end offsets\n"
        "  physical-positions source bytes; byte/UTF16 line-end positions\n"
        "  strict-flow    nodes; each row offset then generate/kill/use/predecessor lists\n"
        "  qualified-types count; each row: mode source(base,cv,ref,depth,cv...) target(same)\n"
        "  identifier-runs source bytes; identifier candidate spans\n"
        "  numbers        source bytes; pp-number candidate spans\n"
        "  punctuators    source bytes; punctuator candidate columns\n"
        "  scope-names    name-count scope-count row-count query-count capacity; parents/flags, name/scope/symbol rows, name/scope queries\n"
        "  flow           nodes; each row: generate kill predecessor-count predecessor-ids\n"
        "  reachability   nodes entry-count entry-ids; each row: predecessor-count predecessor-ids\n"
        "  relocate       section-size section-address count; rows: abs64|pc32 symbol addend offset\n"
        "  use-def        value-count instruction-count; rows: definition|none operand-count operand-ids\n"
        "  brackets       group-count; each group: token-count then delimiter source-offset pairs\n"
        "  representable  count; rows: i8|u8|i16|u16|i32|u32|i64|u64 mathematical-integer\n"
        "  type-equality  count; rows: lowered-integer-type lowered-integer-type\n"
        "  integer-conversion  count; rows: lowered-integer-type lowered-integer-type\n"
        "  resident       source bytes; bounded device-buffer write/read, emits hex bytes\n"
        "  leaf-encode    target abi op width [amount|predicate constant|symbol-id|integer-block inputs]\n"
        "  coff-link-symbols newline-separated local AMD64 COFF object paths\n"
        "  coff-object-info AMD64 COFF relocatable object; symbol and section inventory\n"
        "  coff-archive-info local COFF archive; member identities and types\n"
        "  coff-archive-link / coff-archive-rescan newline-separated local object and archive paths\n"
        "  coff-link-exe   newline-separated AMD64 objects and archives; --symbol ENTRY --output FILE for a native PE executable\n"
        "                  --import-library FILE adds named and ordinal DLL imports from a COFF import library\n"
        "  coff-lowir actual LowIR source; --symbol NAME --output FILE for Win64 compare/select or integer-block leaf\n"
        "  elf-lowir actual Linux x86-64/AArch64 LowIR source; --symbol NAME --output FILE (integer leaf or direct forwarding)\n"
        "  coff-leaf      symbol width predicate arity; use --output FILE for an AMD64 COFF object\n"
        "  relocate-aarch64 section-address section-size byte-values count; rows kind symbol offset addend\n"
        "  lowir-facts    normal LowIR text; per-function CFG/use-def/literal/type facts\n"
        "  link-symbols   decimal candidate rows: name object symbol binding weak-ref size alignment\n"
        "  link-object-symbols object count; each object: id object|archive member extracted section-count symbol-count;\n"
        "    section IDs; symbols: id name binding weak-ref size alignment none|section|absolute section-id\n"
        "  link-archive-plan same objects; archive count/members; group count, sequence|rescan count and object|archive indices\n"
        "  resident-session  local material script: budget/put/read/info/classify/drop/close\n"
        "  resident-session-stream  same session commands from stdin, one flushed JSON reply per command\n"
        "  resident-artifacts  owned publish/acquire/read/release/invalidate/drop/close script\n"
        "  resident-dependencies budget operation-count; put id generation deps-count dep-ids byte-count decimal-bytes; dirty, clean id generation, drop id, read id generation offset bytes, derive-byte-classes id generation count (id generation)...\n"
        "Numeric stage inputs accept decimal/0x integers and # comments.\n"
        "--max-rounds N applies to flow/reachability/lowir-facts (default 4096).\n"
        "--compile-device=cpu|gpu|auto is an alias for --device.\n"
        "--capabilities reports actual stage scope. Target ISA is independent.\n";
}

#ifdef CXC_GPU_CUDA
#define CXC_EXTENDED_DEVICE(fn) fn
#else
#define CXC_EXTENDED_DEVICE(fn) nullptr
#endif
template<class R,class CPU,class GPU,class Status>
bool emit_extended_leaf(const R& record,CPU cpu,GPU gpu_call,Status ok){
    using C=decltype(cpu(record));
    C code{};Device used=Device::cpu;
    if constexpr(!std::is_same_v<GPU,std::nullptr_t>){
        if(requested!=Device::cpu && gpu_call(&record,&code,1)==ok&&code.status==ok)used=Device::gpu;
    }
    if(used!=Device::gpu){
        if(requested==Device::gpu)return false;
        code=cpu(record);
    }
    if(code.status!=ok)return false;
    begin_result("leaf-encode",used);
    std::cout<<",\"bytes\":";hex_bytes(code.bytes,code.size);
    return true;
}
int execute(const std::string& source, bool tokens, std::uint32_t maximum_rounds) {
    if (command == "link-symbols") return run_link_symbols_cli(source, requested, std::cout);
    if (command == "link-object-symbols" || command == "link-archive-plan")
        return run_link_object_symbols_cli(source, requested, std::cout, command == "link-archive-plan");
    if (command == "resident-session") return run_resident_session_cli(source, requested, std::cout);
    if (command == "lowir-facts") {
        lowir::Program program;
        std::string error;
        if (!lowir::read_program_text(program,source,input_path,error)) return fail(error);
        const auto facts = analyze_lowir_facts(program,requested,maximum_rounds);
        if (!write_lowir_facts_json(cxc::support::byte_output::stdout_sink(),facts,input_path)) return 1;
        return facts.ok ? 0 : 1;
    }
    if(command=="coff-lowir" || command=="elf-lowir") {
        const bool elf=command=="elf-lowir";
        if(output_path.empty()||symbol_name.empty())return fail(command+" requires --symbol NAME and --output FILE");
        lowir::Program program;
        std::string error;
        if(!lowir::read_program_text(program,source,input_path,error))return fail(error);
        const auto identity=program.names.find(symbol_name.data(),static_cast<unsigned>(symbol_name.size()));
        if(!identity)return fail("Unknown LowIR symbol: "+symbol_name);
        const auto symbol=program.find_symbol(identity);
        auto object=elf?compile_elf_lowir_leaf(program,symbol,requested):compile_coff_lowir_leaf(program,symbol,requested);
        if(!object)return fail(object.error);
        std::ofstream output(std::filesystem::u8path(output_path),std::ios::binary|std::ios::trunc);
        if(!output)return fail("Cannot create object output");
        output.write(reinterpret_cast<const char*>(object.value.data()),static_cast<std::streamsize>(object.value.size()));
        output.close();
        if(!output)return fail("Object output failed");
        begin_result(command.c_str(),object.used);
        std::cout<<",\"symbol\":";
        json_string(symbol_name);
        std::cout<<",\"objectBytes\":"<<object.value.size()<<"}\n";
        return 0;
    }
    Input input(source);
    if (command == "classify") {
        auto result = classify(source, requested); if (!result) return fail(result.error);
        std::array<std::uint64_t, 8> counts{};
        for (const auto value : result.value) {
            const auto index = static_cast<std::size_t>(value);
            if (index >= counts.size()) return fail("classifier returned invalid byte class");
            ++counts[index];
        }
        begin_result("byte-classification", result.used); std::cout << ",\"counts\":{";
        for (std::size_t i = 0; i < counts.size(); ++i) { if (i) std::cout << ','; json_string(class_name(static_cast<ByteClass>(i))); std::cout << ':' << counts[i]; }
        std::cout << '}';
        if (tokens) {
            std::cout << ",\"tokens\":[";
            for (std::size_t i = 0; i < result.value.size(); ++i) {
                if (i) std::cout << ',';
                std::cout << "{\"offset\":" << i << ",\"class\":"; json_string(class_name(result.value[i])); std::cout << '}';
            }
            std::cout << ']';
        }
    } else if (command == "strict-flow") {
        const auto count=input.count(max_nodes,"node count");
        std::vector<StrictFactPartitionNode> nodes(count);
        std::size_t total=0;
        const auto read_ids=[&](std::vector<std::uint32_t>& ids,const char* what) {
            const auto size=input.count(max_items-total,what); total+=size;
            for(std::size_t i=0;i<size;++i) {
                const auto id=input.unsigned_value();
                if(id>UINT32_MAX) input.error("fact identity exceeds uint32");
                ids.push_back(static_cast<std::uint32_t>(id));
            }
        };
        for(auto& node:nodes) {
            node.source_byte_offset=input.count(std::numeric_limits<std::size_t>::max(),"source offset");
            read_ids(node.generate,"generated facts"); read_ids(node.kill,"killed facts");
            read_ids(node.use,"used facts"); read_ids(node.predecessors,"predecessors");
        }
        input.end();
        auto result=analyze_strict_fact_partitions(nodes,requested,maximum_rounds);
        if(!result) return fail(result.error);
        begin_result("strict-flow",result.used);
        std::cout<<",\"rounds\":"<<result.value.rounds<<",\"in\":[";
        for(std::size_t i=0;i<count;++i){if(i)std::cout<<',';number_array(result.value.in_facts[i]);}
        std::cout<<"],\"out\":[";
        for(std::size_t i=0;i<count;++i){if(i)std::cout<<',';number_array(result.value.out_facts[i]);}
        std::cout<<"],\"diagnostics\":[";
        for(std::size_t i=0;i<result.value.diagnostics.size();++i){
            if(i)std::cout<<',';const auto& row=result.value.diagnostics[i];
            std::cout<<"{\"node\":"<<row.node_index<<",\"offset\":"<<row.source_byte_offset
                <<",\"fact\":"<<row.fact_id<<",\"invalidAfterTransfer\":"<<(row.invalid_after_transfer?"true":"false")<<'}';
        }
        std::cout<<']';
    } else if (command == "flow" || command == "reachability") {
        const auto nodes = input.count(max_nodes, "node count");
        std::vector<std::uint32_t> offsets{0}, predecessors, entries;
        FlowGraph graph;
        if (command == "reachability") {
            const auto count = input.count(max_items, "entry count");
            for (std::size_t i = 0; i < count; ++i) {
                const auto entry = input.unsigned_value();
                if (entry >= nodes) input.error("entry index out of range");
                entries.push_back(static_cast<std::uint32_t>(entry));
            }
        }
        for (std::size_t node = 0; node < nodes; ++node) {
            if (command == "flow") { graph.generate.push_back(input.unsigned_value()); graph.kill.push_back(input.unsigned_value()); }
            const auto count = input.count(max_items - predecessors.size(), "edge count");
            for (std::size_t i = 0; i < count; ++i) {
                const auto predecessor = input.unsigned_value();
                if (predecessor >= nodes) input.error("predecessor index out of range");
                predecessors.push_back(static_cast<std::uint32_t>(predecessor));
            }
            offsets.push_back(static_cast<std::uint32_t>(predecessors.size()));
        }
        input.end();
        if (command == "reachability") {
            auto result = reachability(offsets, predecessors, entries, requested, maximum_rounds); if (!result) return fail(result.error);
            begin_result("reachability", result.used); std::cout << ",\"rounds\":" << result.value.rounds << ",\"reachable\":"; number_array(result.value.reachable);
        } else {
            graph.predecessor_offsets = std::move(offsets); graph.predecessors = std::move(predecessors);
            auto result = solve_flow(graph, requested, maximum_rounds); if (!result) return fail(result.error);
            begin_result("dataflow", result.used); std::cout << ",\"rounds\":" << result.value.rounds << ",\"values\":"; number_array(result.value.values);
        }
    } else if (command == "relocate") {
        const auto section_size = input.count((std::numeric_limits<std::size_t>::max)(), "section size");
        const auto address = input.unsigned_value(); const auto count = input.count(max_items, "relocation count");
        std::vector<RelocationInput> relocations;
        for (std::size_t i = 0; i < count; ++i) {
            const auto kind = input.token();
            if (kind != "abs64" && kind != "pc32" && kind != "pc64") input.error("relocation kind must be abs64, pc32 or pc64");
            RelocationInput value; value.kind = kind == "abs64" ? RelocationKind::absolute64 :
                kind == "pc64" ? RelocationKind::pc_relative64 : RelocationKind::signed_pc_relative32;
            value.symbol_value = input.unsigned_value(); value.addend = input.signed_value(); value.place_offset = input.unsigned_value();
            relocations.push_back(value);
        }
        input.end();
        auto result = relocate(relocations, section_size, requested, address); if (!result) return fail(result.error);
        begin_result("relocation", result.used); std::cout << ",\"sectionSize\":" << section_size << ",\"sectionAddress\":" << address << ",\"patches\":[";
        for (std::size_t i = 0; i < result.value.patches.size(); ++i) {
            if (i) std::cout << ',';
            const auto& patch = result.value.patches[i];
            std::cout << "{\"input\":" << result.value.input_indices[i] << ",\"offset\":" << patch.offset << ",\"size\":" << unsigned(patch.size) << ",\"bytes\":";
            hex_bytes(patch.bytes, patch.size); std::cout << '}';
        }
        std::cout << ']';
    } else if (command == "use-def") {
        const auto values = input.count(max_items, "value count"), instructions = input.count(max_nodes, "instruction count");
        UseDefInput graph; graph.operand_offsets.push_back(0);
        for (std::size_t i = 0; i < instructions; ++i) {
            const auto definition = input.token();
            if (definition == "none") graph.definitions.push_back(use_def_unresolved);
            else {
                std::uint64_t value; try { value = parse_unsigned(definition); } catch (const std::exception& ex) { input.error(ex.what()); }
                if (value >= values) input.error("defined value id out of range");
                graph.definitions.push_back(static_cast<std::uint32_t>(value));
            }
            const auto count = input.count(max_items - graph.operands.size(), "operand count");
            for (std::size_t j = 0; j < count; ++j) {
                const auto value = input.unsigned_value(); if (value >= values) input.error("operand value id out of range");
                graph.operands.push_back(static_cast<std::uint32_t>(value));
            }
            graph.operand_offsets.push_back(static_cast<std::uint32_t>(graph.operands.size()));
        }
        input.end(); auto result = build_use_def(graph, values, requested); if (!result) return fail(result.error);
        begin_result("use-def", result.used); std::cout << ",\"uses\":[";
        for (std::size_t i = 0; i < result.value.uses.size(); ++i) {
            if (i) std::cout << ',';
            const auto& use = result.value.uses[i];
            std::cout << "{\"value\":" << use.value_id << ",\"instruction\":" << use.instruction_id << ",\"definition\":";
            if (use.defining_instruction_id == use_def_unresolved) std::cout << "null"; else std::cout << use.defining_instruction_id;
            std::cout << '}';
        }
        std::cout << "],\"useOffsets\":"; number_array(result.value.use_offsets); std::cout << ",\"useIndices\":"; number_array(result.value.use_indices);
    } else if (command == "brackets") {
        const auto groups = input.count(max_nodes, "group count"); BracketBatch batch; batch.group_offsets.push_back(0);
        for (std::size_t group = 0; group < groups; ++group) {
            const auto count = input.count(max_items - batch.tokens.size(), "bracket token count");
            for (std::size_t i = 0; i < count; ++i) {
                const auto spelling = input.token(); BracketToken token;
                if (spelling == "(" || spelling == ")") token.delimiter = Delimiter::paren;
                else if (spelling == "[" || spelling == "]") token.delimiter = Delimiter::square;
                else if (spelling == "{" || spelling == "}") token.delimiter = Delimiter::brace;
                else input.error("expected a single delimiter token");
                token.side = spelling == "(" || spelling == "[" || spelling == "{" ? BracketSide::open : BracketSide::close;
                token.source_offset = input.unsigned_value(); batch.tokens.push_back(token);
            }
            batch.group_offsets.push_back(static_cast<std::uint32_t>(batch.tokens.size()));
        }
        input.end(); auto result = match_brackets(batch, requested); if (!result) return fail(result.error);
        begin_result("brackets", result.used); std::cout << ",\"matches\":[";
        for (std::size_t i = 0; i < result.value.match_indices.size(); ++i) { if (i) std::cout << ','; if (result.value.match_indices[i] == UINT32_MAX) std::cout << "null"; else std::cout << result.value.match_indices[i]; }
        std::cout << "],\"issues\":[";
        const char* kinds[] = {"unmatched-open", "unmatched-close", "mismatched-close", "depth-limit"};
        for (std::size_t i = 0; i < result.value.issues.size(); ++i) {
            if (i) std::cout << ',';
            const auto& issue = result.value.issues[i];
            std::cout << "{\"token\":" << issue.token_index << ",\"group\":" << issue.group_index << ",\"offset\":" << issue.source_offset << ",\"kind\":"; json_string(kinds[static_cast<unsigned>(issue.kind)]); std::cout << '}';
        }
        std::cout << ']';
    } else if (command == "representable") {
        const auto count = input.count(max_items, "query count"); std::vector<RepresentabilityQuery> queries;
        for (std::size_t i = 0; i < count; ++i) {
            RepresentabilityQuery query; query.target = input.integer_type(); auto value = input.token();
            query.negative = !value.empty() && value[0] == '-';
            if (query.negative || (!value.empty() && value[0] == '+')) value.erase(0, 1);
            try { query.magnitude = parse_unsigned(value); } catch (const std::exception& ex) { input.error(ex.what()); }
            queries.push_back(query);
        }
        input.end(); auto result = representability(queries, requested); if (!result) return fail(result.error);
        begin_result("integer-representability", result.used); std::cout << ",\"representable\":[";
        for (std::size_t i = 0; i < result.value.size(); ++i) { if (i) std::cout << ','; std::cout << (result.value[i].representable ? "true" : "false"); } std::cout << ']';
    } else if (command == "type-equality" || command == "integer-conversion") {
        const auto count = input.count(max_items, "query count"); std::vector<EqualityQuery> equal; std::vector<UsualArithmeticQuery> arithmetic;
        for (std::size_t i = 0; i < count; ++i) { const auto left = input.integer_type(), right = input.integer_type(); equal.push_back({left, right}); arithmetic.push_back({left, right}); }
        input.end();
        if (command == "type-equality") {
            auto result = type_equality(equal, requested); if (!result) return fail(result.error);
            begin_result("lowered-type-equality", result.used); std::cout << ",\"equal\":[";
            for (std::size_t i = 0; i < result.value.size(); ++i) { if (i) std::cout << ','; std::cout << (result.value[i].equal ? "true" : "false"); } std::cout << ']';
        } else {
            auto result = usual_arithmetic(arithmetic, requested); if (!result) return fail(result.error);
            begin_result("lowered-integer-conversion", result.used); std::cout << ",\"types\":[";
            for (std::size_t i = 0; i < result.value.size(); ++i) { if (i) std::cout << ','; const auto type = result.value[i].result; json_string(std::string(type.sign == IntegerSign::signed_integer ? "i" : "u") + std::to_string(type.bits)); } std::cout << ']';
        }
    } else if(command=="lexical-states"){
        const auto data=lexical_state_columns(source,requested);
        if(!data)return fail(data.error);
        begin_result("lexical-states",data.used);
        std::cout<<",\"states\":[";
        for(std::size_t i=0;i<data.value.states.size();++i){if(i)std::cout<<',';std::cout<<unsigned(data.value.states[i]);}
        std::cout<<"],\"unsupported\":[";
        for(std::size_t i=0;i<data.value.unsupported.size();++i){
            if(i)std::cout<<',';const auto& item=data.value.unsupported[i];
            std::cout<<"{\"kind\":"<<unsigned(item.kind)<<",\"offset\":"<<item.offset<<'}';
        }
        std::cout<<']';
    } else if(command=="raw-literals"){
        Outcome<RawLiteralRegions> data;
        if(requested==Device::cpu) data=raw_literal_regions_cpu(source);
        else {
            auto columns=lexical_state_columns(source,requested);
            if(!columns)return fail(columns.error);
            std::vector<std::size_t> candidates;
            for(const auto& item:columns.value.unsupported)
                if(item.kind==LexicalUnsupportedKind::raw_string_literal) {
                    auto at=source.find('R',item.offset);
                    if(at!=std::string::npos && at-item.offset<=3)candidates.push_back(at);
                }
            data=raw_literal_candidates(source,candidates,requested);
        }
        if(!data)return fail(data.error);
        begin_result("raw-literals",data.used);std::cout<<",\"regions\":[";
        for(std::size_t i=0;i<data.value.regions.size();++i){
            if(i)std::cout<<',';const auto& row=data.value.regions[i];
            std::cout<<"{\"begin\":"<<row.begin<<",\"end\":"<<row.end<<",\"contentBegin\":"<<row.content_begin
                <<",\"contentEnd\":"<<row.content_end<<",\"delimiter\":";json_string(row.delimiter);std::cout<<'}';
        }
        std::cout<<"],\"unsupported\":[";
        for(std::size_t i=0;i<data.value.unsupported.size();++i){
            if(i)std::cout<<',';const auto& row=data.value.unsupported[i];
            std::cout<<"{\"offset\":"<<row.offset<<",\"kind\":"<<unsigned(row.kind)<<'}';
        }
        std::cout<<']';
    } else if(command=="comment-boundaries"){
        auto columns=lexical_state_columns(source,requested);
        if(!columns)return fail(columns.error);
        std::vector<CommentQuery> queries;
        for(std::size_t i=0;i+1<source.size();++i){
            if(source[i]!='/' || (source[i+1]!='*' && source[i+1]!='/'))continue;
            auto kind=source[i+1]=='*'?CommentKind::block:CommentKind::line;
            auto state=kind==CommentKind::block?LexicalState::block_comment:LexicalState::line_comment;
            if(columns.value.states[i+1]==state && (!i || columns.value.states[i-1]!=state))
                queries.push_back({i,kind});
        }
        auto data=comment_boundaries(source,columns.value,queries,requested);
        if(!data)return fail(data.error);
        begin_result("comment-boundaries",data.used);std::cout<<",\"comments\":[";
        for(std::size_t i=0;i<queries.size();++i){
            if(i)std::cout<<',';const auto& row=data.value.boundaries[i];
            std::cout<<"{\"begin\":"<<queries[i].begin<<",\"end\":"<<row.end<<",\"kind\":"<<unsigned(queries[i].kind)<<",\"status\":"<<unsigned(row.status)<<'}';
        }
        std::cout<<']';
    } else if(command=="physical-positions"){
        auto lines=requested==Device::cpu?source_line_index_cpu(source):source_line_index_gpu(source);
        auto utf=requested==Device::cpu?utf8_columns_cpu(source):utf8_columns_gpu(source);
        if(requested==Device::automatic && (!lines || !utf)) {
            lines=source_line_index_cpu(source);utf=utf8_columns_cpu(source);
        }
        if(!lines)return fail(lines.error);if(!utf)return fail(utf.error);
        auto data=NativeSourcePositions::from_stages(source,lines,utf);
        if(!data)return fail(data.error);
        begin_result("physical-positions",data.used);std::cout<<",\"positions\":[";
        for(std::size_t i=0;i<lines.value.size();++i){
            auto position=data.value.position_at(lines.value[i].end);
            if(!position)return fail(position.error);
            if(i)std::cout<<',';const auto& row=position.value;
            std::cout<<"{\"offset\":"<<row.offset<<",\"line\":"<<row.line<<",\"byteColumn\":"<<row.byte_column<<",\"utf16Column\":"<<row.utf16_column<<'}';
        }
        std::cout<<']';
    } else if(command=="qualified-types"){

        const auto count=input.count(max_items,"query count");
        auto type=[&](){
            QualifiedType value;value.base=input.unsigned_value();
            value.base_qualifiers=static_cast<TypeQualifier>(input.count(3,"qualifiers"));
            value.reference=static_cast<ReferenceKind>(input.count(2,"reference kind"));
            const auto depth=input.count(64,"pointer depth");
            for(std::size_t i=0;i<depth;++i)value.pointer_qualifiers.push_back(static_cast<TypeQualifier>(input.count(3,"pointer qualifiers")));
            return value;
        };
        std::vector<QualifiedTypeQuery> queries;
        for(std::size_t i=0;i<count;++i){const auto mode=input.count(1,"query mode");queries.push_back({type(),type(),static_cast<QualifiedQueryKind>(mode)});}
#if defined(CXC_GPU_CUDA)
        input.end();const auto data=qualified_type_queries(queries,requested);
#else
        if(requested==Device::gpu)return fail("GPU backend unavailable for qualified types");
        input.end();const auto data=qualified_type_queries_cpu(queries);
#endif
        if(!data)return fail(data.error);
        begin_result("qualified-types",data.used);
        std::cout<<",\"queries\":[";
        for(std::size_t i=0;i<data.value.size();++i){if(i)std::cout<<',';const auto& q=data.value[i];
            std::cout<<"{\"state\":"<<unsigned(q.state)<<",\"compatible\":"<<(q.compatible?"true":"false")<<'}';}
        std::cout<<']';
    } else if (command == "utf8") {
        const auto data = utf8_columns(source, requested);
        if (!data) return fail(data.error);
        begin_result("utf8", data.used);
        std::cout << ",\"flags\":"; number_array(data.value.flags);
        std::cout << ",\"lines\":"; number_array(data.value.lines);
        std::cout << ",\"columns\":"; number_array(data.value.columns);
    } else if (command == "source-lines") {
        auto data = requested == Device::cpu ? source_line_index_cpu(source) : source_line_index_gpu(source);
        if (!data && requested == Device::automatic) data = source_line_index_cpu(source);
        if (!data) return fail(data.error);
        begin_result("source-lines", data.used);
        std::cout << ",\"lines\":[";
        for (std::size_t i=0; i<data.value.size(); ++i) {
            if (i) std::cout << ',';
            const auto& line = data.value[i];
            std::cout << "{\"begin\":" << line.begin << ",\"end\":" << line.end << ",\"next\":" << line.next << '}';
        }
        std::cout << ']';
    } else if (command == "identifier-runs") {
        const auto utf8 = utf8_columns_cpu(source);
        if (!utf8) return fail(utf8.error);
        std::vector<IdentifierByte> classes(source.size(), IdentifierByte::other);
        for (std::size_t i=0; i<source.size(); ++i) {
            const auto c = static_cast<unsigned char>(source[i]);
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '_') classes[i] = IdentifierByte::ascii_part;
            else if (c >= 0x80 && utf8.value.flags[i] == utf8_scalar_lead) classes[i] = IdentifierByte::utf8_lead;
            else if (utf8.value.flags[i] == utf8_continuation) classes[i] = IdentifierByte::utf8_continuation;
        }
        const auto data = identifier_runs(classes, requested);
        if (!data) return fail(data.error);
        begin_result("identifier-runs", data.used);
        std::cout << ",\"runs\":[";
        for (std::size_t i=0; i<data.value.runs.size(); ++i) {
            if (i) std::cout << ',';
            const auto& run = data.value.runs[i];
            std::cout << "{\"begin\":" << run.begin << ",\"end\":" << run.end << '}';
        }
        std::cout << ']';
    } else if (command == "numbers") {
        auto digit = [](unsigned char c) { return c >= '0' && c <= '9'; };
        auto word = [&](unsigned char c) { return digit(c) || c == '_' ||
            (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80; };
        std::vector<NumericTokenCandidate> starts;
        for (std::size_t i=0; i<source.size(); ++i) {
            if ((!digit(source[i]) && !(source[i] == '.' && i+1 < source.size() && digit(source[i+1]))) ||
                (i && (word(source[i-1]) || source[i-1] == '.'))) continue;
            starts.push_back({i, source.size()});
        }
        Outcome<std::vector<NumericTokenRun>> data;
        if (requested != Device::cpu) data = numeric_token_runs_gpu(source, starts);
        if (requested == Device::cpu || (!data && requested == Device::automatic)) {
            data = {};
            data.used = Device::cpu;
            data.value = numeric_token_runs(source, starts);
        }
        if (!data) return fail(data.error);
        begin_result("numbers", data.used);
        std::cout << ",\"runs\":[";
        bool first = true;
        std::size_t occupied = 0;
        for (const auto& run : data.value) {
            if (run.begin < occupied) continue;
            if (!first) std::cout << ',';
            first = false; occupied = run.end;
            std::cout << "{\"begin\":" << run.begin << ",\"end\":" << run.end
                      << ",\"supported\":" << (run.supported ? "true" : "false") << '}';
        }
        std::cout << ']';
    } else if (command == "punctuators") {
        Outcome<std::vector<PunctuatorCandidate>> data;
        if (requested != Device::cpu) data = punctuator_columns_gpu(source);
        if (requested == Device::cpu || (!data && requested == Device::automatic)) {
            data = {}; data.used = Device::cpu; data.value = punctuator_columns(source);
        }
        if (!data) return fail(data.error);
        begin_result("punctuators", data.used);
        std::cout << ",\"candidates\":[";
        bool first = true;
        for (std::size_t i=0; i<data.value.size(); ++i) {
            if (!data.value[i].length) continue;
            if (!first) std::cout << ',';
            first = false;
            std::cout << "{\"offset\":" << i << ",\"length\":" << unsigned(data.value[i].length)
                      << ",\"kind\":" << unsigned(data.value[i].kind) << '}';
        }
        std::cout << ']';
    } else if (command == "scope-names") {
        const auto names = input.count(max_items, "name count");
        const auto scopes = input.count(max_nodes, "scope count");
        const auto rows = input.count(max_items, "symbol row count");
        const auto queries_count = input.count(max_items, "query count");
        const auto capacity = input.count(queries_count ? max_items / queries_count : max_items, "result capacity");
        auto id = [&] { return static_cast<std::uint32_t>(input.count(UINT32_MAX, "identifier")); };
        ScopeColumns columns;
        columns.names.resize(names);
        for (std::size_t i=0; i<scopes; ++i) {
            const auto parent = id(), flags = id();
            columns.parents.push_back(parent);
            columns.scopes.push_back({static_cast<std::uint32_t>(i), parent, flags});
        }
        for (std::size_t i=0; i<rows; ++i) columns.rows.push_back({id(), id(), id()});
        std::vector<LookupQuery> queries;
        for (std::size_t i=0; i<queries_count; ++i) queries.push_back({id(), id()});
        input.end();
        auto data = requested == Device::cpu ? scope_name_queries_cpu(columns, queries, capacity)
                                            : scope_name_queries_gpu(columns, queries, capacity);
        if (!data && requested == Device::automatic) data = scope_name_queries_cpu(columns, queries, capacity);
        if (!data) return fail(data.error);
        begin_result("scope-names", data.used);
        std::cout << ",\"queries\":[";
        for (std::size_t i=0; i<data.value.results.size(); ++i) {
            if (i) std::cout << ',';
            const auto& result = data.value.results[i];
            std::cout << "{\"state\":" << unsigned(result.state) << ",\"scope\":" << result.scope_id
                      << ",\"unsupported\":" << result.unsupported << ",\"count\":" << result.match_count
                      << ",\"symbols\":[";
            for (std::size_t j=0; j<result.stored_count; ++j) {
                if (j) std::cout << ',';
                std::cout << data.value.symbols[i*capacity+j];
            }
            std::cout << "]}";
        }
        std::cout << ']';
    } else if(command=="resident-artifacts"){
        const auto budget=input.count(max_source_size,"resident byte budget");
        const auto operations=input.count(max_nodes,"operation count");
        ResidentArtifactStore store(budget,requested);
        std::map<std::uint64_t,ResidentArtifactStore::Lease> leases;
        begin_result("resident-artifacts",requested);
        std::cout<<",\"operations\":[";
        for(std::size_t i=0;i<operations;++i){
            if(i)std::cout<<',';
            const auto op=input.token();std::string error;
            bool ok=true;std::cout<<"{\"operation\":";json_string(op);
            using Id=ResidentArtifactStore::ArtifactId;
            if(op=="publish"){
                const Id id{input.unsigned_value()};
                const auto generation=input.unsigned_value();
                const auto count=input.count(max_nodes,"dependency count");
                std::vector<Id> deps;for(std::size_t j=0;j<count;++j)deps.push_back({input.unsigned_value()});
                const auto size=input.count(budget,"artifact bytes");
                std::vector<std::uint8_t> bytes;for(std::size_t j=0;j<size;++j)bytes.push_back(input.count(255,"byte"));
                ok=store.publish(id,generation,bytes.data(),bytes.size(),deps,error);
            }else if(op=="acquire"){
                const auto lease_id=input.unsigned_value();const Id id{input.unsigned_value()};
                const auto generation=input.unsigned_value();ResidentArtifactStore::Lease lease;
                if(leases.count(lease_id)){ok=false;error="lease already exists";}
                else if((ok=store.acquire(id,generation,lease,error)))leases.emplace(lease_id,std::move(lease));
            }else if(op=="release"){
                ok=leases.erase(input.unsigned_value())!=0;if(!ok)error="unknown lease";
            }else if(op=="read"){
                const auto lease_id=input.unsigned_value(),offset=input.unsigned_value();
                auto size=input.count(budget,"read bytes");auto found=leases.find(lease_id);
                std::vector<std::uint8_t> bytes(size);
                if(found==leases.end()){ok=false;error="unknown lease";}
                else if((ok=found->second.read(offset,bytes.data(),bytes.size(),error))){
                    std::cout<<",\"bytes\":";hex_bytes(bytes.data(),bytes.size());
                }
            }else if(op=="invalidate")ok=store.invalidate({input.unsigned_value()},error);
            else if(op=="drop")ok=store.drop({input.unsigned_value()},error);
            else if(op=="dirty"){
                auto dirty=store.dirty_list();std::cout<<",\"dirty\":[";
                for(std::size_t j=0;j<dirty.size();++j){if(j)std::cout<<',';std::cout<<dirty[j].value;}
                std::cout<<']';
            }else if(op=="close")store.close();
            else input.error("unknown resident artifact operation");
            std::cout<<",\"ok\":"<<(ok?"true":"false");
            if(!ok){std::cout<<",\"error\":";json_string(error);}
            std::cout<<",\"retainedBytes\":"<<store.resident_bytes()<<'}';
        }
        input.end();std::cout<<']';
    } else if(command=="resident-dependencies"){
        const auto budget=input.count(max_source_size,"resident byte budget");
        const auto operations=input.count(max_nodes,"operation count");
        ResidentDependencyGraph graph(budget,requested);
        begin_result("resident-dependencies",requested);
        std::cout<<",\"operations\":[";
        for(std::size_t i=0;i<operations;++i){
            if(i)std::cout<<',';
            const auto op=input.token();std::string error;
            bool ok=true;
            std::cout<<"{\"operation\":";json_string(op);
            if(op=="put"){
                const ResidentSession::MaterialId id{input.unsigned_value()};const auto generation=input.unsigned_value();
                const auto count=input.count(max_items,"dependencies");
                std::vector<ResidentSession::MaterialId> deps;
                for(std::size_t j=0;j<count;++j)deps.push_back({input.unsigned_value()});
                const auto size=input.count(budget,"material bytes");
                std::vector<std::uint8_t> bytes;
                for(std::size_t j=0;j<size;++j)bytes.push_back(static_cast<std::uint8_t>(input.count(255,"byte")));
                ok=graph.put(id,generation,bytes.data(),bytes.size(),deps,error);
            }else if(op=="derive-byte-classes"){
                const ResidentSession::MaterialId result_id{input.unsigned_value()};
                const auto generation=input.unsigned_value();
                const auto count=input.count(max_items,"derive input count");
                std::vector<ResidentStageDependencies::Input> materials;
                for(std::size_t j=0;j<count;++j){
                    ResidentStageDependencies::Input material;
                    material.id={input.unsigned_value()};material.generation=input.unsigned_value();
                    ResidentDependencyGraph::NodeInfo info;
                    std::string problem;
                    if(!graph.info(material.id,info,problem)){ok=false;error=problem;}
                    else material.bytes.resize(info.size);
                    materials.push_back(std::move(material));
                }
                if(ok) {
                    Device used=Device::cpu;
                    ResidentStageDependencies job(graph,result_id,generation,std::move(materials));
                    ok=job.add_stage([&](const auto& supplied,const auto&,auto& output,std::string& problem){
                        for(const auto& material:supplied) {
                            if(material.bytes.size()>budget-output.size()){problem="source fragment budget exceeded";return false;}
                            output.insert(output.end(),material.bytes.begin(),material.bytes.end());
                        }
                        return true;
                    },error);
                    if(ok)ok=job.add_stage([&](const auto&,const auto& previous,auto& output,std::string& problem){
                        const auto classified=classify(std::string(previous.begin(),previous.end()),requested);
                        if(!classified){problem=classified.error;return false;}
                        used=classified.used;output.reserve(classified.value.size());
                        for(const auto byte:classified.value)output.push_back(static_cast<char>(byte));
                        return true;
                    },error);
                    if(ok&&!job.execute()){ok=false;error=job.error();}
                    if(ok)ok=graph.mark_clean(result_id,generation,error);
                    if(ok){std::cout<<",\"device\":";json_string(device_name(used));
                        std::cout<<",\"material\":"<<result_id.value<<",\"generation\":"<<generation
                            <<",\"resultBytes\":"<<job.result().size();}
                }
            }else if(op=="read"){
                const ResidentSession::MaterialId id{input.unsigned_value()};
                const auto generation=input.unsigned_value();
                const auto offset=input.count(budget,"read offset");
                const auto size=input.count(std::min(budget,std::size_t(1024*1024)),"read byte count");
                std::vector<std::uint8_t> bytes(size);
                ok=graph.read(id,generation,offset,bytes.data(),bytes.size(),error);
                if(ok){std::cout<<",\"bytes\":";hex_bytes(bytes.data(),bytes.size());}
            }else if(op=="drop")ok=graph.drop({input.unsigned_value()},error);
            else if(op=="clean"){const ResidentSession::MaterialId id{input.unsigned_value()};ok=graph.mark_clean(id,input.unsigned_value(),error);}
            else if(op=="dirty"){
                const auto dirty=graph.dirty_list();std::cout<<",\"dirty\":[";
                for(std::size_t j=0;j<dirty.size();++j){if(j)std::cout<<',';std::cout<<dirty[j].value;}
                std::cout<<']';
            }else input.error("unknown resident dependency operation");
            std::cout<<",\"ok\":"<<(ok?"true":"false");
            if(!ok){std::cout<<",\"error\":";json_string(error);}
            std::cout<<",\"retainedBytes\":"<<graph.resident_bytes()<<'}';
        }
        input.end();std::cout<<']';
    } else if(command=="coff-link-symbols" || command=="coff-link-exe") {
        namespace fs=std::filesystem;
        namespace link=native::link;
        const bool executable = command == "coff-link-exe";
        if (executable && (output_path.empty() || symbol_name.empty()))
            return fail("coff-link-exe requires --symbol NAME and --output FILE");
        const auto output_file = fs::u8path(output_path);
        std::error_code output_error;
        if (executable && fs::equivalent(output_file, fs::u8path(input_path), output_error))
            return fail("COFF executable output matches the input list");
        std::istringstream paths(source);
        std::vector<native::object::ObjectFile> objects;
        std::vector<link::CoffArchiveLinkInput> executable_inputs;
        std::string name;
        std::uintmax_t total=0;
        const auto directory=fs::absolute(fs::u8path(input_path)).parent_path();
        while(std::getline(paths,name)) {
            if(!name.empty()&&name.back()=='\r')name.pop_back();
            if(name.empty())continue;
            if (std::max(objects.size(), executable_inputs.size()) >= 4096)
                return fail("COFF input count exceeds 4096");
            auto path=fs::u8path(name);
            if(path.is_relative())path=directory/path;
            std::error_code error;
            if (executable && fs::equivalent(output_file, path, error))
                return fail("COFF executable output matches an input object");
            error.clear();
            if(!fs::is_regular_file(path,error)||error)return fail("COFF input must be an ordinary file: "+name);
            const auto size=fs::file_size(path,error);
            if(error||size>max_source_size||size>4*max_source_size-total)return fail("COFF input byte limit exceeded");
            std::ifstream file(path,std::ios::binary);
            if(!file)return fail("Cannot open COFF input: "+name);
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
            if(size&&!file.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(size)))
                return fail("Cannot read COFF input: "+name);
            total += size;
            if (executable) {
                const bool archive = bytes.size() >= 8 && std::equal(bytes.begin(), bytes.begin() + 8, "!<arch>\n");
                const auto kind = archive ? link::CoffArchiveLinkInputKind::archive : link::CoffArchiveLinkInputKind::object;
                executable_inputs.push_back({kind, name, std::move(bytes)});
            } else {
                native::object::ObjectFile object;
                std::string message;
                if (!native::object::decode_coff_object(bytes, object, message)) return fail(name + ": " + message);
                object.path = name;
                objects.push_back(std::move(object));
            }
        }
        if (objects.empty() && executable_inputs.empty()) return fail("COFF stage needs at least one input path");
        const auto device=requested==Device::gpu?link::RelocationDevice::gpu:
            requested==Device::cpu?link::RelocationDevice::cpu:link::RelocationDevice::automatic;
        if (executable) {
            const auto archive = link::plan_coff_archive_link(executable_inputs, false,
                link::RelocationDevice::cpu, {}, &objects);
            if (!archive) return fail(archive.error);
            std::vector<link::CoffPeImport> imports;
            for (const auto& name : import_library_paths) {
                const auto path = fs::u8path(name);
                std::error_code error;
                if (fs::equivalent(output_file, path, error))
                    return fail("COFF executable output matches an input import library");
                error.clear();
                if (!fs::is_regular_file(path, error) || error)
                    return fail("COFF import library must be an ordinary file: " + name);
                const auto size = fs::file_size(path, error);
                if (error || size > max_source_size || size > 4 * max_source_size - total)
                    return fail("COFF import library byte limit exceeded");
                std::ifstream file(path, std::ios::binary);
                if (!file) return fail("Cannot open COFF import library: " + name);
                std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
                if (size && !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size)))
                    return fail("Cannot read COFF import library: " + name);
                total += size;
                native::object::CoffArchive library;
                std::string message;
                if (!native::object::decode_coff_archive(bytes, library, message))
                    return fail(name + ": " + message);
                const auto start = imports.size();
                for (const auto& member : library.members) {
                    if (!member.short_import) continue;
                    const auto& record = *member.short_import;
                    if (record.machine != 0x8664)
                        return fail(name + ": expected an AMD64 import");
                    native::image::PeImportSymbol symbol{};
                    symbol.dll = record.dll;
                    if (record.name_type == 0) symbol.ordinal = record.ordinal_or_hint;
                    else {
                        symbol.name = record.name_type == 4 ? record.export_as : record.symbol;
                        if (record.name_type == 2 || record.name_type == 3) {
                            if (symbol.name.find_first_of("?@_") == 0) symbol.name.erase(0, 1);
                            const auto suffix = symbol.name.find('@');
                            if (record.name_type == 3 && suffix != std::string::npos)
                                symbol.name.resize(suffix);
                        }
                        if (symbol.name.empty()) return fail(name + ": empty imported export name");
                        symbol.hint = record.ordinal_or_hint;
                    }
                    imports.push_back({"__imp_" + record.symbol, std::move(symbol),
                                       record.import_type == 0 ? record.symbol : std::string{}});
                }
                if (imports.size() == start) return fail(name + ": no COFF imports");
            }
            const auto image = link::link_coff_pe(objects, symbol_name, device, imports);
            if (!image) return fail(image.error);
            std::ofstream output(output_file, std::ios::binary | std::ios::trunc);
            if (!output || !output.write(reinterpret_cast<const char*>(image.image.data()),
                                         static_cast<std::streamsize>(image.image.size())))
                return fail("Cannot write COFF executable: " + output_path);
            output.close();
            if (!output) return fail("Cannot finish COFF executable: " + output_path);
            begin_result("coff-link-exe", image.used == link::RelocationDevice::gpu ? Device::gpu : Device::cpu);
            std::cout << ",\"outputBytes\":" << image.image.size()
                      << ",\"relocations\":" << image.relocations << ",\"objects\":" << objects.size()
                      << ",\"archiveMembers\":" << archive.plan.extractions.size()
                      << ",\"entry\":";
            json_string(symbol_name);
            std::cout << "}\n";
            return 0;
        }
        const auto resolved=link::resolve_coff_native_symbols(objects,device);
        if(!resolved)return fail(resolved.error);
        const auto& linked=resolved.resolution.linked;
        begin_result("coff-link-symbols",linked.used==link::RelocationDevice::gpu?Device::gpu:Device::cpu);
        std::cout<<",\"objects\":[";
        for(std::size_t i=0;i<objects.size();++i) {
            if(i)std::cout<<',';
            json_string(objects[i].path);
        }
        std::cout<<"],\"candidates\":";
        link::write_coff_link_candidates_json(std::cout,resolved);
        std::cout<<",\"resolutions\":[";
        const auto emit_origin=[&](std::uint64_t index) {
            if(index==link::no_symbol_candidate){std::cout<<"null";return;}
            const auto& origin=resolved.resolution.origins.at(static_cast<std::size_t>(index));
            std::cout<<"{\"object\":"<<origin.object_id<<",\"symbol\":"<<origin.symbol_id
                <<",\"section\":"<<origin.section_id<<'}';
        };
        static const char* states[]={"strong","weak","common","unresolved-weak","unresolved-strong","conflict"};
        for(std::size_t i=0;i<linked.resolutions.size();++i) {
            if(i)std::cout<<',';
            const auto& result=linked.resolutions[i];
            std::cout<<"{\"name\":";
            json_string(resolved.names.at(result.name_id));
            std::cout<<",\"state\":";
            json_string(states[static_cast<std::size_t>(result.state)]);
            std::cout<<",\"selected\":";
            emit_origin(result.selected);
            std::cout<<",\"conflicting\":";
            emit_origin(result.conflicting);
            std::cout<<'}';
        }
        std::cout<<']';
    } else if(command=="coff-archive-info") {
        if(requested==Device::gpu)return fail("COFF archive parsing uses the host reader");
        native::object::CoffArchive archive;
        std::string error;
        if(!native::object::decode_coff_archive(std::vector<std::uint8_t>(source.begin(),source.end()),archive,error))return fail(error);
        begin_result("coff-archive-info",Device::cpu);
        std::cout<<",\"members\":[";
        for(std::size_t i=0;i<archive.members.size();++i) {
            if(i)std::cout<<',';
            const auto& member=archive.members[i];
            std::cout<<"{\"name\":";json_string(member.name);
            std::cout<<",\"kind\":";
            using Kind=native::object::CoffArchiveMemberKind;
            json_string(member.kind==Kind::ordinary?"ordinary":member.kind==Kind::short_import?"short-import":"unsupported");
            std::cout<<",\"headerOffset\":"<<member.header_offset<<",\"payloadOffset\":"<<member.payload_offset
                <<",\"bytes\":"<<member.image.size();
            if(member.short_import) {
                const auto& imp=*member.short_import;
                constexpr const char* types[]={"code","data","const"};
                constexpr const char* names[]={"ordinal","name","name-no-prefix","name-undecorate","export-as"};
                std::cout<<",\"importObject\":{\"machine\":"<<imp.machine<<",\"symbol\":";json_string(imp.symbol);
                std::cout<<",\"dll\":";json_string(imp.dll);
                std::cout<<",\"importType\":";json_string(types[imp.import_type]);
                std::cout<<",\"nameType\":";json_string(names[imp.name_type]);
                std::cout<<(imp.name_type==0?",\"ordinal\":":",\"hint\":")<<imp.ordinal_or_hint;
                if(imp.name_type==4){std::cout<<",\"exportAs\":";json_string(imp.export_as);}
                std::cout<<'}';
            }
            std::cout<<'}';
        }
        std::cout<<']';
    } else if(command=="coff-archive-link" || command=="coff-archive-rescan") {
        namespace fs=std::filesystem;
        namespace link=native::link;
        std::istringstream paths(source);
        std::vector<link::CoffArchiveLinkInput> inputs;
        std::string name;
        std::uintmax_t total=0;
        const auto directory=fs::absolute(fs::u8path(input_path)).parent_path();
        while(std::getline(paths,name)) {
            if(!name.empty()&&name.back()=='\r')name.pop_back();
            if(name.empty())continue;
            if(inputs.size()>=4096)return fail("COFF archive input count exceeds 4096");
            auto path=fs::u8path(name);
            if(path.is_relative())path=directory/path;
            std::error_code error;
            if(!fs::is_regular_file(path,error)||error)return fail("COFF archive input must be an ordinary file: "+name);
            const auto size=fs::file_size(path,error);
            if(error||size>4*max_source_size-total)return fail("COFF archive input byte limit exceeded");
            std::ifstream file(path,std::ios::binary);
            if(!file)return fail("Cannot open COFF archive input: "+name);
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
            if(size&&!file.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(size)))return fail("Cannot read COFF archive input: "+name);
            const bool archive=path.extension()==".lib" || path.extension()==".a" ||
                (bytes.size()>=8 && std::equal(bytes.begin(),bytes.begin()+8,"!<arch>\n"));
            inputs.push_back({archive?link::CoffArchiveLinkInputKind::archive:link::CoffArchiveLinkInputKind::object,name,std::move(bytes)});
            total+=size;
        }
        if(inputs.empty())return fail("COFF archive stage needs at least one input path");
        const auto device=requested==Device::gpu?link::RelocationDevice::gpu:
            requested==Device::cpu?link::RelocationDevice::cpu:link::RelocationDevice::automatic;
        const auto planned=link::plan_coff_archive_link(inputs,command=="coff-archive-rescan",device);
        if(!planned)return fail(planned.error);
        const auto& symbols=planned.plan.symbols;
        begin_result(command.c_str(),symbols.linked.used==link::RelocationDevice::gpu?Device::gpu:Device::cpu);
        std::cout<<",\"objects\":[";
        for(std::size_t i=0;i<planned.object_labels.size();++i){if(i)std::cout<<',';json_string(planned.object_labels[i]);}
        std::cout<<"],\"extractions\":[";
        for(std::size_t i=0;i<planned.plan.extractions.size();++i) {
            if(i)std::cout<<',';
            const auto& ext=planned.plan.extractions[i];
            std::cout<<"{\"archive\":"<<ext.archive_index<<",\"member\":"<<ext.member_position
                <<",\"object\":"<<ext.object_index<<",\"trigger\":";
            json_string(planned.names.at(ext.trigger_name_id));std::cout<<'}';
        }
        std::cout<<"],\"candidates\":";link::write_coff_link_candidates_json(std::cout,planned.names,symbols);
        std::cout<<",\"resolutions\":[";
        static const char* states[]={"strong","weak","common","unresolved-weak","unresolved-strong","conflict"};
        const auto origin=[&](std::uint64_t index){
            if(index==link::no_symbol_candidate){std::cout<<"null";return;}
            const auto& item=symbols.origins.at(static_cast<std::size_t>(index));
            std::cout<<"{\"object\":"<<item.object_id<<",\"symbol\":"<<item.symbol_id<<",\"section\":"<<item.section_id<<'}';
        };
        for(std::size_t i=0;i<symbols.linked.resolutions.size();++i) {
            if(i)std::cout<<',';const auto& item=symbols.linked.resolutions[i];
            std::cout<<"{\"name\":";json_string(planned.names.at(item.name_id));
            std::cout<<",\"state\":";json_string(states[static_cast<std::size_t>(item.state)]);
            std::cout<<",\"selected\":";origin(item.selected);
            std::cout<<",\"conflicting\":";origin(item.conflicting);std::cout<<'}';
        }
        std::cout<<']';
    } else if(command=="coff-object-info") {
        if(requested==Device::gpu)
            return fail("COFF object parsing uses the host reader");
        const std::vector<std::uint8_t> image(source.begin(),source.end());
        native::object::ObjectFile object;
        std::string error;
        if(!native::object::decode_coff_object(image,object,error)) return fail(error);
        begin_result("coff-object-info",Device::cpu);
        std::cout<<",\"sections\":[";
        for(std::size_t i=1;i<object.sections.size();++i) {
            if(i>1)std::cout<<',';
            const auto& section=object.sections[i];
            std::cout<<"{\"name\":";
            json_string(object.string(section.name));
            std::cout<<",\"size\":"<<section.size<<",\"relocations\":"<<section.relocations.size()<<'}';
        }
        std::cout<<"],\"symbols\":[";
        for(std::size_t i=1;i<object.symbols.size();++i) {
            if(i>1)std::cout<<',';
            const auto& symbol=object.symbols[i];
            std::cout<<"{\"name\":";
            json_string(object.string(symbol.name));
            std::cout<<",\"section\":"<<symbol.section<<",\"value\":"<<symbol.value
                <<",\"global\":"<<(symbol.binding==native::object::Binding::Global?"true":"false")<<'}';
        }
        std::cout<<']';
    } else if(command=="coff-leaf") {
        const auto symbol=input.token();
        const auto width=static_cast<std::uint8_t>(input.count(64,"integer width"));
        const auto predicate=static_cast<CompareOp>(input.count(9,"compare predicate"));
        const auto arity=static_cast<std::uint8_t>(input.count(4,"integer arity"));
        input.end();
        if(output_path.empty()) return fail("coff-leaf requires --output FILE");
        auto object=compile_coff_compare_select(symbol,width,predicate,arity,requested);
        if(!object) return fail(object.error);
        std::ofstream out(std::filesystem::u8path(output_path),std::ios::binary|std::ios::trunc);
        if(!out) return fail("Cannot create COFF output");
        out.write(reinterpret_cast<const char*>(object.value.data()),static_cast<std::streamsize>(object.value.size()));
        out.close();
        if(!out) return fail("COFF output failed");
        begin_result("coff-leaf",object.used);
        std::cout<<",\"objectBytes\":"<<object.value.size();
    } else if(command=="leaf-encode"){
        const auto target_name=input.token(),abi_name=input.token(),op=input.token();
        const auto width=static_cast<std::uint8_t>(input.count(64,"width"));
        using T=::gpu_compile::Target;using A=::gpu_compile::Abi;
        if(target_name!="x86-64"&&target_name!="aarch64")return fail("unknown target ISA");
        if(abi_name!="sysv"&&abi_name!="win64"&&abi_name!="aapcs64")return fail("unknown ABI");
        const auto target=target_name=="x86-64"?T::X86_64:T::AArch64;
        const auto abi=abi_name=="sysv"?A::SysV:abi_name=="win64"?A::Win64:A::AAPCS64;
        const auto ct=target==T::AArch64?CompareTarget::aarch64:CompareTarget::x86_64;
        const auto ca=abi==A::SysV?CompareAbi::sysv:abi==A::Win64?CompareAbi::win64:CompareAbi::aapcs64;
        bool ok=false;
        if(op=="integer-block"){
            ::gpu_compile::IntegerBlockIR ir;ir.target=target;ir.abi=abi;ir.width=width;
            ir.parameter_count=static_cast<std::uint8_t>(input.count(6,"parameter count"));
            ir.instruction_count=static_cast<std::uint8_t>(input.count(32,"instruction count"));
            for(unsigned i=0;i<ir.instruction_count;++i) {
                auto& inst=ir.instructions[i];inst.op=static_cast<::gpu_compile::IntegerBlockOp>(input.count(4,"operation"));
                inst.destination=static_cast<std::uint16_t>(input.count(37,"destination value"));
                inst.left=static_cast<std::uint16_t>(input.count(37,"left value"));
                inst.right=static_cast<std::uint16_t>(input.count(37,"right value"));
            }
            ir.return_value=static_cast<std::uint16_t>(input.count(37,"return value"));input.end();
            ok=emit_extended_leaf(ir,::gpu_compile::encode_integer_block_cpu,
                CXC_EXTENDED_DEVICE(::gpu_compile::encode_integer_block_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="compound"){
            const auto first=static_cast<::gpu_compile::BinaryOp>(input.count(5,"first operation"));
            const auto second=static_cast<::gpu_compile::BinaryOp>(input.count(5,"second operation"));
            const auto from=static_cast<::gpu_compile::CompoundIntegerSource>(input.count(1,"second argument"));
            input.end();
            ok=emit_extended_leaf(::gpu_compile::CompoundIntegerLeafIR{target,abi,first,second,from,width},
                ::gpu_compile::encode_compound_integer_leaf,CXC_EXTENDED_DEVICE(::gpu_compile::encode_compound_integer_leaf_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="load"){
            auto displacement=input.signed_value();input.end();
            ok=emit_extended_leaf(::gpu_compile::ScalarLoadLeafIR{target,abi,width,displacement},
                ::gpu_compile::encode_scalar_load_leaf,CXC_EXTENDED_DEVICE(::gpu_compile::encode_scalar_load_leaf_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="store"){
            if(width!=32&&width!=64)return fail("scalar store width must be 32 or 64");
            auto displacement=input.signed_value();input.end();
            ok=emit_extended_leaf(::gpu_compile::ScalarStoreLeafIR{target,abi,width==64?::gpu_compile::ScalarStoreWidth::I64 : ::gpu_compile::ScalarStoreWidth::I32,displacement},
                ::gpu_compile::encode_scalar_store_leaf,CXC_EXTENDED_DEVICE(::gpu_compile::encode_scalar_store_leaf_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="compare-select"||op=="compare-select4"){
            const auto predicate=static_cast<CompareOp>(input.count(9,"compare predicate"));input.end();
            ok=emit_extended_leaf(IntegerCompareSelectIR{ct,ca,predicate,width,op=="compare-select4"?std::uint8_t{4}:std::uint8_t{3}},encode_integer_compare_select,
                CXC_EXTENDED_DEVICE(encode_integer_compare_select_batch_cuda),CompareStatus::ok);
        }else if(op=="float-min"||op=="float-max"){
            input.end();
            ok=emit_extended_leaf(::gpu_compile::FloatMinmaxIR{target,abi,op=="float-max",width},
                ::gpu_compile::encode_float_minmax,CXC_EXTENDED_DEVICE(::gpu_compile::encode_float_minmax_batch_cuda),
                ::gpu_compile::Status::Ok);
        }else if(op=="madd"){
            input.end();
            ok=emit_extended_leaf(::gpu_compile::IntegerMulAddIR{target,abi,width},::gpu_compile::encode_integer_mul_add_cpu,
                CXC_EXTENDED_DEVICE(::gpu_compile::encode_integer_mul_add_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="iabs"){
            input.end();
            const auto ut=target==T::AArch64?UnaryTarget::aarch64:UnaryTarget::x86_64;
            const auto ua=abi==A::SysV?UnaryAbi::sysv:abi==A::Win64?UnaryAbi::win64:UnaryAbi::aapcs64;
            ok=emit_extended_leaf(IntegerAbsIR{ut,ua,IntegerAbsOp::abs,width},encode_integer_abs_cpu,
                CXC_EXTENDED_DEVICE(encode_integer_abs_batch_cuda),UnaryStatus::ok);
        }else if(op=="copysign"){
            input.end();
            ok=emit_extended_leaf(::gpu_compile::FloatCopysignIR{target,abi,width},::gpu_compile::encode_float_copysign_cpu,
                CXC_EXTENDED_DEVICE(::gpu_compile::encode_float_copysign_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="ptr-offset"){
            if(width!=64)return fail("pointer offset requires width 64");
            const auto scale=static_cast<std::uint8_t>(input.count(8,"pointer scale"));
            const auto displacement=input.signed_value();input.end();
            ok=emit_extended_leaf(::gpu_compile::PointerOffsetIR{target,abi,scale,displacement},::gpu_compile::encode_pointer_offset,
                CXC_EXTENDED_DEVICE(::gpu_compile::encode_pointer_offset_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="abs"){
            input.end();
            ok=emit_extended_leaf(::gpu_compile::FloatAbsIR{target,abi,width},::gpu_compile::encode_float_abs_cpu,
                CXC_EXTENDED_DEVICE(::gpu_compile::encode_float_abs_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="fma"){
            input.end();
            const auto isa=target==T::AArch64?::gpu_compile::FmaIsa::AArch64ScalarFMADD : ::gpu_compile::FmaIsa::FMA3;
            ok=emit_extended_leaf(::gpu_compile::FmaIR{target,abi,isa,width},::gpu_compile::encode_fma_cpu,
                CXC_EXTENDED_DEVICE(::gpu_compile::encode_fma_batch_cuda),::gpu_compile::Status::Ok);
        }else if(op=="bswap"){
            input.end();
            const auto ut=target==T::AArch64?UnaryTarget::aarch64:UnaryTarget::x86_64;
            const auto ua=abi==A::SysV?UnaryAbi::sysv:abi==A::Win64?UnaryAbi::win64:UnaryAbi::aapcs64;
            ok=emit_extended_leaf(ByteSwapIR{ut,ua,ByteSwapOp::bswap,width},encode_byte_swap_cpu,
                CXC_EXTENDED_DEVICE(encode_byte_swap_batch_cuda),UnaryStatus::ok);
        }else if(op=="rol"||op=="ror"){
            using RT=::gpu_compile::RotateTarget;using RA=::gpu_compile::RotateAbi;
            const auto amount=static_cast<std::uint8_t>(input.count(63,"rotate amount"));input.end();
            ok=emit_extended_leaf(::gpu_compile::RotateIR{target==T::AArch64?RT::AArch64:RT::X86_64,
                abi==A::SysV?RA::SysV:abi==A::Win64?RA::Win64:RA::AAPCS64,
                op=="rol"?::gpu_compile::RotateOp::Rol : ::gpu_compile::RotateOp::Ror,width,amount},
                ::gpu_compile::encode_rotate,CXC_EXTENDED_DEVICE(::gpu_compile::encode_rotate_batch_cuda),::gpu_compile::RotateStatus::Ok);
        }else if(op=="cmp"){
            const auto predicate=static_cast<CompareOp>(input.count(9,"compare predicate"));
            const auto literal=input.unsigned_value();input.end();
            if(width!=64)return fail("extended comparison requires width 64");
            ok=emit_extended_leaf(WideCompareConstIR{ct,ca,predicate,literal},encode_wide_compare_const_cpu,
                CXC_EXTENDED_DEVICE(encode_wide_compare_const_batch_cuda),CompareStatus::ok);
        }else if(op=="call"){
            auto symbol=static_cast<lowir::SymbolId>(input.count(UINT32_MAX-1,"local symbol ID"));input.end();
            DirectCallCode code;Device used=Device::cpu;
#if defined(CXC_GPU_CUDA)
            if(requested!=Device::cpu) {
                std::string error;
                auto emitted=encode_direct_call_batch_gpu({{target,abi,symbol}},error);
                if(error.empty()&&emitted.size()==1) {code=std::move(emitted.front());used=Device::gpu;}
                else if(requested==Device::gpu)return fail(error.empty()?"CUDA call encoder did not return one result":error);
            }
#else
            if(requested==Device::gpu)return fail("GPU call encoder unavailable");
#endif
            if(used==Device::cpu)code=encode_direct_call_cpu(target,abi,symbol);
            if(code.status!=DirectCallStatus::ok)return fail("unsupported call ABI");
            begin_result("leaf-encode",used);std::cout<<",\"bytes\":";hex_bytes(code.bytes.data(),code.bytes.size());
            std::cout<<",\"relocations\":[";
            for(std::size_t i=0;i<code.relocations.size();++i){if(i)std::cout<<',';const auto& r=code.relocations[i];
                std::cout<<"{\"symbol\":"<<r.symbol<<",\"offset\":"<<r.offset
                    <<",\"kind\":"<<unsigned(r.kind)<<",\"addend\":"<<r.addend<<'}';}
            std::cout<<']';ok=true;
        }else return fail("unsupported leaf operation");
        if(!ok)return fail("leaf encoding failed or selected device unavailable");
    } else if(command=="relocate-aarch64"){
        const auto address=input.unsigned_value(),size=input.count(max_source_size,"section size");
        std::vector<std::uint8_t> bytes;bytes.reserve(size);
        for(std::size_t i=0;i<size;++i)bytes.push_back(static_cast<std::uint8_t>(input.count(255,"byte")));
        const auto count=input.count(max_items,"relocation count");
        std::vector<AArch64BranchRelocationInput> inputs;
        for(std::size_t i=0;i<count;++i){
            const auto kind=input.token();if(kind!="call26"&&kind!="jump26")return fail("unknown branch relocation");
            inputs.push_back({input.unsigned_value(),input.unsigned_value(),input.signed_value(),
                kind=="call26"?AArch64BranchRelocationKind::call26:AArch64BranchRelocationKind::jump26});
        }
        input.end();std::string error;Device used=Device::cpu;
#if defined(CXC_GPU_CUDA)
        if(requested!=Device::cpu) {
            if(apply_aarch64_branch_relocations_gpu(bytes,inputs,address,error))used=Device::gpu;
            else if(requested==Device::gpu)return fail(error);
        }
#else
        if(requested==Device::gpu)return fail("GPU AArch64 branch relocation unavailable");
#endif
        if(used==Device::cpu && !apply_aarch64_branch_relocations(bytes,inputs,address,error))return fail(error);
        begin_result("relocate-aarch64",used);std::cout<<",\"section\":";hex_bytes(bytes.data(),bytes.size());
    } else if (command == "resident") {
        auto buffer = ResidentBuffer::create(source.size(), requested); if (!buffer) return fail(buffer.error);
        std::string error; std::vector<std::uint8_t> bytes(source.size());
        if (!buffer.value.write(0, source.data(), source.size(), error) || !buffer.value.read(0, bytes.data(), bytes.size(), error)) return fail(error);
        const auto used = buffer.used;
        if (!buffer.value.release(error)) return fail(error);
        begin_result("resident-transfer", used); std::cout << ",\"byteSize\":" << bytes.size() << ",\"bytes\":"; hex_bytes(bytes.data(), bytes.size());
    } else return fail("unknown stage: " + command);
    std::cout << "}\n";
    return std::cout ? 0 : 1;
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--help") { usage(); return 0; }
    if (argc == 2 && std::string(argv[1]) == "--capabilities") {
        std::cout << "{\"schema\":\"cxc.gpu-stage.v1\",\"ok\":true,\"cpu\":true,\"cudaBuilt\":"
            << (gpu_backend_built() ? "true" : "false")
            << ",\"cliStages\":[\"byte-classification\",\"dataflow\",\"reachability\",\"relocation\",\"use-def\",\"brackets\",\"integer-representability\",\"lowered-type-equality\",\"lowered-integer-conversion\",\"resident-transfer\",\"lowir-facts\",\"link-symbols\",\"link-object-symbols\",\"link-archive-plan\",\"resident-session\",\"resident-session-stream\",\"utf8\",\"source-lines\",\"identifier-runs\",\"numbers\",\"punctuators\",\"scope-names\",\"lexical-states\",\"qualified-types\",\"strict-flow\",\"raw-literals\",\"comment-boundaries\",\"physical-positions\",\"resident-artifacts\",\"resident-dependencies\",\"leaf-encode\",\"coff-leaf\",\"coff-lowir\",\"elf-lowir\",\"coff-object-info\",\"coff-link-symbols\",\"coff-link-exe\",\"relocate-aarch64\"],\"targetIsaIndependent\":true,\"integerModel\":\"lowered-width-without-cpp-promotions\",\"useDefGpuScope\":\"owner-lookup-with-host-csr-assembly\",\"sharedResidentPipeline\":false}\n";
        return 0;
    }
    if (argc < 2 || (argc < 3 && std::string(argv[1]) != "resident-session-stream")) { usage(); return 2; }
    command = argv[1];
    bool tokens = false, rounds_specified = false; std::uint32_t maximum_rounds = 4096;
    try {
        for (int i = 2; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--output") {
                if (!output_path.empty() || ++i >= argc) return fail("--output needs one file");
                output_path = argv[i];
            } else if (arg == "--import-library") {
                if (import_library_paths.size() >= 32 || ++i >= argc)
                    return fail("--import-library needs a file with at most 32 libraries");
                import_library_paths.emplace_back(argv[i]);
            } else if (arg == "--symbol") {
                if (!symbol_name.empty() || ++i >= argc) return fail("--symbol needs one name");
                symbol_name = argv[i];
            } else if (arg == "--tokens") { if (tokens) return fail("--tokens specified more than once"); tokens = true; }
            else if (arg == "--device" || arg == "--compile-device" || arg.compare(0, 17, "--compile-device=") == 0 || arg.compare(0, 9, "--device=") == 0) {
                const auto equal = arg.find('=');
                if (equal == std::string::npos && ++i >= argc) return fail("--device requires cpu, gpu, or auto");
                const auto value = equal == std::string::npos ? std::string(argv[i]) : arg.substr(equal + 1);
                if (value == "cpu") requested = Device::cpu; else if (value == "gpu") requested = Device::gpu;
                else if (value == "auto") requested = Device::automatic; else return fail("invalid execution device: " + value);
            } else if (arg == "--max-rounds" || arg.compare(0, 13, "--max-rounds=") == 0) {
                if (rounds_specified) return fail("--max-rounds specified more than once");
                rounds_specified = true;
                const auto equal = arg.find('=');
                if (equal == std::string::npos && ++i >= argc) return fail("--max-rounds requires a positive integer");
                const auto value = parse_unsigned(equal == std::string::npos ? argv[i] : arg.substr(equal + 1));
                if (value == 0 || value > UINT32_MAX) return fail("--max-rounds is outside positive uint32 range");
                maximum_rounds = static_cast<std::uint32_t>(value);
            } else if (!arg.empty() && arg[0] == '-') return fail("unknown option: " + arg);
            else if (input_path.empty()) input_path = arg;
            else return fail("exactly one INPUT file is required");
        }
        if (!output_path.empty() && command != "coff-leaf" && command != "coff-lowir" && command != "elf-lowir" && command != "coff-link-exe") return fail("--output requires object or executable generation");
        if (!symbol_name.empty() && command != "coff-lowir" && command != "elf-lowir" && command != "coff-link-exe") return fail("--symbol requires LowIR object or COFF executable generation");
        if (!import_library_paths.empty() && command != "coff-link-exe")
            return fail("--import-library applies to coff-link-exe");
        if (tokens && command != "classify") return fail("--tokens applies only to classify");
        if (rounds_specified && command != "flow" && command != "strict-flow" && command != "reachability" && command != "lowir-facts") return fail("--max-rounds applies only to flow, reachability or lowir-facts");
        if (command == "resident-session-stream") {
            if (!input_path.empty()) return fail("resident-session-stream reads commands from stdin");
            return run_resident_session_stream(std::cin, requested, std::cout);
        }
        if (input_path.empty()) return fail("INPUT file is required");
        std::error_code ec; const std::filesystem::path path(input_path);
        if (!std::filesystem::is_regular_file(path, ec) || ec) return fail("INPUT must be an ordinary file");
        const auto size = std::filesystem::file_size(path, ec); if (ec) return fail("cannot determine INPUT size");
        if (size > max_source_size) return fail("INPUT exceeds 16 MiB");
        std::ifstream stream(path, std::ios::binary); if (!stream) return fail("cannot open INPUT");
        const std::string source((std::istreambuf_iterator<char>(stream)), {});
        if (stream.bad()) return fail("failed while reading INPUT");
        if (source.size() > max_source_size) return fail("INPUT exceeds 16 MiB");
        return execute(source, tokens, maximum_rounds);
    } catch (const std::exception& ex) { return fail(ex.what()); }
}
