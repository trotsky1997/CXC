// SPDX-License-Identifier: Apache-2.0
// Included inside driver:: after the ordinary observation and object actions.
// Single-threaded CPU driver only. A continuation lives for one action. The
// parent alone owns the final output transactions and acceptance receipt.
namespace header_batch {

#if !__STDC_HOSTED__ || defined(__linux__) || defined(__APPLE__)
long spawn()
{
#if __STDC_HOSTED__
    return ::fork();
#else
    return cx_linux_fork();
#endif
}

[[noreturn]] void done(int rc)
{
    std::cerr.flush();
    std::cout.flush();
#if __STDC_HOSTED__
    ::_exit(rc);
#else
    cx_linux_exit_group(rc);
    for (;;) {}
#endif
}

int collect(long pid)
{
    if (pid <= 0) return -1;
    int status = 0;
    for (;;) {
#if __STDC_HOSTED__
        long result = ::waitpid(static_cast<int>(pid), &status, 0);
        if (result < 0 && errno == EINTR) continue;
#else
        long result = cx_linux_waitpid(static_cast<int>(pid), &status, 0);
        if (result == -4) continue;
#endif
        return result == pid && !(status & 127) ? (status >> 8) & 255 : -1;
    }
}

// Permit ordinary hidden components such as .build without collapsing
// symlinks, dot components or a spelling seen by the preprocessor.
bool batch_path(const std::string& name)
{
    if (!NativeTuDependencyFacts::valid_text(name) || name.front() != '/' || name.back() == '/') return false;
    for (size_t i = 0; i < name.size();) {
        auto end = name.find('/', i + 1);
        if (end == std::string::npos) end = name.size();
        if (end == i + 1 || (end == i + 2 && name[i+1] == '.') ||
            (end == i + 3 && name[i+1] == '.' && name[i+2] == '.')) return false;
        i = end;
    }
    return true;
}

// Recognize only complete literal directives and blank or // lines.
// The ordinary preprocessor still executes every directive. The last
// shared directive must really open and return from a header.
struct Leading {
    std::string text;
    std::vector<size_t> ends;
};

void leading_includes(const std::string& name, Leading& result)
{
    std::ifstream in(name, std::ios::binary);
    if (!in) return;
    auto& prefix = result.text;
    for (;;) {
        char c = 0;
        const auto start = prefix.size();
        do {
            if (prefix.size() >= 8192 || !in.get(c) || c == '\\' || c == '?' ||
                (c != '\t' && c != '\n' && c != '\r' && (c < ' ' || c > '~'))) return;
            prefix.push_back(c);
        } while (c != '\n');
        auto end = prefix.size() - 1;
        if (end > start && prefix[end - 1] == '\r') --end;
        size_t i = start;
        while (i < end && (prefix[i] == ' ' || prefix[i] == '\t')) ++i;
        if (i == end || prefix.compare(i, 2, "//") == 0) continue;
        if (prefix.compare(i, 8, "#include") != 0) return;
        i += 8;
        while (i < end && (prefix[i] == ' ' || prefix[i] == '\t')) ++i;
        if (i >= end || (prefix[i] != '"' && prefix[i] != '<')) return;
        const char close = prefix[i++] == '"' ? '"' : '>';
        const auto body = i;
        for (; i < end && prefix[i] != close; ++i) {
            const char ch = prefix[i];
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                (ch >= '0' && ch <= '9') || ch == '.' || ch == '_' || ch == '-' || ch == '/') continue;
            return;
        }
        if (i == body || i == end) return;
        ++i;
        while (i < end && (prefix[i] == ' ' || prefix[i] == '\t')) ++i;
        if (i != end) return;
        result.ends.push_back(prefix.size());
        if (result.ends.size() >= 64) return;
    }
}

struct Group {
    std::vector<size_t> rows;
    std::string prefix;
    uint64_t largest = 0;
    void intersect(const Leading& leading) {
        size_t end = 0;
        for (auto next : leading.ends) {
            if (!rows.empty() && (next > prefix.size() ||
                                  prefix.compare(end, next-end, leading.text.data()+end, next-end) != 0)) break;
            end = next;
        }
        if (rows.empty()) prefix = leading.text.substr(0, end);
        else prefix.resize(end);
    }
};


