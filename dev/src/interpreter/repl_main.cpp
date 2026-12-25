// SPDX-License-Identifier: Apache-2.0
#include "repl.hpp"
#include "repl_bookmarks.hpp"
#include "repl_completion.hpp"
#include "repl_history_search.hpp"
#include "repl_function_introspection.hpp"
#include "repl_history_range.hpp"
#include "repl_type_display.hpp"
#include "repl_function_named_context.hpp"
#include <algorithm>
#include <charconv>
#include "repl_script.hpp"
#include "cli_support.hpp"
#include "../../cxc_platform.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {
using namespace cxc::interpret;
std::string display_array_type(const ReplArray& array) {
    return std::string(array.read_only ? "const " : "") + format_repl_type(array.element_type) +
           "[" + std::to_string(array.elements.size()) + "]";
}
std::string display_array_value(const ReplArray& array) {
    std::string result = "{";
    bool first = true;
    for (const auto& element : array.elements) {
        if (!first) result += ", ";
        first = false;
        result += element ? format_repl_scalar(*element) : "<uninitialized>";
    }
    return result + "}";
}
struct Options {
    bool json = false, no_prompt = false, help = false, version = false, capabilities = false;
    bool evaluation = false, scripted = false;
    std::string expression, script;
    cxc::Strings script_arguments;
};
bool parse(const cxc::Strings& arguments, Options& options, std::string& error) {
    // Find the requested error protocol even when an earlier option is
    // malformed. Only unowned flags and delimiters count: --eval and
    // --script consume the following token, including option-shaped values.
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const auto& argument = arguments[i];
        if (argument == "--") break;
        if (argument == "--json" || argument == "--jsonl") options.json = true;
        if ((argument == "--eval" || argument == "--script") && i + 1 < arguments.size()) ++i;
    }
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const auto& argument = arguments[i];
        if(argument=="--") {
            if(!options.scripted){error="script arguments require --script";return false;}
            options.script_arguments.assign(arguments.begin()+static_cast<std::ptrdiff_t>(i+1),arguments.end());
            break;
        }
        if (argument == "--json" || argument == "--jsonl") continue;
        if (argument == "--no-prompt") { options.no_prompt = true; continue; }
        if (argument == "--help" || argument == "-h") { options.help = true; continue; }
        if (argument == "--version") { options.version = true; continue; }
        if (argument == "--capabilities") { options.capabilities = true; continue; }
        const auto equal = argument.find('=');
        const auto flag = argument.substr(0, equal);
        if (flag != "--eval" && flag != "--script") { error = "unknown option: " + flag; return false; }
        std::string value;
        if (equal != std::string::npos) value = argument.substr(equal + 1);
        else if (i + 1 < arguments.size()) value = arguments[++i];
        else { error = "missing value for " + flag; return false; }
        if (value.empty()) { error = "empty value for " + flag; return false; }
        if (flag == "--eval") {
            if (options.evaluation) { error = "repeated --eval"; return false; }
            options.evaluation = true; options.expression = value;
        } else {
            if (options.scripted) { error = "repeated --script"; return false; }
            options.scripted = true; options.script = value;
        }
    }
    if (options.evaluation && options.scripted) { error = "--eval and --script are separate input modes"; return false; }
    return true;
}
bool terminal() {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}
class Console {
    Session session_;
    ReplBookmarks bookmarks_;
    const Options& options_;
    std::size_t cell_ = 0, first_line_ = 1;
    void prefix(const char* kind, bool ok = true) {
        std::cout << "{\"format\":\"cxc.repl.v1\",\"mode\":\"interpret\",\"ok\":" << (ok ? "true" : "false")
                  << ",\"code\":\"" << (ok ? "ok" : "error") << "\",\"kind\":";
        cli::string(std::cout, kind);
        std::cout << ",\"cell\":" << cell_ << ",\"cellStartLine\":" << first_line_;
    }
    void message(const char* kind, const std::string& text) {
        if (options_.json) {
            prefix(kind); std::cout << ",\"message\":"; cli::string(std::cout, text);
            std::cout << ",\"value\":null}\n";
        } else if (!text.empty()) std::cout << text << '\n';
    }
    void error(const Error& value) {
        if (options_.json) {
            prefix("error", false); std::cout << ",\"error\":"; cli::error(std::cout, value); std::cout << "}\n";
        } else std::cerr << "cxc-repl:" << first_line_ << "[" << cli::error_name(value.code) << "]: " << value.message << '\n';
    }
    bool submit(std::string_view source) {
        ++cell_;
        const auto result = session_.submit(source);
        if (!result) { error(result.error); return false; }
        const auto& reply = *result;
        if (options_.json) {
            prefix("reply");
            std::cout << ",\"message\":"; cli::string(std::cout, reply.message);
            std::cout << ",\"type\":";
            if (reply.text) cli::string(std::cout, "string");
            else if (reply.has_value) cli::string(std::cout, cli::type_name(reply.value));
            else std::cout << "null";
            std::cout << ",\"value\":";
            if (reply.text) cli::string(std::cout, reply.text->bytes());
            else if (reply.has_value) cli::scalar_value(std::cout, reply.value);
            else std::cout << "null";
            if (reply.text) {
                std::cout << ",\"result\":{\"type\":\"string\",\"value\":";
                cli::string(std::cout, reply.text->bytes()); std::cout << '}';
            } else if (reply.has_value) { std::cout << ",\"result\":"; cli::scalar(std::cout, reply.value); }
            std::cout << "}\n";
        } else if (reply.text) std::cout << reply.text->display() << '\n';
        else if (reply.has_value) std::cout << cli::render(reply.value) << '\n';
        else if (!reply.message.empty()) std::cout << reply.message << '\n';
        return true;
    }
    bool command(const std::string& source, bool& quit) {
        if (source == ":quit" || source == ":q") { quit = true; message("quit", "bye"); return true; }
        if (source == ":help") {
            message("help", ":help :vars :functions :types :history [prefix] :history-search TEXT :history-range FIRST LAST [prefix] :binding NAME :parameter FUNCTION INDEX :describe FUNCTION :complete [text] :bookmark NAME :bookmarks :restore NAME :reset :cancel :quit"); return true;
        }
        if(source.starts_with(":bookmark ")){
            auto result=bookmarks_.save(source.substr(10),session_.history());
            if(result!=ReplBookmarkSaveResult::saved){error({ErrorCode::syntax,"bookmark name is empty or already in use"});return false;}
            message("bookmark","history captured");return true;
        }
        if(source==":bookmarks"){
            const auto names=bookmarks_.names();
            if(options_.json){
                prefix("bookmarks");std::cout<<",\"names\":[";
                for(std::size_t i=0;i<names.size();++i){if(i)std::cout<<',';cli::string(std::cout,names[i]);}
                std::cout<<"]}\n";
            }else for(const auto& name:names)std::cout<<name<<'\n';
            return true;
        }
        if(source.starts_with(":restore ")){
            auto plan=bookmarks_.restore(source.substr(9));
            if(!plan){error({ErrorCode::syntax,"unknown bookmark"});return false;}
            session_.reset();
            for(const auto& command:plan->commands)if(!submit(command))return false;
            message("restore","bookmark replay complete");return true;
        }
        if (source == ":reset") { session_.reset(); message("reset", "session reset"); return true; }
        if (source == ":vars") {
            if (options_.json) {
                prefix("variables"); std::cout << ",\"variables\":[";
                bool first = true;
                for (const auto& [name, value] : session_.variables()) {
                    if (!first) std::cout << ',';
                    first = false;
                    std::cout << "{\"name\":"; cli::string(std::cout, name);
                    std::cout << ",\"result\":"; cli::scalar(std::cout, value.value); std::cout << '}';
                }
                for (const auto& [name, value] : session_.texts()) {
                    if (!first) std::cout << ',';
                    first = false;
                    std::cout << "{\"name\":"; cli::string(std::cout, name);
                    std::cout << ",\"result\":{\"type\":\"string\",\"value\":";
                    cli::string(std::cout, value.bytes()); std::cout << "}}";
                }
                for (const auto& [name, array] : session_.arrays()) {
                    if (!first) std::cout << ',';
                    first = false;
                    std::cout << "{\"name\":";
                    cli::string(std::cout, name);
                    std::cout << ",\"result\":{\"type\":";
                    cli::string(std::cout, display_array_type(array));
                    std::cout << ",\"value\":[";
                    for (std::size_t i = 0; i < array.elements.size(); ++i) {
                        if (i) std::cout << ',';
                        if (array.elements[i]) cli::scalar(std::cout, *array.elements[i]);
                        else std::cout << "null";
                    }
                    std::cout << "]}}";
                }
                std::cout << "]}\n";
            } else {
                for (const auto& [name, value] : session_.variables())
                    std::cout << name << " : " << cli::type_name(value.value) << " = " << cli::render(value.value) << '\n';
                for (const auto& [name, value] : session_.texts())
                    std::cout << name << " : string = " << value.display() << '\n';
                for (const auto& [name, array] : session_.arrays())
                    std::cout << name << " : " << display_array_type(array) << " = " << display_array_value(array) << '\n';
            }
            return true;
        }
        if (source == ":functions") {
            if (options_.json) {
                prefix("functions"); std::cout << ",\"functions\":[";
                bool first = true;
                for (const auto& [name, function] : session_.functions()) {
                    if (!first) std::cout << ',';
                    first = false;
                    std::cout << "{\"name\":"; cli::string(std::cout, name);
                    std::cout << ",\"resultType\":"; cli::string(std::cout, lowir_model::spelling(function.result));
                    std::cout << ",\"parameterCount\":" << function.parameters.size() << '}';
                }
                std::cout << "]}\n";
            } else for (const auto& [name, function] : session_.functions())
                std::cout << name << " (" << function.parameters.size() << " parameters) -> " << lowir_model::spelling(function.result) << '\n';
            return true;
        }
        if (source == ":types") {
            if (options_.json) {
                prefix("types"); std::cout << ",\"types\":[";
                bool first=true;
                for (const auto& [name,type] : session_.types()) {
                    if(!first) std::cout << ',';
                    first=false;
                    std::cout << "{\"name\":"; cli::string(std::cout,name);
                    std::cout << ",\"type\":"; cli::string(std::cout,lowir_model::spelling(type));
                    std::cout << '}';
                }
                std::cout << "]}\n";
            } else for (const auto& [name,type] : session_.types())
                std::cout << name << " : " << lowir_model::spelling(type) << '\n';
            return true;
        }
        if (source == ":complete" || source.starts_with(":complete ")) {
            const auto query = source.size() > 10 ? source.substr(10) : std::string{};
            const auto candidates = ReplCompletionSnapshot(session_).complete(query, query.size());
            auto kind = [](ReplCompletionKind value) -> const char* {
                switch (value) {
                case ReplCompletionKind::variable: return "variable";
                case ReplCompletionKind::function: return "function";
                case ReplCompletionKind::type: return "type";
                case ReplCompletionKind::keyword: return "keyword";
                }
                return "unknown";
            };
            if (options_.json) {
                prefix("completion"); std::cout << ",\"candidates\":[";
                bool first = true;
                for (const auto& item : candidates) {
                    if (!first) std::cout << ',';
                    first = false;
                    std::cout << "{\"text\":"; cli::string(std::cout, item.text);
                    std::cout << ",\"kind\":"; cli::string(std::cout, kind(item.kind));
                    std::cout << ",\"begin\":" << item.begin << ",\"end\":" << item.end;
                    if (item.has_type) {
                        std::cout << ",\"type\":";
                        cli::string(std::cout, lowir_model::spelling(item.type));
                    }
                    if (item.has_signature) {
                        std::cout << ",\"resultType\":";
                        cli::string(std::cout, lowir_model::spelling(item.result_type));
                        std::cout << ",\"parameters\":[";
                        for (std::size_t p = 0; p < item.parameters.size(); ++p) {
                            if (p) std::cout << ',';
                            std::cout << "{\"name\":";
                            cli::string(std::cout, item.parameters[p].name);
                            std::cout << ",\"type\":";
                            cli::string(std::cout, lowir_model::spelling(item.parameters[p].type));
                            std::cout << '}';
                        }
                        std::cout << ']';
                    }
                    std::cout << '}';
                }
                std::cout << "]}\n";
            } else for (const auto& item : candidates) {
                std::cout << item.text << " (" << kind(item.kind) << ')';
                if (item.has_type) std::cout << " : " << lowir_model::spelling(item.type);
                if (item.has_signature) {
                    std::cout << " (";
                    for (std::size_t p = 0; p < item.parameters.size(); ++p) {
                        if (p) std::cout << ", ";
                        std::cout << lowir_model::spelling(item.parameters[p].type) << ' ' << item.parameters[p].name;
                    }
                    std::cout << ") -> " << lowir_model::spelling(item.result_type);
                }
                std::cout << '\n';
            }
            return true;
        }
        if(source.starts_with(":describe ")){
            const auto name=source.substr(10);
            auto description=describe_repl_function(session_,name);
            if(!description){error({ErrorCode::syntax,"unknown function"});return false;}
            if(options_.json){
                prefix("describe");std::cout<<",\"signature\":";cli::string(std::cout,description->signature);
                std::cout<<",\"source\":";if(description->has_declaration_source)cli::string(std::cout,description->declaration_source);else std::cout<<"null";
                std::cout<<",\"locals\":[";
                for(std::size_t i=0;i<description->locals.size();++i){
                    if(i)std::cout<<',';const auto& local=description->locals[i];
                    std::cout<<"{\"name\":";cli::string(std::cout,local.name);
                    std::cout<<",\"type\":";cli::string(std::cout,lowir_model::spelling(local.type));
                    std::cout<<",\"offset\":"<<local.offset<<",\"depth\":"<<local.depth<<'}';
                }
                std::cout<<"]}\n";
            }else if(auto text=format_repl_function_description(session_,name))std::cout<<*text<<'\n';
            return true;
        }
        if(source.starts_with(":history-range ")) {
            std::istringstream input(source.substr(15));
            std::string first_text,last_text,filter;
            std::uint64_t first=0,last=0;
            auto parse_id=[](const std::string& value,std::uint64_t& id) {
                auto parsed=std::from_chars(value.data(),value.data()+value.size(),id);
                return parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size();
            };
            if(!(input>>first_text>>last_text)||!parse_id(first_text,first)||!parse_id(last_text,last)||first>last) {
                error({ErrorCode::syntax,"history-range requires FIRST LAST with FIRST <= LAST"});return false;
            }
            std::getline(input>>std::ws,filter);
            auto entries=session_.history().reverse_prefix("",session_.history().size());
            std::reverse(entries.begin(),entries.end());
            auto selected=ReplHistoryRangeSelection::select(entries,{{first,last}},filter,128);
            if(options_.json) {
                prefix("historyRange");std::cout<<",\"entries\":[";
                for(std::size_t i=0;i<selected.size();++i) {
                    if(i)std::cout<<',';
                    std::cout<<"{\"id\":"<<selected[i].id<<",\"source\":";
                    cli::string(std::cout,selected[i].source);std::cout<<'}';
                }
                std::cout<<"]}\n";
            } else for(const auto& entry:selected)std::cout<<entry.id<<"  "<<entry.source<<'\n';
            return true;
        }
        if(source.starts_with(":binding ")) {
            const auto name=source.substr(9);
            const auto array=session_.arrays().find(name);
            if(array!=session_.arrays().end()) {
                const auto type=display_array_type(array->second);
                const auto value=display_array_value(array->second);
                if(options_.json) {
                    prefix("binding");std::cout<<",\"name\":";cli::string(std::cout,name);
                    std::cout<<",\"type\":";cli::string(std::cout,type);
                    std::cout<<",\"value\":";cli::string(std::cout,value);std::cout<<"}\n";
                } else std::cout<<name<<" : "<<type<<" = "<<value<<'\n';
                return true;
            }
            const auto found=session_.variables().find(name);
            if(found==session_.variables().end()){error({ErrorCode::syntax,"unknown binding"});return false;}
            const auto type=format_repl_binding_type(found->second);
            const auto value=format_repl_scalar(found->second.value);
            if(options_.json) {
                prefix("binding");std::cout<<",\"name\":";cli::string(std::cout,name);
                std::cout<<",\"type\":";cli::string(std::cout,type);
                std::cout<<",\"value\":";cli::string(std::cout,value);std::cout<<"}\n";
            } else std::cout<<name<<" : "<<type<<" = "<<value<<'\n';
            return true;
        }
        if(source.starts_with(":parameter ")) {
            std::istringstream input(source.substr(11));
            std::string name,index_text,extra;
            std::size_t index=0;
            if(!(input>>name>>index_text) || (input>>extra)){
                error({ErrorCode::syntax,"parameter requires FUNCTION INDEX"});return false;
            }
            auto parsed=std::from_chars(index_text.data(),index_text.data()+index_text.size(),index);
            if(parsed.ec!=std::errc{} || parsed.ptr!=index_text.data()+index_text.size()){
                error({ErrorCode::syntax,"invalid parameter index"});return false;
            }
            auto entries=describe_repl_named_parameter(describe_repl_named_context(session_,name),index);
            if(entries.empty() || !entries.front().parameter){
                error({ErrorCode::syntax,"parameter unavailable"});return false;
            }
            const auto& parameter=*entries.front().parameter;
            const auto type=format_repl_type(parameter.type);
            if(options_.json) {
                prefix("parameter");std::cout<<",\"function\":";cli::string(std::cout,name);
                std::cout<<",\"index\":"<<index<<",\"name\":";cli::string(std::cout,parameter.name);
                std::cout<<",\"type\":";cli::string(std::cout,type);std::cout<<"}\n";
            } else std::cout<<parameter.name<<" : "<<type<<'\n';
            return true;
        }
        if(source.starts_with(":history-search ")){
            const auto query=source.substr(16);
            auto matches=ReplHistorySearch::substring(session_.history(),query,128);
            if(options_.json){
                prefix("historySearch");std::cout<<",\"entries\":[";
                for(std::size_t i=0;i<matches.size();++i){
                    if(i)std::cout<<',';auto& match=matches[i];
                    std::cout<<"{\"id\":"<<match.entry.id<<",\"source\":";cli::string(std::cout,match.entry.source);
                    std::cout<<",\"begin\":"<<match.begin<<",\"end\":"<<match.end<<'}';
                }
                std::cout<<"]}\n";
            }else for(const auto& match:matches)std::cout<<match.entry.id<<"  "<<match.entry.source<<'\n';
            return true;
        }
        if (source == ":history" || source.starts_with(":history ")) {
            const std::string prefix_text = source.size() > 9 ? source.substr(9) : std::string{};
            const auto entries = session_.history().reverse_prefix(prefix_text, 128);
            if (options_.json) {
                prefix("history"); std::cout << ",\"newestFirst\":true,\"limit\":128,\"retained\":" << session_.history().size()
                    << ",\"retainedBytes\":" << session_.history().bytes() << ",\"prefix\":";
                cli::string(std::cout, prefix_text); std::cout << ",\"entries\":[";
                bool first = true;
                for (const auto& entry : entries) {
                    if (!first) std::cout << ',';
                    first = false;
                    std::cout << "{\"id\":" << entry.id << ",\"source\":"; cli::string(std::cout, entry.source);
                    std::cout << ",\"displayed\":";
                    if (entry.displayed) cli::string(std::cout, *entry.displayed); else std::cout << "null";
                    std::cout << ",\"errorCode\":";
                    if (entry.error_category) cli::string(std::cout, cli::error_name(*entry.error_category)); else std::cout << "null";
                    std::cout << '}';
                }
                std::cout << "]}\n";
            } else for (const auto& entry : entries) std::cout << entry.id << "  " << entry.source << '\n';
            return true;
        }
        error({ErrorCode::syntax, "unknown REPL command"}); return false;
    }
public:
    explicit Console(const Options& options) : options_(options) {}
    bool bind_script_arguments() {
        std::vector<std::string_view> arguments{options_.script};
        for(const auto& value:options_.script_arguments)arguments.push_back(value);
        auto result=session_.set_script_arguments(arguments);
        if(!result){error(result.error);return false;}
        return true;
    }
    int evaluate() {
        std::istringstream input(options_.expression);
        return stream(input, false, true);
    }
    int stream(std::istream& input, bool prompt, bool strict = false) {
        constexpr std::size_t maximum = 1024 * 1024;
        ReplScriptSegmenter segmenter;
        std::size_t line = 0, base = 0;
        bool pending = false, failed = false, quit = false;
        std::string source;
        auto execute = [&](const std::vector<ScriptStatement>& statements) {
            for (const auto& statement : statements) {
                first_line_ = base + statement.line_begin;
                if (!submit(statement.source)) failed = true;
            }
        };
        auto clear = [&] { segmenter.reset(); pending = false; };
        while (!quit) {
            if (prompt) std::cout << (pending ? "... " : "cxc> ") << std::flush;
            if (!std::getline(input, source)) break;
            ++line;
            if (!source.empty() && source.back() == '\r') source.pop_back();
            first_line_ = line;
            if (source == ":cancel") { clear(); message("cancelled", "pending input cancelled"); continue; }
            if (( !pending || source == ":quit" || source == ":q") && !source.empty() && source.front() == ':') {
                if (!command(source, quit)) failed = true;
                if (quit) clear();
                continue;
            }
            if (!pending) base = line - 1;
            if (source.size() >= maximum || segmenter.bytes_received() > maximum - source.size() - 1) {
                clear(); error({ErrorCode::limit, "input cell exceeds 1048576 bytes"}); failed = true; continue;
            }
            source.push_back('\n');
            auto feed = segmenter.feed(source);
            if (!feed) { error(feed.error); failed = true; clear(); continue; }
            execute(feed->statements);
            pending = feed->needs_more_input;
            if (!pending) clear();
        }
        if (pending) {
            auto finish = segmenter.finish();
            if (!finish) { first_line_ = line; error(finish.error); failed = true; }
            else {
                execute(finish->statements);
                if (finish->incomplete) {
                    first_line_ = base + finish->incomplete->line;
                    error({ErrorCode::syntax, finish->incomplete->message}); failed = true;
                }
            }
        }
        if (input.bad()) { first_line_ = line; error({ErrorCode::malformed, "input stream failed"}); return 1; }
        return (strict || options_.scripted) && failed ? 1 : 0;
    }
};
int run(const cxc::Strings& arguments) {
    Options options; std::string error;
    if (!parse(arguments, options, error)) {
        if (options.json) {
            std::cout << "{\"format\":\"cxc.repl.v1\",\"mode\":\"interpret\",\"ok\":false,\"error\":";
            cli::error(std::cout, {ErrorCode::malformed, error}); std::cout << "}\n";
        } else std::cerr << "cxc-repl: " << error << '\n';
        return 2;
    }
    if (options.help) {
        std::cout << "Usage: cxc-repl [--jsonl] [--no-prompt]\n"
                     "       cxc-repl [--jsonl] --eval EXPRESSION\n"
                     "       cxc-repl [--jsonl] --script FILE|- [-- ARGS...]\n"
                     "       cxc-repl --capabilities | --version\n";
        return 0;
    }
    if (options.version) { std::cout << "CXC persistent REPL 1\n"; return 0; }
    if (options.capabilities) {
        std::cout << "{\"format\":\"cxc.repl.capabilities/1\",\"mode\":\"interpret\",\"machineCode\":false,"
                     "\"persistentSession\":true,\"variables\":true,\"text\":true,\"functions\":true,\"multiline\":true,"
                     "\"history\":true,\"historyPrefixSearch\":true,\"reset\":true,\"cancellation\":\"pending-input\","
                     "\"typeAliases\":true,\"textByteIndexing\":true,\"fixedScalarArrays\":true,\"scriptArguments\":true,"
                     "\"fullCppSemantics\":false,\"modules\":false,\"hostCalls\":false,\"typeOnly\":false}\n";
        return 0;
    }
    Console console(options);
    if(options.scripted&&!console.bind_script_arguments())return 1;
    if (options.evaluation) return console.evaluate();
    if (!options.scripted || options.script == "-")
        return console.stream(std::cin, !options.scripted && !options.json && !options.no_prompt && terminal());
    std::ifstream file;
#ifdef _WIN32
    file.open(std::filesystem::path(cxc::wide(options.script)), std::ios::binary);
#else
    file.open(options.script, std::ios::binary);
#endif
    if (!file) {
        if (options.json) {
            std::cout << "{\"format\":\"cxc.repl.v1\",\"mode\":\"interpret\",\"ok\":false,\"error\":";
            cli::error(std::cout, {ErrorCode::malformed, "cannot open the declared REPL script"}); std::cout << "}\n";
        } else std::cerr << "cxc-repl: cannot open script " << options.script << '\n';
        return 1;
    }
    return console.stream(file, false);
}
}
#ifndef CXC_REPL_NO_MAIN
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    cxc::Strings arguments;
    for (int i = 0; i < argc; ++i) arguments.push_back(cxc::narrow(argv[i]));
    return run(arguments);
}
#else
int main(int argc, char** argv) { return run(cxc::Strings(argv, argv + argc)); }
#endif
#endif // CXC_REPL_NO_MAIN
