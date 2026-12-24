// SPDX-License-Identifier: Apache-2.0
#include "../cxc_interpret_input_plan.h"
#include <algorithm>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <sstream>
#include <string>
#include <vector>

using cxc::interpretation::InputPlan;
using cxc::interpretation::plan_interpret_inputs;
using cxc::interpretation::write_input_plan;
typedef std::vector<std::string> Args;

static InputPlan make_plan(const Args& rest) {
    Args frontend = {"cxc", "-std=c++23", "-D__CXC__=100"};
    frontend.insert(frontend.end(), rest.begin(), rest.end());
    frontend.push_back("-fno-lowir-passes");
    return plan_interpret_inputs(frontend, rest, 3, "private temp");
}

static bool contains(const Args& args, const std::string& value) {
    return std::find(args.begin(), args.end(), value) != args.end();
}

int main() {
    {
        const Args rest = {"-I", "include.cpp", "-D", "NAME=1", "-include", "config.cpp", "first.cpp", "-U", "OLD", "second.cpp", "-O2"};
        const InputPlan plan = make_plan(rest);
        assert(plan.supported() && plan.files.size() == 2);
        assert(plan.language == "c++");
        assert(plan.files[0].source == "first.cpp" && plan.files[1].source == "second.cpp");
        assert(plan.files[0].lowir == "private temp/program-0.lowir");
        assert(plan.files[1].lowir == "private temp/program-1.lowir");
        for (std::size_t i = 0; i < plan.files.size(); ++i) {
            const Args& argv = plan.files[i].argv;
            assert(contains(argv, "include.cpp") && contains(argv, "config.cpp") && contains(argv, "NAME=1"));
            assert(contains(argv, "-U") && contains(argv, "OLD") && contains(argv, "-O2"));
            assert(contains(argv, "-std=c++23") && contains(argv, "-fno-lowir-passes"));
            assert(contains(argv, plan.files[i].source));
            assert(!contains(argv, plan.files[1 - i].source));
            assert(argv[argv.size() - 3] == "--emit-lowir" && argv[argv.size() - 2] == "-o");
            assert(argv.back() == plan.files[i].lowir);
        }
        std::ostringstream text;
        write_input_plan(text, plan);
        assert(text.str().find("Source: first.cpp\nLowIR: private temp/program-0.lowir\n") != std::string::npos);
        assert(text.str().find("Source: second.cpp\nLowIR: private temp/program-1.lowir\n") != std::string::npos);
        assert(text.str().find("\"--emit-lowir\"\n") != std::string::npos);
    }
    {
        InputPlan plan = make_plan({"-x", "c", "first.input", "second.input"});
        assert(plan.supported() && plan.files.size() == 2);
        assert(plan.language == "c");
        assert(contains(plan.files[1].argv, "-x") && contains(plan.files[1].argv, "c"));
        assert(make_plan({"a.c", "b.c"}).supported());
        assert(make_plan({"-xc++", "a", "b"}).supported());
        assert(make_plan({"--language=c++", "a", "b"}).supported());
        auto modules=make_plan({"main.cpp", "math.cppm", "math.ixx", "partition.mpp", "impl.cxxm"});
        assert(modules.supported() && modules.files.size()==5 && modules.language=="c++");
    }
    {
        const Args cases[] = {
            {"a.c", "b.cpp"}, {"a.cpp", "a.cpp"}, {"-x", "c", "a.c", "-x", "c++", "b.cpp"},
            {"a.cpp", "-xc++", "b.cpp"}, {"-x", "objective-c", "a"},
            {"a.cpp", "unknown"}, {"-I"}, {"-x"}, {"@options.rsp"},
            {"a.cpp", "-"}, {"a.cpp", "--", "b.cpp"}, {"a.cpp", "-o", "out"},
            {"a.cpp", "-lfoo"}, {"a.cpp", "--target=wasm"}, {"a.cpp", "-Xlinker", "foo"},
            {"a.cpp", "-fmodules"}, {"a.cpp", "-fmodule-mapper=map"},
            {"a.cpp", "-fmodule-file=std=bmi"}, {"a.cpp", "--precompile"}, {}
        };
        for (const auto& args : cases) {
            const InputPlan plan = make_plan(args);
            assert(!plan.supported() && !plan.error.empty() && plan.files.empty());
            std::ostringstream text;
            write_input_plan(text, plan);
            assert(text.str().find("Unsupported input plan: ") == 0);
        }
    }
    {
        const Args frontend = {"cxc", "a.cpp"};
        assert(!plan_interpret_inputs(frontend, {"b.cpp"}, 1, "tmp").supported());
        assert(!plan_interpret_inputs(frontend, {"a.cpp"}, 2, "tmp").supported());
        assert(!plan_interpret_inputs(frontend, {"a.cpp"}, 1, "").supported());
        InputPlan plan = make_plan({"-D", "a.cpp", "real.cpp"});
        assert(plan.supported() && plan.files.size() == 1 && plan.files[0].source == "real.cpp");
    }
    {
        Args sources;
        for (unsigned n=0;n<256;++n) sources.push_back("unit-"+std::to_string(n)+".cpp");
        auto plan=make_plan(sources);
        assert(plan.supported() && plan.files.size()==256);
        assert(plan.files.back().lowir=="private temp/program-255.lowir");
        sources.push_back("overflow.cpp");
        plan=make_plan(sources);
        assert(!plan.supported() && plan.files.empty() && plan.error.find("256")!=std::string::npos);
    }
    return 0;
}