// Results are private until the parent verifies the group. A failed
// action cannot leave earlier outputs behind as accepted observations.
struct RowOutputs {
    NativeLinkTransactionFile object, dependencies, diagnostics, analysis, delta;
    std::string final_object;
    void prepare(const std::string& stem, bool syntax_only) {
        std::string error;
        if (!delta.prepare(stem + ".inputs", error)) throw InvocationError(error);
        if (syntax_only) {
            if (!analysis.prepare(stem + ".analysis.json", error)) throw InvocationError(error);
        } else {
            final_object = stem + ".o";
            if (!object.prepare(final_object, error) ||
                !dependencies.prepare(stem + ".deps.json", error) ||
                !diagnostics.prepare(stem + ".diagnostics.json", error)) throw InvocationError(error);
        }
    }
    void publish(bool syntax_only) {
        std::string error;
        if (syntax_only ? !analysis.publish(error) :
                (!object.publish(error) || !dependencies.publish(error) || !diagnostics.publish(error)))
            throw InvocationError(error);
    }
    void commit(bool syntax_only) {
        if (syntax_only) analysis.commit();
        else {
            object.commit();
            dependencies.commit();
            diagnostics.commit();
        }
    }
};

struct Finished {};
struct Retry {};

// Each action gets a separate address space including the original pending
// lexer and parser lookahead. No macros, overload sets, lookup failures or
// demands from a suffix can flow back into the parent or another action.
struct Run {
    Invocation& invocation;
    NativeBatchInputs observations;
    std::vector<Input> sources;
    std::vector<std::unique_ptr<RowOutputs>> outputs;
    Group* group = nullptr;
    PreparedHeaderUnit* prepared = nullptr;
    size_t selected = 0;
    size_t checkpoints = 0, continuations = 0, separate = 0, declarations = 0;
    bool child = false, ok = true;

    explicit Run(Invocation& v) : invocation(v) {
        sources.swap(v.inputs);
        v.inputs.push_back(sources.front());
    }

    int action(size_t index, PreparedHeaderUnit* ready) {
        auto& v = invocation;
        v.inputs.front() = sources[index];
        v.prepared_header = ready;
        auto& row = *outputs[index];
        v.batch_delta = row.delta.stage();
        if (v.syntax_only) {
            v.analysis_facts_output = row.analysis.stage();
            return analyze_native_observations(v);
        }
        v.batch_object = row.final_object;
        v.output = row.object.stage();
        v.dependency_facts_output = row.dependencies.stage();
        v.diagnostic_facts_output = row.diagnostics.stage();
        return compile_native_reports(v, false);
    }

    void independent(size_t row) {
        const auto pid = spawn();
        if (!pid) {
            // Never let a worker unwind through the parent's transactions.
            try {
                done(action(row, nullptr));
            } catch (const std::exception& e) {
                std::cerr << "ERROR: " << e.what() << '\n';
            } catch (...) {}
            done(EXIT_FAILURE);
        }
        ++separate;
        if (collect(pid) != 0 || !observations.include_delta(outputs[row]->delta.stage(), sources[row].name)) ok = false;
    }

    static void checkpoint(void* context, Preprocessor& pp, uint32_t included_at) {
        auto& run = *static_cast<Run*>(context);
        auto& state = *run.prepared;
        const auto& prefix = run.group->prefix;
        const auto start = prefix.rfind('\n', prefix.size() - 2);
        if (start != std::string::npos && included_at <= start) {
            pp.observe_first_header(&checkpoint, context);
            return;
        }
        auto list = state.unit.complete_prefix();
        if (list.empty() || !state.diagnostics.complete() || !state.diagnostics.diagnostics.empty() ||
            !pp.resume_first_header(state.inputs.source, prefix)) throw Retry{};
        state.graph.names.reserve(state.unit.counters().bindings);
        state.analyzer.begin_prefix(list);
        state.declarations = list.size;
        state.prefix = state.inputs.counts();
        ++run.checkpoints;
        run.declarations += list.size;
        for (auto row : run.group->rows) {
            const auto pid = spawn();
            if (!pid) {
                run.child = true;
                run.selected = row;
                const auto& path = run.sources[row].name;
                if (!pp.resume_first_header(path, prefix)) done(75);
                state.inputs.source = path;
                state.diagnostics.source = path;
                return;
            }
            int rc = collect(pid);
            if (rc == 75) run.independent(row);
            else {
                if (rc != 0 || !run.observations.include_delta(run.outputs[row]->delta.stage(),
                                                                run.sources[row].name)) run.ok = false;
                ++run.continuations;
            }
        }
        if (!run.observations.include_prefix(state.inputs)) run.ok = false;
        // Do not consume the leader's suffix again in the parent.
        throw Finished{};
    }


