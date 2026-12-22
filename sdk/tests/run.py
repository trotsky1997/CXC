#!/usr/bin/env python3
"""Compile the CXC dialect and driver fixtures in an isolated directory per case."""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time


def require(cond, message):
    if not cond:
        raise RuntimeError(message)


ROOT = Path(__file__).resolve().parent
WINDOWS = os.name == 'nt'
EXE = 'program.exe' if WINDOWS else 'program'
CRASH = re.compile(r"internal compiler error|segmentation fault|(?<!static )assertion .*failed|"
                   r"unhandled exception|stack dump|please submit a full bug report|"
                   r"access violation|fatal program error|terminate called", re.I)


class Case:
    def __init__(self, folder, options):
        self.folder = folder
        self.cx = options.cxc
        self.opt = options.opt
        self.commands = []
        self.observations = {}
        self.env = os.environ.copy()
        self.env.update(LC_ALL="C", LANG="C", GCC_COLORS="",
                        TEMP=str(folder), TMP=str(folder), TMPDIR=str(folder))
        self.env["PATH"] = str(self.cx.parent) + os.pathsep + self.env.get("PATH", "")
        if not WINDOWS:
            self.env["LD_LIBRARY_PATH"] = str(self.cx.parent.parent / 'lib64') + (
                os.pathsep + self.env["LD_LIBRARY_PATH"] if self.env.get("LD_LIBRARY_PATH") else "")

    def invoke(self, args, *, rejected=False, program=False, pattern=None, diagnostics=None):
        name = self.folder / EXE if program else self.cx
        self.commands.append([name.name, *args])
        p = subprocess.run([name, *args], cwd=self.folder, env=self.env,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                           stdin=subprocess.DEVNULL, encoding='utf-8', errors='replace',
                           timeout=15 if program else 120)
        output = (p.stderr + p.stdout).strip()
        short = output.replace(str(self.folder), '<case>').replace(str(self.cx.parent.parent), '<sdk>')
        if CRASH.search(output) or p.returncode < 0 or p.returncode > 3:
            raise RuntimeError(f"unexpected termination {p.returncode} {short[:1600]}")
        if rejected:
            require(p.returncode != 0, "accepted an ill-formed input")
            require(output and not re.search(r"unrecognized command-line option|unknown argument|"
                                             r"no such file or directory|cannot execute|"
                                             r"cannot find -l|undefined reference", output, re.I),
                    f"unrelated error {short[:1200]}")
        else:
            require(p.returncode == 0, f"exit {p.returncode} {short[:1800]}")
        if pattern:
            require(re.search(pattern, output, re.I), f"missing {pattern} in {short[:500]}")
        if diagnostics:
            primary = [line.split(": error: ", 1)[1] for line in output.splitlines() if ": error: " in line]
            require(rejected and p.returncode == 1 and primary and
                    all(all(s in line for s in diagnostics) for line in primary),
                    f"expected {diagnostics} in the primary error, got {short[:800]}")
        return p.stdout

    def native_elf(self):
        file = self.folder / EXE
        require(file.is_file() and file.read_bytes()[:4] == b"\x7fELF", "not an ELF executable")
        if not WINDOWS:
            self.invoke([], program=True)

    def fixture(self, table, backend):
        src = ROOT / table["file"]
        shutil.copyfile(src, self.folder / src.name)
        (self.folder / "blob.bin").write_bytes(bytes(range(4)))
        args = ["--backend=" + backend, "-std=c++29", self.opt]
        if backend == "gcc":
            options = table.get("options", [])
            require(set(options) <= {"-pthread", "-Werror=deprecated-declarations",
                                     "-fcontract-evaluation-semantic=ignore"}, "unknown fixture option")
            args += ["--experimental", "-pedantic-errors", *options]
            if "-fcontract-evaluation-semantic=ignore" not in options:
                args.append("-fcontract-evaluation-semantic=enforce")
        if table["outcome"] == "run":
            if backend == "native":
                args += ["--internal-link"]
            args += [src.name, "-o", EXE]
            self.invoke(args)
            if backend == "native":
                self.native_elf()
            else:
                self.invoke([], program=True)
        else:
            reject = table["outcome"] == "reject"
            reason = ("contract predicate is false" if "fail_const" in src.name
                      or "bad_virt_constexpr" in src.name else None)
            self.invoke(args + ["-c", src.name, "-o", "obj.o"], rejected=reject, pattern=reason,
                        diagnostics=table.get("diagnostics"))
            if not reject:
                require((self.folder / "obj.o").is_file(), "missing object")

    def check_imports(self, *, sync=False):
        inspector = self.cx.parent / ("objdump.exe" if WINDOWS else "objdump")
        tool = str(inspector) if inspector.is_file() else shutil.which("objdump")
        require(bool(tool), "objdump is needed for freestanding import checks")
        imports = subprocess.check_output([tool, "-p", EXE], cwd=self.folder, env=self.env,
                                          timeout=15, text=True, errors="replace")
        if WINDOWS:
            dlls = re.findall(r"DLL Name:\s*(\S+)", imports.lower(), re.I)
            expected = ["kernel32.dll"]
            if sync:
                expected.append("api-ms-win-core-synch-l1-2-0.dll")
                require("WaitOnAddress" in imports and "WakeByAddressSingle" in imports,
                        "missing native wait/notify")
            require(sorted(dlls) == sorted(expected) and "ExitProcess" in imports,
                    "unexpected PE imports " + str(dlls))
        else:
            require("NEEDED" not in imports and "INTERP" not in imports, "has ELF dependencies")

    def special(self, task):
        for src in (ROOT / "special").iterdir():
            if src.is_file():
                shutil.copyfile(src, self.folder / src.name)
        if task == 'version':
            plan = json.loads(self.invoke(["--version", "--json"]))
            require(plan["schema"] == "cxc.driver.v1" and plan["driver"] == "cxc", "wrong driver")
            require(Path(plan["executable"]).samefile(self.cx), "unexpected executable")
            require(plan["inProcess"] and plan["standard"] == "c++23", "wrong default")
        elif task in ("cpp2-inventory", "cpp2-forwarding"):
            script = "cpp2_component.py" if task == "cpp2-inventory" else "cpp2_forwarding.py"
            output = self.folder / "cpp2.json"
            flag = "--prefix" if task == "cpp2-inventory" else "--cxc"
            selected = self.cx.parent.parent if task == "cpp2-inventory" else self.cx
            command = [sys.executable, "-I", ROOT / script, flag, selected, "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env, capture_output=True, timeout=240)
            require(result.returncode == 0, "built-in Cpp2 regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["passed"] == report["total"] > 0, "incomplete built-in Cpp2 checks")
            self.observations["checks"] = report["total"]
        elif task == "expected-span-reborrow":
            output = self.folder / "expected-span-reborrow.json"
            command = [sys.executable, "-I", ROOT / "expected_span_reborrow.py",
                       "--cxc", self.cx, "--work", self.folder / "expected-span-reborrow",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=240)
            require(result.returncode == 0, "expected-span reborrow checks failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and report["negativeProgramsExecuted"] == 0,
                    "incomplete expected-span reborrow checks")
            self.observations["compileCalls"] = report["compileCalls"]
            self.observations["runtimeCalls"] = report["runtimeCalls"]
        elif task == "strict-reborrow":
            output = self.folder / "strict-reborrow.json"
            command = [sys.executable, "-I", ROOT / "strict_reborrow.py",
                       "--cxc", self.cx, "--work", self.folder / "strict-reborrow",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=240)
            require(result.returncode == 0, "direct-span reborrow regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and report["complete"] and report["negativeProgramsExecuted"] == 0,
                    "incomplete direct-span reborrow checks")
            self.observations["compileCalls"] = report["compileCalls"]
            self.observations["runtimeCalls"] = report["runtimeCalls"]
        elif task == "portable-scalar-queries":
            output = self.folder / "portable-scalar-queries.json"
            command = [sys.executable, "-I", ROOT / "portable_scalar_queries.py",
                       "--cxc", self.cx, "--work", self.folder / "portable-scalar-queries",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=240)
            require(result.returncode == 0, "scalar-query regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and report["negativeProgramsExecuted"] == 0,
                    "incomplete scalar-query checks")
            self.observations["compileCalls"] = report["compileCalls"]
            self.observations["runtimeCalls"] = report["runtimeCalls"]
        elif task == "portable-member-indices":
            output = self.folder / "portable-member-indices.json"
            command = [sys.executable, "-I", ROOT / "portable_member_indices.py",
                       "--cxc", self.cx, "--work", self.folder / "portable-member-indices",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=240)
            require(result.returncode == 0, "member-index regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and report["negativeProgramsExecuted"] == 0,
                    "incomplete member-index checks")
            self.observations["compileCalls"] = report["compileCalls"]
            self.observations["runtimeCalls"] = report["runtimeCalls"]
        elif task == "portable-minimum-views":
            output = self.folder / "portable-minimum-views.json"
            command = [sys.executable, "-I", ROOT / "portable_minimum_views.py",
                       "--cxc", self.cx, "--work", self.folder / "portable-minimum-views",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=240)
            require(result.returncode == 0, "minimum-view regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and report["negativeProgramsExecuted"] == 0,
                    "incomplete minimum-view checks")
            self.observations["compileCalls"] = report["compileCalls"]
            self.observations["runtimeCalls"] = report["runtimeCalls"]
        elif task == "portable-member-views":
            output = self.folder / "portable-member-views.json"
            command = [sys.executable, "-I", ROOT / "portable_member_views.py",
                       "--cxc", self.cx, "--work", self.folder / "portable-member-views",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=240)
            require(result.returncode == 0, "member-view regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and report["negativeProgramsExecuted"] == 0,
                    "incomplete member-view checks")
            self.observations["compileCalls"] = report["compileCalls"]
            self.observations["runtimeCalls"] = report["runtimeCalls"]
        elif task == "portable-guarded-views":
            output = self.folder / "portable-guarded-views.json"
            command = [sys.executable, "-I", ROOT / "portable_guarded_views.py",
                       "--cxc", self.cx, "--work", self.folder / "portable-guarded-views",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=240)
            require(result.returncode == 0, "guarded-view regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and report["negativeProgramsExecuted"] == 0,
                    "incomplete guarded-view checks")
            self.observations["compileCalls"] = report["compileCalls"]
            self.observations["runtimeCalls"] = report["runtimeCalls"]
        elif task == "module-local-static":
            output = self.folder / "module-local-static.json"
            command = [sys.executable, "-I", ROOT / "module_local_static.py",
                       "--cxc", self.cx, "--work", self.folder / "module-local-static",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=180)
            require(result.returncode == 0, "imported local-static linkage regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and len(report["groups"]) == 6,
                    "incomplete imported local-static checks")
            self.observations["checks"] = len(report["records"])
        elif task == "module-header-merge":
            output = self.folder / "module-header-merge.json"
            command = [sys.executable, "-I", ROOT / "module_header_merge.py",
                       "--cxc", self.cx, "--work", self.folder / "module-header-merge",
                       "--json", output]
            self.commands.append(list(map(str, command)))
            result = subprocess.run(command, cwd=self.folder, env=self.env,
                                    capture_output=True, timeout=600)
            require(result.returncode == 0, "module/header identity regression failed: " +
                    (result.stdout + result.stderr)[-1800:].decode(errors="replace"))
            report = json.loads(output.read_bytes())
            require(report["ok"] and report["passed"] == report["total"] > 0,
                    "incomplete module/header checks")
            self.observations["checks"] = report["total"]
        elif task == 'invalid':
            for invalid in ["--backend=missing", "--experimental=absent", "-std=", "--runtime=typo"]:
                err = json.loads(self.invoke([invalid, "--print-plan", "--json"], rejected=True))
                require(err["schema"] == "cxc.error.v1" and err["error"], "missing driver diagnostic")
        elif task == "relocated-sysroot":
            # Exercise the installed driver path independently of CX and the working directory.
            root = self.folder / "private tree" / "sdk"
            driver = root / "usr/lib/cx/lib/cxc/bin/cxc"
            driver.parent.mkdir(parents=True)
            shutil.copy2(self.cx, driver)
            self.cx = driver
            cmd = ["--print-plan", "--json", "bare.cpp"]
            bad = json.loads(self.invoke(cmd, rejected=True))
            require("incomplete CX application sysroot" in bad["error"], "unbounded system search")
            for name in ("usr/include/stdint.h", "usr/lib/Scrt1.o"):
                p = root / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.touch()
            for flags, expected in (([], ["--sysroot=" + str(root)]),
                                    (["--sysroot=/other"], ["--sysroot=/other"]),
                                    (["--backend=native"], [])):
                plan = json.loads(self.invoke([*flags, *cmd]))
                require([x for x in plan["argv"] if x.startswith("--sysroot=")] == expected,
                        "wrong system include and link root")
                if not flags:
                    require("-static-libstdc++" in plan["argv"], "relocation lost the default C++ runtime")
        elif task == 'views':
            for mode in ["ast", "semantics", "types", "lowir"]:
                args = ["--emit-" + mode, "-std=c++29", "bare.cpp", "-o", mode + ".txt"]
                data = json.loads(self.invoke(["--json", "--print-plan", *args]))
                require(data["backend"] == "native" and not data["experimental"], "wrong backend")
                self.invoke(args)
                require((self.folder / (mode + ".txt")).stat().st_size > 0, "empty " + mode)
        elif task == "iso-identifiers":
            # ISO modes must enforce [lex.name] without -Werror or -pedantic.
            for std in (23, 26, 29):
                flags = ["-std=c++" + str(std), "-Wno-normalized", "-fsyntax-only"]
                for case, diagnostic in [("bad_math_start", "at the start of an identifier"),
                                         ("bad_id_nfc", "is not in NFC"),
                                         ("bad_id_xid", "is not valid in an identifier")]:
                    src = ROOT / "common" / (case + ".cpp")
                    self.invoke([*flags, str(src)], rejected=True, diagnostics=[diagnostic])
                self.invoke([*flags, str(ROOT / "common/math_identifiers.cpp")])
            for std in ("gnu++29", "c++20"):
                self.invoke(["-std=" + std, "-Wno-normalized", "-fsyntax-only",
                             str(ROOT / "common/bad_math_start.cpp")])
        elif task == "host-default":
            self.invoke(["strict.cpp", "-o", EXE])
            self.invoke([], program=True)
            plan = json.loads(self.invoke(["--experimental", "--print-plan", "--json", "bare.cpp"]))
            require(plan["backend"] == "gcc" and plan["standard"] == "c++29", "draft defaults")
            require("-freflection" in plan["argv"] and "-fcontracts" in plan["argv"], "feature flags")
        elif task == "host-extension-plan":
            for flags, count in [([], 1), (["-lstdc++exp"], 1), (["-c"], 0), (["-nodefaultlibs"], 0),
                                 (["-nostdlib"], 0), (["--runtime=freestanding"], 0),
                                 (["-x", "c"], 0), (["-r"], 0), (["--sysroot=somewhere"], 0)]:
                plan = json.loads(self.invoke(["--print-plan", "--json", *flags, "strict.cpp"]))
                require(plan["argv"].count("-lstdc++exp") == count, f"bad extension link for {flags}")
            plan = json.loads(self.invoke(["--print-plan", "--json", "strict.cpp"]))
            require(plan["argv"].index("-lstdc++exp") > plan["argv"].index("strict.cpp"), "wrong library order")
        elif task == "freestanding":
            self.invoke(["-std=c++29", self.opt, "free.cpp", "-o", EXE])
            self.invoke([], program=True)
            args = ["-std=c++29", "--runtime=freestanding", self.opt,
                    "-Wl,-e,cx_entry", "free.cpp", "-o", EXE]
            if WINDOWS:
                args += ["-lkernel32"]
            plan = json.loads(self.invoke(["--print-plan", "--json", *args]))
            require(plan["runtime"] == "freestanding" and "-nostdlib" in plan["argv"]
                    and "-lcxlibc" in plan["argv"], "freestanding runtime plan")
            self.invoke(args)
            self.invoke([], program=True)
            self.check_imports()
        elif task.startswith("cxlib-charconv-"):
            args = ["-std=c++" + task[-2:], self.opt, "-Wall", "-Wextra", "-Werror", "charconv.cpp", "-o", EXE]
            self.invoke(args)
            reference = self.invoke([], program=True)
            self.invoke(["--runtime=freestanding", *args])
            actual = self.invoke([], program=True)
            self.check_imports()
            require(len(actual.splitlines()) == 1066, "truncated floating-point output")
            if actual != reference:
                for i, (x, y) in enumerate(zip(reference.splitlines(), actual.splitlines()), 1):
                    require(x == y, f"charconv row {i}: {x[:160]!r} vs {y[:160]!r}")
                raise RuntimeError("charconv output length or line ending mismatch")
        elif task == "cxlib-standard-headers":
            args = ["-std=c++23", "--runtime=freestanding", self.opt, "-Werror"]
            plan = json.loads(self.invoke(["--print-plan", "--json", *args, "cxlib_headers.cpp"]))
            def overlay(info):
                return any(arg.replace("\\", "/").endswith("/cxlib") for arg in info["argv"])
            require(overlay(plan), "missing standard header overlay")
            for flag in ("-nostdinc", "-nostdinc++"):
                info = json.loads(self.invoke(["--print-plan", "--json", *args, flag, "cxlib_headers.cpp"]))
                require(not overlay(info), flag + " should also suppress the cxlib++ header path")
            hosted = json.loads(self.invoke(["--print-plan", "--json", "cxlib_headers.cpp"]))
            require(not overlay(hosted), "hosted header path changed")
            if WINDOWS:
                # The driver must find binutils and frontend DLLs by location.
                # Do not put the CXC binary directory on PATH for this process.
                self.env["PATH"] = os.path.join(os.environ["SystemRoot"], "System32")
            self.invoke([*args, "cxlib_headers.cpp", "-o", EXE])
            require(self.invoke([], program=True) == "Hello, cx! 0x2a 4\n", "standard headers")
            self.check_imports()
        elif task in ("cxlib-23", "cxlib-29", "cxlib-headers"):
            inc = self.cx.parents[1] / "include/c++/17.0.0/cx"
            common = ["--runtime=freestanding", self.opt, "-Werror"]
            if task == "cxlib-headers":
                self.invoke([*common, "-std=c++23", "-DCX_USE_HEADERS", "cxlib.cpp", "-o", EXE])
            else:
                common += ["-fmodules", "-std=c++" + task[-2:]]
                self.invoke([*common, "-x", "c++", "-c", str(inc / "std.cppm"), "-o", "std.o"])
                self.invoke([*common, "cxlib.cpp", "std.o", "-o", EXE])
            expected = ("Hello, cx!\n! +2 0X000F 120 -9223372036854775808 18446744073709551615\n"
                        + "x" * 1027 + "\n")
            output = self.invoke([], program=True)
            require(output == expected, f"formatting mismatch {output[:100]!r}")
            self.check_imports()
            if task == "cxlib-23":
                for bad in ['"{"', '"}"', '"{}"', '"{0} {}", 3', '"{:s}", 3', '"{:q}", 3',
                            '"{1}", 3', '"{0:08x}", "text"', '"{:99999999999999}", 3',
                            '"{:.}", 3.0', '"{:.3d}", 3', '"{:f}", "cx"', '"{:x}", 3.0',
                            '"{0:{}}", 3, 5', '"{:{1}}", 3, 5', '"{:{}}", 3, true', '"{:.{}}", 3.0, "x"',
                            '"{:.{2}}", 3.0, 1', '"{:.99999999999999}", 3.0', '"{:p}", 42']:
                    src = "import std;\nint main(){ std::println(" + bad + "); return 0; }\n"
                    (self.folder / "bad.cpp").write_text(src, encoding="utf-8")
                    self.invoke([*common, "-c", "bad.cpp"], rejected=True,
                                pattern="constant expression|constant evaluation")
        elif task == "cxlib-guards":
            args = ["-std=c++23", "--runtime=freestanding", self.opt]
            for body in (
                "return *v.end();",
                "return *(v.begin()-1);",
                "return v[3];",
                "auto i=v.begin(); v.reserve(32); return *i;",
                "auto i=v.begin()+1; v.erase(v.begin()); return *i;",
                "auto i=v.end(); v.push_back(4); return *i;",
                "auto i=v.begin(); v.clear(); return *i;",
                "auto i=v.begin(); {auto tmp=std::move(v);} return *i;",
                "auto i=v.begin(); v.insert(v.end(), 8, 1); return *i;",
                "v.reserve(8); auto i=v.begin()+1; v.insert(i, 2); return *i;",
                "v.reserve(8); auto i=v.begin()+2; v.emplace(v.begin()+1, 2); return *i;",
                "auto i=v.begin(); v.assign({1,2,3}); return *i;",
                "auto i=v.begin(); v=std::vector<int>{4}; return *i;",
                "std::vector<int> a,b; a.insert(b.end(),2); return a.back();",
                "auto i=v.end(); v.insert(v.begin(), 3); return i==v.end();",
                "std::shared_ptr<int> p; return *p;",
                "auto p=std::make_shared<int[]>(2); return p[2];",
                "std::weak_ptr<int> w; auto p=std::shared_ptr<int>(w); return *p;",
                "std::string s; return s.at(0);",
                "std::string s; s.erase(s.end()); return 0;",
                "std::string s; s.resize_and_overwrite(1,[](char*,auto){return 2;}); return 0;",
            ):
                source = ("#include <cx/std.hpp>\nconstexpr int f(){std::vector<int> v{1,2,3};"
                          + body + "}\nconstexpr int result=f();\n")
                (self.folder / "guard.cpp").write_text(source, encoding="utf-8")
                self.invoke([*args, "-fsyntax-only", "guard.cpp"], rejected=True,
                            pattern="constant expression|constant evaluation")
        elif task == "extensions":
            root = self.cx.parents[1] / "include/c++/17.0.0/cx"
            common = ["-std=c++29", self.opt, "-pthread", "-fmodules"]
            libs = ["-lws2_32"] if WINDOWS else []
            objects = []
            for name in ["async", "testing", "net", "http", "json", "process"]:
                obj = name + ".o"
                self.invoke([*common, "-x", "c++", "-c", str(root / (name + ".cppm")), "-o", obj])
                objects.append(obj)
            self.invoke([*common, "extensions.cpp", *objects, *libs, "-o", EXE])
            self.invoke([], program=True)
        elif task == "extension-headers":
            libs = ["-lws2_32"] if WINDOWS else []
            self.invoke(["-std=c++23", self.opt, "-pthread", "-DCX_USE_HEADERS", "extensions.cpp",
                         *libs, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-coordination-guards":
            standalone = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            self.invoke([*standalone, "-c", "barrier_throwing.cpp", "-o", "bad.o"],
                        rejected=True, pattern="barrier completion must be callable without throwing")
            self.invoke([*standalone, "--strict", "coordination_strict.cpp", "-o", EXE])
            self.check_imports(sync=True)
            self.invoke([], program=True)
            self.invoke([*standalone, "coordination_guards.cpp", "-o", EXE])
            self.check_imports(sync=True)
            for operation in ("negative", "large", "underflow", "overflow", "barrier", "zero",
                              "surplus", "drop", "foreign", "moved", "reused"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        f"invalid synchronization operation accepted on {operation}")
        elif task == "cxlib-condition-guards":
            self.invoke(["--runtime=freestanding", "-std=c++23", self.opt, "-Werror",
                         "condition_guards.cpp", "-o", EXE])
            self.check_imports(sync=True)
            for operation in ("wait", "exit", "mismatch", "timed"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        f"condition variable accepted invalid lock on {operation}")
        elif task in ("cxlib-owners-thread", "cxcrt-thread-tls", "cxlib-thread-api",
                      "cxlib-thread-module-23", "cxlib-thread-module-29",
                      "cxlib-condition-23", "cxlib-condition-29",
                      "cxlib-condition-module-23", "cxlib-condition-module-29"):
            std = task[-2:] if task[-2:].isdigit() else "29"
            common = ["--runtime=freestanding", "-std=c++" + std, self.opt, "-Werror"]
            files = {"cxlib-owners-thread": ["owners_thread.cpp"],
                     "cxcrt-thread-tls": ["thread_tls.cpp", "thread_tls_other.cpp"]}
            sources = files.get(task, ["condition_variable.cpp" if "condition" in task else "thread_api.cpp"])
            if task == "cxlib-condition-23":
                self.invoke(["-std=c++23", self.opt, "-pthread", "-DCX_HOSTED_REFERENCE", *sources, "-o", EXE])
                sample = self.invoke([], program=True).strip()
                require(re.fullmatch(r"[0-9]+ [0-9]+", sample), "missing hosted TLS observation")
                resumed, joined = map(int, sample.split())
                require(sorted(str(joined)) == ["1", "2", "3"], "missing hosted TLS destructor")
                self.observations["hostedThreadExit"] = {"resumed": resumed, "joined": joined}
                self.invoke(["-std=c++23", self.opt, "-pthread", "-DCX_HOSTED_REFERENCE",
                             "coordination.cpp", "-o", EXE])
                self.invoke([], program=True)
            if "module" in task:
                inc = self.cx.parents[1] / "include/c++/17.0.0/cx"
                common += ["-fmodules"]
                self.invoke([*common, "-x", "c++", "-c", str(inc / "std.cppm"), "-o", "std.o"])
                sources += ["-DAS_MODULE", "std.o"]
            programs = [sources]
            if "condition" in task:
                programs.append(["condition_time.cpp", *sources[1:]])
                # Reuse the same std BMI for every synchronization test.
                programs.append(["coordination.cpp", *sources[1:]])
            for program in programs:
                self.invoke([*common, "-Wall", "-Wextra", *program, "-o", EXE])
                self.check_imports(sync=True)
                for _ in range(4):
                    self.invoke([], program=True)
        elif task == "cxlibc-alloc":
            self.invoke(["--runtime=freestanding", "-std=c++23", self.opt, "-Werror", "c_alloc.cpp", "-o", EXE])
            self.check_imports()
            for arg, expected in [([], "TBG"), (["normal"], "TBG"), (["quick"], "RQA"), (["immediate"], "")]:
                require(self.invoke(arg, program=True) == expected, "incorrect shutdown " + str(arg))
        elif task == "cxcunwind":
            for fp in ["-fomit-frame-pointer", "-fno-omit-frame-pointer"]:
                self.invoke(["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                             "-fasynchronous-unwind-tables", fp, "stack_walk.cpp", "-o", EXE])
                self.check_imports()
                self.invoke([], program=True)
        elif task == "cxclinker":
            args = ["--linker=cxclinker", "-std=c++29", "bare.cpp", "-o", EXE]
            plan = json.loads(self.invoke(["--print-plan", "--json", *args]))
            require(plan["backend"] == "native" and plan["linker"] == "cxclinker"
                    and "--internal-link" in plan["argv"] and not plan["runtimeLibraries"],
                    "native linker selection")
            self.invoke(args)
            self.native_elf()
            self.invoke(["--backend=gcc", "--linker=cxclinker", "--print-plan"], rejected=True)
        elif task == "cxcrt-division":
            source = ROOT.parent / "runtime/integer.cpp"
            names = ["divti3", "modti3", "divmodti4", "udivti3", "umodti3", "udivmodti4"]
            self.invoke([self.opt, "-ffreestanding", "-nostdinc", "-fno-builtin", "-fno-exceptions",
                         *[f"-D__{name}=trial_{name}" for name in names],
                         "-c", str(source), "-o", "integer.o"])
            self.invoke([self.opt, "rt_arithmetic.cpp", "integer.o", "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxcrt-guards":
            names = ["guard_acquire", "guard_release", "guard_abort", "atexit", "finalize",
                     "pure_virtual", "deleted_virtual"]
            self.invoke([self.opt, "-ffreestanding", "-nostdinc", "-fno-builtin", "-fno-exceptions",
                         *[f"-D__cxa_{name}=trial_{name}" for name in names],
                         "-D__dso_handle=trial_handle", "-Datexit=trial_plain", "-Dabort=trial_abort",
                         *[f"-D{name}=trial_{name}" for name in
                           ("terminate", "get_terminate", "set_terminate", "uncaught_exceptions")],
                         "-D__glibcxx_assert_fail=trial_assert", "-c", str(ROOT.parent / "runtime/abi.cpp"),
                         "-o", "abi.o"])
            self.invoke([self.opt, "rt_guard.cpp", "abi.o", "-lcxcrt", "-pthread", "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxcrt":
            args = ["--runtime=freestanding", "-std=c++29", self.opt, "rt_main.cpp", "-o", EXE]
            plan = json.loads(self.invoke(["--print-plan", "--json", *args]))
            names = ["cxlibc", "cxlibcpp", "cxcabi", "cxcrt", "cxcunwind"]
            require(plan["runtimeLibraries"] == names, "standalone component inventory")
            if sys.platform == "win32":
                for flag in ("--wrap=__main", "_tls_index=cxcrt_tls_index", "_tls_used=cxcrt_tls_directory"):
                    require(any(flag in arg for arg in plan["argv"]), "standalone MinGW initialization " + flag)
            libraries = ["-l" + n for n in names] + ["-lgcc"]
            require([arg for arg in plan["argv"] if arg in libraries] == libraries, "runtime selection")
            self.invoke(args)
            output = self.invoke(["a b", "", 'q"t', "tail \\", "\u96ea"], program=True)
            require(output.splitlines() == ["cxcrt", "atexit", "local", "global"], "teardown " + repr(output))
            self.check_imports()
        elif task == "runtime":
            for flags in [[], ["-shared"], ["-c"], ["-static-libstdc++"], ["--runtime=shared"],
                          ["--runtime=static"]]:
                plan = json.loads(self.invoke(["--print-plan", "--json", *flags, "standalone.cpp"]))
                count = plan["argv"].count("-static-libstdc++")
                require(count == (0 if flags in [["-shared"], ["-c"], ["--runtime=shared"]] else 1),
                        "runtime plan " + str(plan))
            self.invoke(["--runtime=shared", "-static", "--print-plan"], rejected=True)
            self.invoke(["-std=c++29", "standalone.cpp", "-pthread", "-o", EXE])
            self.env.pop("LD_LIBRARY_PATH", None)
            self.env["PATH"] = os.path.join(os.environ.get("SystemRoot", "C:/Windows"), "System32") if WINDOWS else "/usr/bin"
            self.invoke([], program=True)
        elif task == "std26":
            self.invoke(["-std=c++26", "-fcontracts", "-fsyntax-only", "contract26.cpp"],
                        rejected=True, pattern=r"contract.*virtual")
            self.invoke(["-std=c++26", "-pedantic-errors", "-fsyntax-only", "index26.cpp"],
                        rejected=True)
        elif task == "module":
            args = ["-std=c++29", "--experimental=modules", self.opt]
            self.invoke([*args, "-c", "numbers.cpp", "-o", "numbers.o"])
            self.invoke([*args, "consumer.cpp", "numbers.o", "-o", EXE])
            self.invoke([], program=True)
        elif task == "concept-module":
            args = ["-std=c++29", "--experimental=modules", self.opt, "-pedantic-errors"]
            self.invoke([*args, "-c", "ttp_library.cpp", "-o", "ttp.o"])
            self.invoke([*args, "ttp_consume.cpp", "ttp.o", "-o", EXE])
            self.invoke([], program=True)
            self.invoke(["-std=c++23", "-pedantic-errors", "-fsyntax-only",
                         "feature_ttp.cpp"], rejected=True)
            self.invoke(["-std=c++26", "-pedantic-errors", "-fsyntax-only",
                         "feature_ttp.cpp"])
        elif task == "scalar-list":
            source = """using Word = unsigned;
template<class T> constexpr int convert(T v) {
  if constexpr (sizeof(T) == 4) {
    constexpr auto mask = Word{15u};
    constexpr auto zero = int{};
    return int(v & mask) + zero;
  }
  return -1;
}
struct Pair { Word first{}; Word second{15}; };
template<class T> constexpr Pair factory(){ constexpr Pair p{}; return p; }
static_assert(convert(42) == 10 && factory<int>().second == 15);
int main(){return convert(255) != 15;}
"""
            (self.folder / "cast.cpp").write_text(source)
            for std in (23, 26, 29):
                self.invoke([f"-std=c++{std}", "-pedantic-errors", "cast.cpp", self.opt, "-o", EXE])
                self.invoke([], program=True)
            (self.folder / "cast.cpp").write_text(source.replace("Word{15u}", "Word{1.25}"))
            self.invoke(["-std=c++29", "-pedantic-errors", "cast.cpp", "-fsyntax-only"],
                        rejected=True, pattern="narrowing")
        elif task == "compile-headers":
            h = self.folder / "sample.hpp"
            h.write_text("constexpr int answer=42;\n")
            for extra in (["-x", "c++-header"], ["-xc++-header"], []):
                args = ["-std=c++23", *extra, h.name, "-o", "sample.hpp.gch"]
                opts = json.loads(self.invoke(["--print-plan", "--json", *args]))
                require("-static-libstdc++" not in opts["argv"], "PCH requested a link")
                self.invoke(args)
                require((self.folder / "sample.hpp.gch").stat().st_size > 128, "missing PCH")
                (self.folder / "sample.hpp.gch").unlink()
            (self.folder / "mix.cpp").write_text('extern "C" {\n#include <stdlib.h>\n}\n'
                'int main(){return div(9L,4L).rem != 1 || div(95LL,7LL).quot != 13;}\n')
            self.invoke(["-std=c++29", "mix.cpp", "-o", EXE])
            self.invoke([], program=True)
        elif task == "private-scan":
            code = "export module visibility;\nexport int alive();\nmodule : private;\nint alive(){return 1;}\n"
            (self.folder / "visibility.cppm").write_text(code)
            args = ["-std=c++29", "-fmodules", "-fdeps-format=p1689r5", "-fdeps-file=scan.ddi",
                    "-fdeps-target=visibility.o", "-MD", "-MF", "scan.d", "-E", "visibility.cppm", "-o", "interface.ii"]
            self.invoke(args)
            data = json.loads((self.folder / "scan.ddi").read_bytes())
            rule, = data["rules"]
            require([row["logical-name"] for row in rule["provides"]] == ["visibility"]
                    and not rule.get("requires"), "private fragment confused with a partition")
            # An actual partition import must still be recorded.
            (self.folder / "visibility.cppm").write_text("export module visibility;\nimport :p;\n")
            self.invoke(args)
            rule, = json.loads((self.folder / "scan.ddi").read_bytes())["rules"]
            require([row["logical-name"] for row in rule["requires"]] == ["visibility:p"],
                    "lost a real partition dependency")
        elif task == "private-fragment":
            args = ["-std=c++29", "--experimental=modules", self.opt, "-pedantic-errors"]
            for part in ("pmod", "puse", "imported", "uses_private", "use_wrapper", "header"):
                self.invoke([*args, "-c", "frag_" + part + ".cpp", "-o", part + ".o"])
            for group in (["pmod.o", "puse.o"], ["imported.o", "uses_private.o", "use_wrapper.o"]):
                self.invoke([*args, *group, "-o", EXE])
                self.invoke([], program=True)
            for suffix in ("complete", "reach", "auto", "inline", "part", "ordinary",
                           "export", "redo", "late", "import", "variable"):
                self.invoke([*args, "-c", "frag_bad_" + suffix + ".cpp", "-o", "invalid.o"],
                            rejected=True, pattern={"complete": "incomplete", "reach": "state",
                                "late": "private_unknown"}.get(suffix, "private module fragment"))
            require(not list(self.folder.rglob("cx.bad_*.gcm*")),
                    "published invalid or incomplete compiled module")
        elif task == "container-cross":
            for source, client in [(23, 29), (29, 23)]:
                self.invoke(["-std=c++" + str(source), self.opt, "-c", "containers_make.cpp", "-o", "make.o"])
                self.invoke(["-std=c++" + str(client), self.opt, "containers_read.cpp", "make.o", "-o", EXE])
                self.invoke([], program=True)
        elif task == "hive-cross":
            self.invoke(["-std=c++26", self.opt, "-c", "hive_make.cpp", "-o", "hive.o"])
            self.invoke(["-std=c++29", self.opt, "hive_read.cpp", "hive.o", "-o", EXE])
            self.invoke([], program=True)
        elif task == "stream-char":
            flags = ["-Werror=deprecated-declarations", "-fsyntax-only", "stream_octets.cpp"]
            self.invoke(["-std=c++26", *flags])
            self.invoke(["-std=c++29", *flags], rejected=True, pattern=r"deprecated.*char")
        elif task == "std-module":
            args = ["-std=c++29", "--experimental=reflection,contracts,pattern-matching,modules", self.opt]
            mod = self.cx.parent.parent / "include" / "c++" / "17.0.0" / "bits" / "std.cc"
            require(mod.is_file(), "missing module source")
            self.invoke([*args, "-x", "c++", "-c", str(mod), "-o", "libstd.o"])
            self.invoke([*args, "-Werror=psabi", "std29.cpp", "libstd.o", "-pthread", "-o", EXE])
            self.invoke([], program=True)
            if not WINDOWS:
                # Loading implementation-only SIMD helpers must not re-enter the
                # diagnostic engine. User ABI warnings still need to fire.
                (self.folder / "abi.cpp").write_text(
                    "import std;\nusing avx = float __attribute__((vector_size(32)));\n"
                    "avx external_avx() { return avx{}; }\n"
                    "static_assert(std::simd::iota<std::simd::vec<int,4>>[3]==3);\n")
                self.invoke([*args, "-Werror=psabi", "-c", "abi.cpp"],
                            rejected=True, pattern="AVX vector return")
        elif task == "contract-split":
            args = ["-std=c++29", "--experimental=contracts",
                    "-fcontract-evaluation-semantic=enforce", self.opt]
            for stem in ("dispatch", "derived"):
                self.invoke([*args, "-c", stem + ".cpp", "-o", stem + ".o"])
            self.invoke([*args, "dispatch.o", "derived.o", "-o", EXE])
            self.invoke([], program=True)
        elif task == 'response':
            (self.folder / "args.rsp").write_text('-std=c++29 strict.cpp -o ' + EXE + '\n')
            self.invoke(["@args.rsp"])
            self.invoke([], program=True)
        else:
            raise RuntimeError("unknown task " + task)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxc', type=Path, required=True)
    parser.add_argument('--work', type=Path)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--opt', choices=('-O0', '-O1', '-O2', '-O3', '-Os'), default='-O1')
    parser.add_argument('--json', type=Path, help="write a machine-readable report")
    parser.add_argument('--native-only', action='store_true')
    parser.add_argument('--match', type=re.compile, default=re.compile('.*'))
    args = parser.parse_args()
    args.cxc = args.cxc.resolve(strict=True)
    tests = []
    for row in json.loads((ROOT / 'cases.json').read_text(encoding='utf-8')):
        for backend in (['native'] if args.native_only else ['native', 'gcc']):
            if backend == "native" and not row['file'].startswith("common/"):
                continue
            tests.append((backend + '/' + row['file'], row, backend))
    special = ['version', 'invalid', 'views']
    if not args.native_only:
        special += ['cpp2-inventory', 'cpp2-forwarding', 'iso-identifiers', 'host-default', 'runtime', 'freestanding', 'cxcrt', 'cxcrt-division', 'cxcrt-guards', 'cxlib-23', 'cxlib-29', 'cxlib-headers', 'cxlib-standard-headers', 'cxlib-guards', 'extensions', 'extension-headers', 'std26', 'module', 'module-header-merge', 'module-local-static', 'portable-guarded-views', 'portable-member-views', 'portable-minimum-views', 'portable-member-indices', 'portable-scalar-queries', 'strict-reborrow', 'expected-span-reborrow', 'concept-module', 'private-fragment', 'private-scan', 'scalar-list', 'compile-headers', 'hive-cross', 'container-cross', 'stream-char', 'std-module', 'contract-split', 'response']
        special.extend(["host-extension-plan", "cxclinker", "cxlibc-alloc", "cxcunwind", "cxlib-owners-thread", "cxcrt-thread-tls",
                        "cxlib-thread-api", "cxlib-thread-module-23", "cxlib-thread-module-29",
                        "cxlib-condition-23", "cxlib-condition-29", "cxlib-condition-guards",
                        "cxlib-coordination-guards",
                        "cxlib-condition-module-23", "cxlib-condition-module-29"])
        special += ["cxlib-charconv-" + std for std in ("23", "26", "29")]
        if sys.platform == "linux":
            special.append("relocated-sysroot")
    tests.extend(('driver/' + s, None, s) for s in special)
    tests = [t for t in tests if args.match.search(t[0])]
    require(bool(tests), "no selected tests")
    start = time.monotonic()
    if args.work:
        args.work = args.work.resolve()
        args.work.mkdir(parents=True, exist_ok=True)

    def run(spec):
        name, row, mode = spec
        begin = time.monotonic()
        result = {'id': name, 'passed': False, 'expected': row['outcome'] if row else mode}
        if row and "paper" in row:
            result["paper"] = row["paper"]
        with tempfile.TemporaryDirectory(dir=args.work, prefix='cxc test ') as tmp:
            case = Case(Path(tmp), args)
            try:
                if row:
                    case.fixture(row, mode)
                else:
                    case.special(mode)
                if case.observations:
                    result['observations'] = case.observations
                result['passed'] = True
            except (OSError, RuntimeError, ValueError, KeyError, subprocess.TimeoutExpired) as err:
                result['message'] = str(err)
                result['commands'] = case.commands
        result['seconds'] = round(time.monotonic() - begin, 3)
        return result

    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        results = list(pool.map(run, tests))
    passed = sum(r['passed'] for r in results)
    report = {'schema': 'cxc.test.v1', 'host': sys.platform,
              'compilerSha256': hashlib.sha256(args.cxc.read_bytes()).hexdigest(),
              'optimization': args.opt, 'total': len(results), 'passed': passed,
              'seconds': round(time.monotonic() - start, 3), 'tests': results}
    if args.json:
        args.json.write_text(json.dumps(report, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    for t in results:
        if not t['passed']:
            print(f"FAIL {t['id']} {t['message'][:360]}", flush=True)
    print(f"CXC {sys.platform} {passed}/{len(results)} in {report['seconds']}s", flush=True)
    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