    void execute(Group& items) {
        group = &items;
        if (items.rows.size() > 1 && !items.prefix.empty()) {
            const auto& first = sources[items.rows.front()];
            try {
                const bool host = invocation.syntax_only ||
                    object_eh_model(invocation, "row.o") == native::EhModel::Host;
                PreparedHeaderUnit state(invocation, invocation.source_preprocessor(first), first.name, host);
                prepared = &state;
                state.unit.observe_first_header(&checkpoint, this);
                bool parsed = state.unit.parse();
                if (child) {
                    if (!parsed || !state.inputs.complete) done(75);
                    done(action(selected, &state));
                }
            } catch (const Finished&) {
                return;
            } catch (const Retry&) {
                // A translation-unit-dependent preamble cannot be shared.
            } catch (const sema::SemanticError&) {
                // Let the normal path publish diagnostics for each input.
            } catch (const std::exception& e) {
                if (child) {
                    std::cerr << "ERROR: " << e.what() << '\n';
                    done(EXIT_FAILURE);
                }
            } catch (...) {
                if (child) done(EXIT_FAILURE);
                throw;
            }
            if (child) done(75);
        }
        for (auto row : items.rows) independent(row);
    }

    int run() {
        auto& v = invocation;
        std::map<std::string,Group> groups;
        std::error_code ec;
        for (size_t i = 0; i < sources.size(); ++i) {
            const auto& input = sources[i];
            const auto& name = input.name;
            if (input.kind != Input::Kind::Source || input.inferred_c ||
                !batch_path(name) ||
                (!ends_with(name,".cpp") && !ends_with(name,".cc") && !ends_with(name,".cxx")) ||
                !std::filesystem::is_regular_file(name, ec) || ec)
                throw InvocationError("header batch requires ordinary absolute C++ source paths");
            auto size = std::filesystem::file_size(name, ec);
            if (ec) throw InvocationError("cannot read header batch source size");
            Leading leading;
            leading_includes(name, leading);
            const auto first = leading.ends.empty() ? std::string{} : leading.text.substr(0, leading.ends.front());
            auto& g = groups[name.substr(0,name.rfind('/')) + "\n" + first];
            g.intersect(leading);
            g.rows.push_back(i);
            if (g.largest < size) {
                g.largest = size;
                if (g.rows.size() > 1) std::swap(g.rows.front(), g.rows.back());
            }
        }
        if (!batch_path(v.header_batch) ||
            !std::filesystem::create_directory(v.header_batch, ec) || ec)
            throw InvocationError("header batch requires a fresh absolute output directory");
        for (size_t index = 0; index < sources.size(); ++index) {
            outputs.push_back(std::make_unique<RowOutputs>());
            outputs.back()->prepare(v.header_batch + "/" + std::to_string(index), v.syntax_only);
        }
        for (auto& entry : groups) execute(entry.second);
        if (!ok || continuations + separate != sources.size()) return EXIT_FAILURE;
        NativeLinkTransactionFile receipt;
        std::string error;
        if (!receipt.prepare(v.header_batch + "/batch.json", error)) throw InvocationError(error);
        std::ofstream out(receipt.stage(), std::ios::binary);
        out << "{\"schema\":\"cxc.native-header-batch.v1\",\"reusable\":false,\"analysis\":"
            << (v.syntax_only ? "true" : "false") << ",\"actions\":" << sources.size()
            << ",\"checkpoints\":" << checkpoints << ",\"continuations\":" << continuations
            << ",\"independent\":" << separate << ",\"prefixDeclarations\":" << declarations << "}\n";
        out.close();
        if (!observations.current()) {
            std::cerr << "ERROR: header batch inputs changed before publication\n";
            return EXIT_FAILURE;
        }
        for (auto& row : outputs) row->publish(v.syntax_only);
        if (!out || !receipt.publish(error)) throw InvocationError("cannot publish batch receipt");
        receipt.commit();
        for (auto& row : outputs) row->commit(v.syntax_only);
        return EXIT_SUCCESS;
    }
};
#endif
} // namespace header_batch


int run_native_header_batch(Invocation& v)
{
#if !__STDC_HOSTED__ || defined(__linux__) || defined(__APPLE__)
    if (v.inputs.empty() || v.inputs.size() > 256 || !v.output.empty() ||
        v.header_stats || v.function_census || v.ordinary_module ||
        !v.module_bmi.empty() || !v.module_facts.empty() || !v.module_import_facts.empty() ||
        !v.module_imports.empty() || !v.module_provider.empty() || v.provisional_runtime ||
        !v.analysis_facts_output.empty() || !v.include_trace_output.empty() ||
        !v.compile_facts_output.empty() || !v.diagnostic_facts_output.empty() ||
        !v.dependency_facts_output.empty() || !v.typed_facts_output.empty() ||
        !v.shared_inputs.libraries.empty() || !v.shared_inputs.runtime_path.empty() ||
        !v.host_link.internal || v.native_sdk.root.empty() || v.c_environment != CEnvironment::Freestanding ||
        v.dependencies.mode != MakeDependencies::Mode::None)
        throw InvocationError("header batch needs one ordinary installed SDK action with implicit per-source outputs");
    header_batch::Run run(v);
    validate_native_observation(v);
    return run.run();
#else
    (void)v;
    throw InvocationError("native header batches require process isolation");
#endif
}
