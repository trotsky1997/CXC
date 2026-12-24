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


RUNTIME32_CASES = {
    "cxlib-filesystem-recursive-owned": ("filesystem_recursive_directory_owned_unit.cpp", True),
    "cxlib-filesystem-relative-owned": ("filesystem_relative_owned_unit.cpp", True),
    "cxlib-filesystem-space-owned": ("filesystem_space_owned_unit.cpp", True),
    "cxlib-filesystem-permissions-owned": ("filesystem_permissions_owned_unit.cpp", True),
    "cxlib-filesystem-timestamp-owned": ("filesystem_timestamp_owned_unit.cpp", True),
    "cxlib-filesystem-links-owned": ("filesystem_links_owned_unit.cpp", True),
    "cxlibc-stdio-pushback-owned": ("stdio_pushback_owned_unit.cpp", False),
    "cxlibc-stdio-position-owned": ("stdio_position_owned_unit.cpp", False),
    "cxlibc-stdio-temporary-owned": ("stdio_temporary_owned_unit.cpp", False),
    "cxlibc-wide-tokenization-owned": ("wide_tokenization_owned_unit.cpp", False),
    "cxlibc-wide-multibyte-owned": ("wide_multibyte_owned_unit.cpp", False),
    "cxlibc-utf16-multibyte-owned": ("utf16_multibyte_owned_unit.cpp", False),
    "cxlibc-wide-stdio-owned": ("wide_stdio_owned_unit.cpp", False),
    "cxlibc-alloc-array-owned": ("alloc_array_owned_unit.cpp", False),
    "cxlibc-error-string-buffer-owned": ("error_string_buffer_owned_unit.cpp", False),
    "cxlibc-math-remquo-owned": ("math_remquo_owned_unit.cpp", False),
    "cxlibc-math-near-zero-owned": ("math_near_zero_owned_unit.cpp", False),
    "cxlibc-math-cube-root-owned": ("math_cube_root_owned_unit.cpp", False),
    "cxlibc-math-error-functions-owned": ("math_error_functions_owned_unit.cpp", False),
    "cxlibc-math-scale-long-owned": ("math_scale_long_owned_unit.cpp", False),
    "cxlibc-time-resolution-owned": ("time_resolution_owned_unit.cpp", False),
    "cxlibc-context-sort-owned": ("context_sort_owned_unit.cpp", False),
    "cxlib-polymorphic-owned": ("polymorphic_owned_unit.cpp", False),
    "cxlib-mdspan-subview-owned": ("mdspan_subview_owned_unit.cpp", False),
    "cxlib-runtime32-module": ("runtime_library32_module_unit.cpp", False),
    "cxlibc-math-hyperbolic-owned": ("math_hyperbolic_owned_unit.cpp", False),
    "cxlibc-math-log10-owned": ("math_log10_owned_unit.cpp", False),
    "cxlibc-math-roundeven-owned": ("math_roundeven_owned_unit.cpp", False),
    "cxlibc-string-duplication-owned": ("string_duplication_owned_unit.cpp", False),
    "cxlib-filesystem-copy-tree-owned": ("filesystem_copy_tree_owned_unit.cpp", True),
    "cxlib-filesystem-remove-tree-owned": ("filesystem_remove_tree_owned_unit.cpp", True),
    "cxlib-ranges-zip-owned": ("ranges_zip_owned_unit.cpp", False),
    "cxlib-ranges-contains-subrange": ("ranges_contains_subrange.cpp", False),
    "cxlib-ranges-find-last": ("ranges_find_last.cpp", False),
    "cxlib-expected-value-or": ("expected_value_or.cpp", False),
    "cxlib-numeric-integer-gcd-lcm": ("numeric_integer_gcd_lcm.cpp", False),
    "cxlib-ranges-fold-right": ("ranges_fold_right.cpp", False),
    "cxlib-ranges-starts-ends-with": ("ranges_starts_ends_with.cpp", False),
    "cxlib-numeric-checked-arithmetic": ("numeric_checked_arithmetic.cpp", False),
    "cxlib-utf-transcode-measure": ("utf_transcode_measure.cpp", False),
    "cxlib-ranges-adjacent-transform-owned-unit": ("ranges_adjacent_transform_owned_unit.cpp", False),
    "cxlib-ranges-repeat-view-owned-unit": ("ranges_repeat_view_owned_unit.cpp", False),
    "cxlib-ranges-concat-owned-unit": ("ranges_concat_owned_unit.cpp", False),
    "cxlib-ranges-join-with-owned-unit": ("ranges_join_with_owned_unit.cpp", False),
    "cxlib-checked-midpoint-owned-unit": ("checked_midpoint_owned_unit.cpp", False),
    "cxlib-utf-scalar-stream-owned-unit": ("utf_scalar_stream_owned_unit.cpp", False),
    "cxlib-decimal-integer-chars-owned-unit": ("decimal_integer_chars_owned_unit.cpp", False),
    "cxlib-round-to-integral-owned-unit": ("round_to_integral_owned_unit.cpp", False),
    "cxlib-ranges-slide-owned": ("ranges_slide_owned_unit.cpp", False),
    "cxlib-mdspan-strided-slice-owned": ("mdspan_strided_slice_owned_unit.cpp", False),
    "cxlib-runtime33-module": ("runtime_library33_module_unit.cpp", False),
    "cxlibc-math-inverse-hyperbolic-owned": ("math_inverse_hyperbolic_owned_unit.cpp", False),
    "cxlibc-string-explicit-copy-owned": ("string_explicit_copy_owned_unit.cpp", False),
    "cxlibc-utf8-scalar-conversion-owned": ("utf8_scalar_conversion_owned_unit.cpp", False),
    "cxlib-ranges-enumerate-owned": ("ranges_enumerate_owned_unit.cpp", False),
    "cxlib-expected-monadic-owned": ("expected_monadic_owned_unit.cpp", False),
    "cxlib-ranges-chunk-by-owned": ("ranges_chunk_by_owned_unit.cpp", False),
    "cxlib-ranges-stride-owned": ("ranges_stride_owned_unit.cpp", False),
    "cxlib-filesystem-lexical-owned": ("filesystem_relative_owned_unit.cpp", False),
    "cxlib-runtime34-module": ("runtime_library34_module_unit.cpp", False),
    "cxlibc-math-ilogb-owned": ("math_ilogb_owned_unit.cpp", False),
    "cxlibc-math-nexttoward-owned": ("math_nexttoward_owned_unit.cpp", False),
    "cxlib-integer-magnitude-owned": ("integer_magnitude_owned_unit.cpp", False),
    "cxlib-ranges-fold-left-owned": ("ranges_fold_left_owned_unit.cpp", False),
    "cxlib-ranges-cartesian-product-owned": ("ranges_cartesian_product_owned_unit.cpp", False),
    "cxlib-runtime35-module": ("runtime_library35_module_unit.cpp", False),
    "cxlibc-math-fdim-owned": ("math_fdim_owned_unit.cpp", False),
    "cxlib-ranges-chunk-owned": ("ranges_chunk_owned_unit.cpp", False),
    "cxlib-saturating-arithmetic-owned": ("saturating_arithmetic_owned_unit.cpp", False),
    "cxlibc-utf16-scalar-conversion-owned": ("utf16_scalar_conversion_owned_unit.cpp", False),
    "cxlib-runtime36-module": ("runtime_library36_module_unit.cpp", False),
}


class Case:
    def __init__(self, folder, options):
        self.folder = folder
        self.cx = options.cxc
        self.opt = options.opt
        self.cx_support = options.cx_support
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
        elif task in ("cxlibc-stdio", "cxlibc-integer-format", "cxlibc-stdio-format", "cxlibc-stdio-module"):
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            source = {"cxlibc-stdio": "stdio_unit.cpp",
                      "cxlibc-integer-format": "integer_format_unit.cpp",
                      "cxlibc-stdio-format": "stdio_format_unit.cpp",
                      "cxlibc-stdio-module": "stdio_module_unit.cpp"}[task]
            objects = []
            if task == "cxlibc-stdio-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            arguments = [] if task == "cxlibc-integer-format" else [str(self.folder / "stdio 雪 stream.dat")]
            expected = {"cxlibc-stdio": "stdio ready 7\n", "cxlibc-stdio-format": "stream ready 9\n"}.get(task, "")
            require(self.invoke(arguments, program=True) == expected, "standalone byte stream/formatting output")
        elif task in ("cxlibc-math-scale", "cxlibc-math-remainder", "cxlibc-math-sqrt",
                      "cxlibc-math-next", "cxlibc-float-parse", "cxlibc-utf32",
                      "cxlibc-calendar-parse", "cxlibc-stdio-line", "cxlibc-text-module"):
            source = {"cxlibc-math-scale": "math_scale_unit.cpp",
                      "cxlibc-math-remainder": "math_remainder_unit.cpp",
                      "cxlibc-math-sqrt": "math_sqrt_unit.cpp",
                      "cxlibc-math-next": "math_next_unit.cpp",
                      "cxlibc-float-parse": "float_parse_unit.cpp",
                      "cxlibc-utf32": "utf32_unit.cpp",
                      "cxlibc-calendar-parse": "calendar_parse_unit.cpp",
                      "cxlibc-stdio-line": "stdio_line_unit.cpp",
                      "cxlibc-text-module": "runtime_text_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-fno-builtin", "-Werror"]
            objects = []
            if task == "cxlibc-text-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            arguments = [str(self.folder / "stdio line 雪.dat")] if task == "cxlibc-stdio-line" else []
            self.invoke(arguments, program=True)
        elif task in ("cxlibc-math-exp", "cxlibc-math-log", "cxlibc-math-trig",
                      "cxlib-array-owned", "cxlib-optional-owned", "cxlib-owned-math-module"):
            source = {"cxlibc-math-exp": "math_exp_unit.cpp",
                      "cxlibc-math-log": "math_log_unit.cpp",
                      "cxlibc-math-trig": "math_trig_unit.cpp",
                      "cxlib-array-owned": "array_owned_unit.cpp",
                      "cxlib-optional-owned": "optional_owned_unit.cpp",
                      "cxlib-owned-math-module": "runtime_owned_math_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-fno-builtin", "-Werror"]
            objects = []
            if task == "cxlib-owned-math-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlibc-math-geometry", "cxlibc-math-inverse",
                      "cxlib-variant-owned", "cxlib-span-owned", "cxlib-variant-span-module"):
            source = {"cxlibc-math-geometry": "math_geometry_unit.cpp",
                      "cxlibc-math-inverse": "math_inverse_unit.cpp",
                      "cxlib-variant-owned": "variant_owned_unit.cpp",
                      "cxlib-span-owned": "span_owned_unit.cpp",
                      "cxlib-variant-span-module": "runtime_variant_span_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-fno-builtin", "-Werror"]
            objects = []
            if task == "cxlib-variant-span-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-string-view-owned", "cxlib-expected-owned",
                      "cxlib-charconv-integer-owned", "cxlib-text-expected-module"):
            source = {"cxlib-string-view-owned": "string_view_owned_unit.cpp",
                      "cxlib-expected-owned": "expected_owned_unit.cpp",
                      "cxlib-charconv-integer-owned": "integer_charconv_unit.cpp",
                      "cxlib-text-expected-module": "runtime_text_expected_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-fno-builtin", "-Werror"]
            objects = []
            if task == "cxlib-text-expected-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-function-owned", "cxlib-deque-owned", "cxlib-function-deque-module"):
            source = {"cxlib-function-owned": "function_owned_unit.cpp",
                      "cxlib-deque-owned": "deque_owned_unit.cpp",
                      "cxlib-function-deque-module": "runtime_function_deque_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-fno-builtin", "-Werror"]
            objects = []
            if task == "cxlib-function-deque-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-move-only-function-owned", "cxlib-unordered-map-owned",
                      "cxlib-unordered-set-owned", "cxlib-move-unordered-module"):
            source = {"cxlib-move-only-function-owned": "move_only_function_owned_unit.cpp",
                      "cxlib-unordered-map-owned": "unordered_map_owned_unit.cpp",
                      "cxlib-unordered-set-owned": "unordered_set_owned_unit.cpp",
                      "cxlib-move-unordered-module": "runtime_move_unordered_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-fno-builtin", "-Werror"]
            objects = []
            if task == "cxlib-move-unordered-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-shared-mutex-owned", "cxlib-semaphore-owned",
                      "cxlib-shared-semaphore-module"):
            source = {"cxlib-shared-mutex-owned": "shared_mutex_owned_unit.cpp",
                      "cxlib-semaphore-owned": "semaphore_owned_unit.cpp",
                      "cxlib-shared-semaphore-module": "runtime_shared_semaphore_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            objects = []
            if task == "cxlib-shared-semaphore-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-future-owned", "cxlib-shared-future-owned",
                      "cxlib-future-thread-exit", "cxlib-future-module"):
            source = {"cxlib-future-owned": "future_owned_unit.cpp",
                      "cxlib-shared-future-owned": "future_shared_unit.cpp",
                      "cxlib-future-thread-exit": "future_thread_exit_unit.cpp",
                      "cxlib-future-module": "runtime_future_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            objects = []
            if task == "cxlib-future-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-packaged-task-owned", "cxlib-packaged-task-reset",
                      "cxlib-packaged-task-thread-exit", "cxlib-packaged-task-module"):
            source = {"cxlib-packaged-task-owned": "packaged_task_owned_unit.cpp",
                      "cxlib-packaged-task-reset": "packaged_task_reset_unit.cpp",
                      "cxlib-packaged-task-thread-exit": "packaged_task_thread_exit_unit.cpp",
                      "cxlib-packaged-task-module": "runtime_packaged_task_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            objects = []
            if task == "cxlib-packaged-task-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-async-deferred", "cxlib-async-native", "cxlib-async-lifetime",
                      "cxlib-async-launch-boundary", "cxlib-async-module"):
            source = {"cxlib-async-deferred": "async_deferred_unit.cpp",
                      "cxlib-async-native": "async_native_unit.cpp",
                      "cxlib-async-lifetime": "async_lifetime_unit.cpp",
                      "cxlib-async-launch-boundary": "async_launch_boundary_unit.cpp",
                      "cxlib-async-module": "runtime_async_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            objects = []
            if task == "cxlib-async-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-latch-owned", "cxlib-barrier-phases", "cxlib-barrier-completion",
                      "cxlib-latch-barrier-module"):
            source = {"cxlib-latch-owned": "latch_owned_unit.cpp",
                      "cxlib-barrier-phases": "barrier_phases_unit.cpp",
                      "cxlib-barrier-completion": "barrier_completion_unit.cpp",
                      "cxlib-latch-barrier-module": "runtime_latch_barrier_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            objects = []
            if task == "cxlib-latch-barrier-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-timed-mutex-owned", "cxlib-recursive-mutex-owned",
                      "cxlib-recursive-timed-mutex-owned", "cxlib-mutex-variants-module"):
            source = {"cxlib-timed-mutex-owned": "timed_mutex_owned_unit.cpp",
                      "cxlib-recursive-mutex-owned": "recursive_mutex_owned_unit.cpp",
                      "cxlib-recursive-timed-mutex-owned": "recursive_timed_mutex_owned_unit.cpp",
                      "cxlib-mutex-variants-module": "runtime_mutex_variants_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            objects = []
            if task == "cxlib-mutex-variants-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-stop-token-owned", "cxlib-stop-callback-owned", "cxlib-stop-callback-concurrency",
                      "cxlib-jthread-owned", "cxlib-condition-stop-wait", "cxlib-stop-jthread-module"):
            source = {"cxlib-stop-token-owned": "stop_token_owned_unit.cpp",
                      "cxlib-stop-callback-owned": "stop_callback_owned_unit.cpp",
                      "cxlib-stop-callback-concurrency": "stop_callback_concurrency_unit.cpp",
                      "cxlib-jthread-owned": "jthread_owned_unit.cpp",
                      "cxlib-condition-stop-wait": "condition_stop_wait_unit.cpp",
                      "cxlib-stop-jthread-module": "runtime_stop_jthread_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            objects = []
            if task == "cxlib-stop-jthread-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-memory-resource-owned", "cxlib-polymorphic-allocator-owned", "cxlib-monotonic-resource-owned",
                      "cxlib-pmr-containers", "cxlib-pmr-module"):
            source = {"cxlib-memory-resource-owned": "memory_resource_owned_unit.cpp",
                      "cxlib-polymorphic-allocator-owned": "polymorphic_allocator_owned_unit.cpp",
                      "cxlib-monotonic-resource-owned": "monotonic_resource_owned_unit.cpp",
                      "cxlib-pmr-containers": "pmr_containers_unit.cpp",
                      "cxlib-pmr-module": "runtime_pmr_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-pmr-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-pmr-error-guards":
            self.invoke(["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                         "pmr_error_guards.cpp", "-o", EXE])
            for operation in ("null", "alignment", "overflow", "upstream", "initial", "buffer",
                              "polymorphic", "exhausted", "monotonic"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "PMR error boundary did not reject " + operation)
        elif task in ("cxlib-pmr-pool-owned", "cxlib-pmr-sync-pool", "cxlib-pmr-pool-module"):
            source = {"cxlib-pmr-pool-owned": "pmr_pool_owned_unit.cpp",
                      "cxlib-pmr-sync-pool": "pmr_sync_pool_unit.cpp",
                      "cxlib-pmr-pool-module": "runtime_pmr_pool_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-pmr-pool-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-pmr-pool-error-guards":
            self.invoke(["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                         "pmr_pool_error_guards.cpp", "-o", EXE])
            for operation in ("unsynchronized", "synchronized", "null", "overflow"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "PMR pool error boundary did not reject " + operation)
        elif task in ("cxlib-mdspan-extents", "cxlib-mdspan-layout", "cxlib-mdspan-view", "cxlib-mdspan-module"):
            source = {"cxlib-mdspan-extents": "mdspan_extents_unit.cpp",
                      "cxlib-mdspan-layout": "mdspan_layout_unit.cpp",
                      "cxlib-mdspan-view": "mdspan_view_unit.cpp",
                      "cxlib-mdspan-module": "runtime_mdspan_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            objects = []
            if task == "cxlib-mdspan-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-mdspan-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            self.invoke([*common, "-c", "mdspan_static_invalid.cpp", "-o", "invalid.o"],
                        rejected=True, pattern="static extent is not representable in index_type")
            self.invoke([*common, "mdspan_error_guards.cpp", "-o", EXE])
            for operation in ("negative", "static", "convert", "product", "index", "alias", "zero",
                              "required", "layout", "extent", "view", "buffer", "tail"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "mdspan boundary did not reject " + operation)
        elif task in ("cxlib-flat-set-owned", "cxlib-flat-map-owned", "cxlib-flat-container-failure",
                      "cxlib-flat-containers-module"):
            source = {"cxlib-flat-set-owned": "flat_set_owned_unit.cpp",
                      "cxlib-flat-map-owned": "flat_map_owned_unit.cpp",
                      "cxlib-flat-container-failure": "flat_container_failure_unit.cpp",
                      "cxlib-flat-containers-module": "runtime_flat_containers_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-flat-containers-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-flat-container-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            self.invoke([*common, "flat_container_guards.cpp", "-o", EXE])
            for operation in ("set-order", "duplicate", "parallel", "map-duplicate", "order",
                              "replace", "values", "at", "insert", "join"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "flat container boundary did not reject " + operation)
        elif task in ("cxlib-bitset-fixed", "cxlib-bitset-shifts", "cxlib-bitset-text", "cxlib-bitset-module"):
            source = {"cxlib-bitset-fixed": "bitset_fixed_unit.cpp",
                      "cxlib-bitset-shifts": "bitset_shifts_unit.cpp",
                      "cxlib-bitset-text": "bitset_text_unit.cpp",
                      "cxlib-bitset-module": "runtime_bitset_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-bitset-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-bitset-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            self.invoke([*common, "bitset_error_guards.cpp", "-o", EXE])
            for operation in ("set", "reset", "flip", "test", "index", "const-index", "long", "ullong",
                              "position", "view-position", "bad-digit", "after-prefix", "zero-width", "null"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "bitset boundary did not reject " + operation)
        elif task in ("cxlib-inplace-vector-owned", "cxlib-inplace-vector-lifetime",
                      "cxlib-inplace-vector-failure", "cxlib-inplace-vector-module"):
            source = {"cxlib-inplace-vector-owned": "inplace_vector_owned_unit.cpp",
                      "cxlib-inplace-vector-lifetime": "inplace_vector_lifetime_unit.cpp",
                      "cxlib-inplace-vector-failure": "inplace_vector_failure_unit.cpp",
                      "cxlib-inplace-vector-module": "runtime_inplace_vector_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-inplace-vector-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-inplace-vector-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            self.invoke([*common, "inplace_vector_error_guards.cpp", "-o", EXE])
            for operation in ("push", "emplace", "insert", "resize", "capacity", "out-pop", "front",
                              "at", "x-index", "delete-end", "visitor", "backwards", "zero", "no-room", "handle"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "inplace_vector boundary did not reject " + operation)
        elif task in ("cxlib-stack-queue-owned", "cxlib-priority-queue-owned", "cxlib-container-adaptor-lifetime",
                      "cxlib-container-adaptor-failure", "cxlib-container-adaptors-module"):
            source = {"cxlib-stack-queue-owned": "stack_queue_owned_unit.cpp",
                      "cxlib-priority-queue-owned": "priority_queue_owned_unit.cpp",
                      "cxlib-container-adaptor-lifetime": "container_adaptor_lifetime_unit.cpp",
                      "cxlib-container-adaptor-failure": "container_adaptor_failure_unit.cpp",
                      "cxlib-container-adaptors-module": "runtime_container_adaptors_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-container-adaptors-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-container-adaptor-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            self.invoke([*common, "container_adaptor_error_guards.cpp", "-o", EXE])
            for operation in ("stack-top", "pop-stack", "front", "back", "queue-pop", "top-heap", "heap-pop"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "container adaptor boundary did not reject " + operation)
        elif task in ("cxlib-list-owned", "cxlib-forward-list-owned", "cxlib-linked-splice-sort",
                      "cxlib-linked-lifetime-failure", "cxlib-linked-containers-module"):
            source = {"cxlib-list-owned": "list_owned_unit.cpp",
                      "cxlib-forward-list-owned": "forward_list_owned_unit.cpp",
                      "cxlib-linked-splice-sort": "linked_splice_sort_unit.cpp",
                      "cxlib-linked-lifetime-failure": "linked_lifetime_failure_unit.cpp",
                      "cxlib-linked-containers-module": "runtime_linked_containers_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-linked-containers-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-linked-container-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            self.invoke([*common, "linked_container_error_guards.cpp", "-o", EXE])
            for operation in ("list-front", "back", "pop-front", "kill-back", "erase-end", "decrement-begin",
                              "forward-front", "out-pop", "after-end", "remove-empty", "iterator-before", "splice-overlap", "transfer-overlap"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "linked container boundary did not reject " + operation)
        elif task in ("cxlib-streambuf-owned", "cxlib-sstream-owned", "cxlib-ostream-format-owned",
                      "cxlib-istream-format-owned", "cxlib-istream-unformatted-owned",
                      "cxlib-iostream-stdio-owned", "cxlib-streams-module"):
            source = {"cxlib-streambuf-owned": "streambuf_owned_unit.cpp",
                      "cxlib-sstream-owned": "sstream_owned_unit.cpp",
                      "cxlib-ostream-format-owned": "ostream_format_owned_unit.cpp",
                      "cxlib-istream-format-owned": "istream_format_owned_unit.cpp",
                      "cxlib-istream-unformatted-owned": "istream_unformatted_owned_unit.cpp",
                      "cxlib-iostream-stdio-owned": "iostream_stdio_owned_unit.cpp",
                      "cxlib-streams-module": "runtime_streams_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-builtin",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-streams-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-stream-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            self.invoke([*common, "streams_error_guards.cpp", "-o", EXE])
            for operation in ("state-mask", "null-buffer"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "stream exception mask did not reject " + operation)
        elif task == "cxlib-shared-const-object-owned":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-builtin", "-DCX_TEST_NATIVE_SHARED_CONST"]
            self.invoke([*common, str(ROOT / "special" / "shared_const_object_unit.cpp"), "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-complex-owned", "cxlib-random-engines-owned", "cxlib-random-distributions-owned",
                      "cxlib-function-ref-owned", "cxlib-copyable-function-owned", "cxlib-generator-owned",
                      "cxlib-indirect-owned", "cxlib-valarray-owned", "cxlib-next-library-module",
                      "cxlib-generator-elements-of-owned"):
            source = {"cxlib-complex-owned": "complex_owned_unit.cpp",
                      "cxlib-random-engines-owned": "random_engines_owned_unit.cpp",
                      "cxlib-random-distributions-owned": "random_distributions_owned_unit.cpp",
                      "cxlib-function-ref-owned": "function_ref_owned_unit.cpp",
                      "cxlib-copyable-function-owned": "copyable_function_owned_unit.cpp",
                      "cxlib-generator-owned": "generator_owned_unit.cpp",
                      "cxlib-generator-elements-of-owned": "generator_elements_of_unit.cpp",
                      "cxlib-out-ptr-owned": "out_ptr_owned_unit.cpp",
                      "cxlib-indirect-owned": "indirect_owned_unit.cpp",
                      "cxlib-valarray-owned": "valarray_owned_unit.cpp",
                      "cxlib-next-library-module": "runtime_next_library_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-builtin",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-next-library-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
                source = str(ROOT / "special" / source)
            else:
                source = str(ROOT / source)
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-fstream-binary-owned", "cxlib-fstream-modes-owned", "cxlib-fstream-move-owned", "cxlib-fstream-module"):
            source = {"cxlib-fstream-binary-owned": "fstream_binary_owned_unit.cpp",
                      "cxlib-fstream-modes-owned": "fstream_modes_owned_unit.cpp",
                      "cxlib-fstream-move-owned": "fstream_move_owned_unit.cpp",
                      "cxlib-fstream-module": "runtime_fstream_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-builtin",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-fstream-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-syncstream-owned", "cxlib-syncstream-lifetime-error", "cxlib-syncstream-threads", "cxlib-syncstream-module"):
            source = {"cxlib-syncstream-owned": "syncstream_owned_unit.cpp",
                      "cxlib-syncstream-lifetime-error": "syncstream_lifetime_error_unit.cpp",
                      "cxlib-syncstream-threads": "syncstream_threads_unit.cpp",
                      "cxlib-syncstream-module": "runtime_syncstream_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-rtti",
                      "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-syncstream-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-any-owned", "cxlib-spanstream-owned", "cxlib-bit-owned", "cxlib-format-owned",
                      "cxlib-linalg-owned", "cxlib-hive-owned", "cxlib-numbers-owned", "cxlib-library24-module",
                      "cxlib-format-dynamic-args-owned"):
            source = {"cxlib-any-owned": "any_owned_unit.cpp",
                      "cxlib-spanstream-owned": "spanstream_owned_unit.cpp",
                      "cxlib-bit-owned": "bit_owned_unit.cpp",
                      "cxlib-format-owned": "format_owned_unit.cpp",
                      "cxlib-format-dynamic-args-owned": "format_dynamic_args_unit.cpp",
                      "cxlib-linalg-owned": "linalg_owned_unit.cpp",
                      "cxlib-hive-owned": "hive_owned_unit.cpp",
                      "cxlib-numbers-owned": "numbers_owned_unit.cpp",
                      "cxlib-library24-module": "runtime_library24_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-builtin",
                      "-fno-exceptions", "-fno-rtti", "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-library24-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
                source = str(ROOT / "special" / source)
            else:
                source = str(ROOT / source)
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-library24-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-rtti"]
            self.invoke([*common, "library24_error_guards.cpp", "-o", EXE])
            for operation in ("any-cast", "format-brace", "dynamic-width", "shape-mismatch"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "native library boundary did not reject " + operation)
        elif task in ("cxlib-stdexcept-owned", "cxlib-system-error-owned", "cxlib-filesystem-path-owned",
                      "cxlib-filesystem-operations-owned", "cxlib-filesystem-directory-owned", "cxlib-filesystem-module"):
            source = {"cxlib-stdexcept-owned": "stdexcept_owned_unit.cpp",
                      "cxlib-system-error-owned": "system_error_owned_unit.cpp",
                      "cxlib-filesystem-path-owned": "filesystem_path_owned_unit.cpp",
                      "cxlib-filesystem-operations-owned": "filesystem_operations_owned_unit.cpp",
                      "cxlib-filesystem-directory-owned": "filesystem_directory_owned_unit.cpp",
                      "cxlib-filesystem-module": "runtime_filesystem_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-rtti",
                      "-fno-builtin", "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-filesystem-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            arguments = [str(self.folder / "filesystem-owned")] if task in ("cxlib-filesystem-operations-owned", "cxlib-filesystem-directory-owned", "cxlib-filesystem-module") else []
            self.invoke(arguments, program=True)
        elif task in RUNTIME32_CASES:
            source, filesystem_argument = RUNTIME32_CASES[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror",
                      "-fno-exceptions", "-fno-rtti", "-fno-builtin",
                      "-I", str(ROOT), "-I", str(ROOT / "special")]
            objects = []
            if task in ("cxlib-runtime32-module", "cxlib-runtime33-module", "cxlib-runtime34-module", "cxlib-runtime35-module", "cxlib-runtime36-module"):
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, str(ROOT / source), *objects, "-o", EXE])
            arguments = [str(self.folder / "filesystem32-owned")] if filesystem_argument else []
            self.invoke(arguments, program=True)
        elif task == "cxlib-filesystem-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-rtti"]
            self.invoke([*common, "filesystem_error_guards.cpp", "-o", EXE])
            for operation in ("size-invalid-path", "unicode-invalid-scalar"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "filesystem boundary did not reject " + operation)
        elif task in ("cxlib-regex-compile-owned", "cxlib-regex-match-owned", "cxlib-regex-budget-owned",
                      "cxlib-regex-iteration-owned", "cxlib-regex-replace-owned", "cxlib-regex-token-owned", "cxlib-regex-module"):
            source = {"cxlib-regex-compile-owned": "regex_compile_owned_unit.cpp",
                      "cxlib-regex-match-owned": "regex_match_owned_unit.cpp",
                      "cxlib-regex-budget-owned": "regex_budget_owned_unit.cpp",
                      "cxlib-regex-iteration-owned": "regex_iteration_owned_unit.cpp",
                      "cxlib-regex-replace-owned": "regex_replace_owned_unit.cpp",
                      "cxlib-regex-token-owned": "regex_token_owned_unit.cpp",
                      "cxlib-regex-module": "runtime_regex_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-rtti",
                      "-fno-builtin", "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-regex-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-regex-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-rtti"]
            self.invoke([*common, "regex_error_guards.cpp", "-o", EXE])
            for operation in ("parse-error", "budget-error"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "native regex boundary did not reject " + operation)
        elif task in ("cxlib-wctype-owned", "cxlib-strings-owned", "cxlib-stdbit-owned", "cxlib-stdckdint-owned",
                      "cxlib-ratio-owned", "cxlib-source-location-owned", "cxlib-numeric-owned", "cxlib-charconv-float-owned",
                      "cxlib-library26-module"):
            source = {"cxlib-wctype-owned": "wctype_owned_unit.cpp",
                      "cxlib-strings-owned": "strings_owned_unit.cpp",
                      "cxlib-stdbit-owned": "stdbit_owned_unit.cpp",
                      "cxlib-stdckdint-owned": "stdckdint_owned_unit.cpp",
                      "cxlib-ratio-owned": "ratio_owned_unit.cpp",
                      "cxlib-source-location-owned": "source_location_owned_unit.cpp",
                      "cxlib-numeric-owned": "numeric_owned_unit.cpp",
                      "cxlib-charconv-float-owned": "charconv_float_owned_unit.cpp",
                      "cxlib-library26-module": "runtime_library26_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-rtti",
                      "-fno-builtin", "-I", str(ROOT / "special")]
            objects = []
            if task == "cxlib-library26-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
                source = str(ROOT / "special" / source)
            else:
                source = str(ROOT / source)
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-locale-classic-owned", "cxlib-locale-facet-owned", "cxlib-locale-stream-owned",
                      "cxlib-locale-format-owned", "cxlib-ios-failure-owned", "cxlib-locale-module",
                      "cxlib-quoted-owned", "cxlib-quoted-module", "cxlib-ios-state-owned", "cxlib-ios-state-module",
                      "cxlib-istream-hex-owned", "cxlib-istream-hex-module", "cxlib-stream-transfer-owned", "cxlib-stream-transfer-module"):
            source = {"cxlib-locale-classic-owned": "locale_classic_owned_unit.cpp",
                      "cxlib-locale-facet-owned": "locale_facet_owned_unit.cpp",
                      "cxlib-locale-stream-owned": "locale_stream_owned_unit.cpp",
                      "cxlib-locale-format-owned": "locale_format_owned_unit.cpp",
                      "cxlib-ios-failure-owned": "ios_failure_owned_unit.cpp",
                      "cxlib-locale-module": "runtime_locale_module_unit.cpp",
                      "cxlib-quoted-owned": "quoted_owned_unit.cpp",
                      "cxlib-quoted-module": "runtime_quoted_module_unit.cpp",
                      "cxlib-ios-state-owned": "ios_state_owned_unit.cpp",
                      "cxlib-ios-state-module": "runtime_ios_state_module_unit.cpp",
                      "cxlib-istream-hex-owned": "istream_hex_owned_unit.cpp",
                      "cxlib-istream-hex-module": "runtime_istream_hex_module_unit.cpp",
                      "cxlib-stream-transfer-owned": "stream_transfer_owned_unit.cpp",
                      "cxlib-stream-transfer-module": "runtime_stream_transfer_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-rtti",
                      "-fno-builtin", "-I", str(ROOT / "special")]
            objects = []
            if task in ("cxlib-locale-module", "cxlib-quoted-module", "cxlib-ios-state-module", "cxlib-istream-hex-module", "cxlib-stream-transfer-module"):
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task == "cxlib-locale-error-guards":
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "-fno-exceptions", "-fno-rtti"]
            self.invoke([*common, "locale_error_guards.cpp", "-o", EXE])
            for operation in ("name-unsupported", "facet-missing"):
                require(self.invoke([operation], program=True).strip() == "rejected",
                        "native locale boundary did not reject " + operation)
        elif task == "cxlibc-values":
            self.invoke(["--runtime=freestanding", "-std=c++29", self.opt, "-Werror", "runtime_values.cpp", "-o", EXE])
            self.invoke([], program=True)
        elif task.startswith("cxc-cleanup-elements-"):
            source = {"cxc-cleanup-elements-arguments": "cleanup_element_arguments.cpp",
                      "cxc-cleanup-elements-constructor": "cleanup_element_constructor.cpp",
                      "cxc-cleanup-elements-scope": "cleanup_element_scope.cpp",
                      "cxc-cleanup-elements-argument-stack": "cleanup_element_arguments_stack.cpp"}[task]
            # Exercise the typed native lowering, without a host-reference run.
            self.invoke(["--backend=native", "--internal-link", "-std=c++29", self.opt,
                         source, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlibc-basic-math", "cxlibc-math-minmax", "cxlibc-strings",
                      "cxlibc-wide-string", "cxlibc-calendar-format", "cxlibc-environment",
                      "cxlib-std-sync-values", "cxlib-std-numeric-module"):
            source = {"cxlibc-basic-math": "basic_math_unit.cpp",
                      "cxlibc-math-minmax": "math_minmax_unit.cpp",
                      "cxlibc-strings": "libc_strings_unit.cpp",
                      "cxlibc-wide-string": "wide_string_unit.cpp",
                      "cxlibc-calendar-format": "calendar_format_unit.cpp",
                      "cxlibc-environment": "environment_unit.cpp",
                      "cxlib-std-sync-values": "std_sync_values_unit.cpp",
                      "cxlib-std-numeric-module": "std_numeric_module_unit.cpp"}[task]
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-fno-builtin", "-Werror"]
            objects = []
            if task == "cxlib-std-numeric-module":
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
            if task == "cxlibc-environment":
                self.env["CX_UNIT_ENV_VALUE"] = "cx-runtime-environment"
            self.invoke([*common, source, *objects, "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlibc-time-utc", "cxlibc-utf8-stream"):
            runtime = ROOT.parent / "runtime"
            common = ["--runtime=freestanding", "-std=c++29", self.opt,
                      "-I", str(runtime / "include"), "-Werror"]
            if task == "cxlibc-time-utc":
                self.invoke([*common, "-Dcxcrt_realtime_ns=cx_time_test_realtime_ns",
                             "time_utc_unit.cpp", str(runtime / "time_utc.cpp"),
                             str(runtime / "calendar.cpp"), "-o", EXE])
            else:
                self.invoke([*common, "utf8_stream_unit.cpp", str(runtime / "utf8_stream.cpp"),
                             "-o", EXE])
            self.invoke([], program=True)
        elif task in ("cxlib-chrono-values", "cxlib-chrono-guards", "cxlib-chrono-module",
                      "cxlib-chrono-wait", "cxlib-chrono-wait-module", "cxlib-chrono-core-loop"):
            common = ["--runtime=freestanding", "-std=c++29", self.opt, "-Werror"]
            source = {"cxlib-chrono-values": "chrono_unit.cpp",
                      "cxlib-chrono-guards": "chrono_guard.cpp",
                      "cxlib-chrono-module": "chrono_module_unit.cpp",
                      "cxlib-chrono-wait": "chrono_wait_until.cpp",
                      "cxlib-chrono-wait-module": "chrono_wait_until.cpp",
                      "cxlib-chrono-core-loop": "chrono_core_loop.cpp"}[task]
            objects = []
            if task in ("cxlib-chrono-values", "cxlib-chrono-guards"):
                objects.append(str(ROOT.parent / "runtime/chrono.cpp"))
            if task in ("cxlib-chrono-module", "cxlib-chrono-wait-module"):
                common.append("-fmodules")
                module = self.cx.parents[1] / "include/c++/17.0.0/cx/std.cppm"
                self.invoke([*common, "-x", "c++", "-c", str(module), "-o", "std.o"])
                objects.append("std.o")
                if task == "cxlib-chrono-wait-module":
                    common.append("-DAS_MODULE")
            if task == "cxlib-chrono-core-loop":
                common.extend(["-I", str(self.cx_support)])
            self.invoke([*common, source, *objects, "-o", EXE])
            if task == "cxlib-chrono-guards":
                for mode in ("s", "m", "r", "p", "n"):
                    name = self.folder / EXE
                    self.commands.append([name.name, mode])
                    result = subprocess.run([name, mode], cwd=self.folder, env=self.env,
                                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                            stdin=subprocess.DEVNULL, timeout=15)
                    require(result.returncode != 0, "clock guard returned normally: " + mode)
            else:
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
    parser.add_argument('--cx-support', type=Path, help="CX support include directory for the Core chrono consumer")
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
        special += ['cpp2-inventory', 'cpp2-forwarding', 'iso-identifiers', 'host-default', 'runtime', 'freestanding', 'cxcrt', 'cxcrt-division', 'cxcrt-guards', 'cxlib-23', 'cxlib-29', 'cxlib-headers', 'cxlib-standard-headers', 'cxlib-guards', 'extensions', 'extension-headers', 'std26', 'module', 'module-header-merge', 'concept-module', 'private-fragment', 'private-scan', 'scalar-list', 'compile-headers', 'hive-cross', 'container-cross', 'stream-char', 'std-module', 'contract-split', 'response']
        special.extend(["host-extension-plan", "cxclinker", "cxlibc-alloc", "cxlibc-stdio", "cxlibc-integer-format",
                        "cxlibc-stdio-format", "cxlibc-stdio-module", "cxlibc-values", "cxcunwind", "cxlib-owners-thread", "cxcrt-thread-tls",
                        "cxlib-thread-api", "cxlib-thread-module-23", "cxlib-thread-module-29",
                        "cxlib-condition-23", "cxlib-condition-29", "cxlib-condition-guards",
                        "cxlib-coordination-guards",
                        "cxlib-condition-module-23", "cxlib-condition-module-29"])
        special.extend(["cxlibc-math-scale", "cxlibc-math-remainder", "cxlibc-math-sqrt",
                        "cxlibc-math-next", "cxlibc-float-parse", "cxlibc-utf32",
                        "cxlibc-calendar-parse", "cxlibc-stdio-line", "cxlibc-text-module"])
        special.extend(["cxlibc-math-exp", "cxlibc-math-log", "cxlibc-math-trig",
                        "cxlib-array-owned", "cxlib-optional-owned", "cxlib-owned-math-module"])
        special.extend(["cxlibc-math-geometry", "cxlibc-math-inverse",
                        "cxlib-variant-owned", "cxlib-span-owned", "cxlib-variant-span-module"])
        special.extend(["cxlib-string-view-owned", "cxlib-expected-owned",
                        "cxlib-charconv-integer-owned", "cxlib-text-expected-module"])
        special.extend(["cxlib-function-owned", "cxlib-deque-owned", "cxlib-function-deque-module"])
        special.extend(["cxlib-move-only-function-owned", "cxlib-unordered-map-owned",
                        "cxlib-unordered-set-owned", "cxlib-move-unordered-module"])
        special.extend(["cxlib-shared-mutex-owned", "cxlib-semaphore-owned",
                        "cxlib-shared-semaphore-module"])
        special.extend(["cxlib-future-owned", "cxlib-shared-future-owned",
                        "cxlib-future-thread-exit", "cxlib-future-module"])
        special.extend(["cxlib-packaged-task-owned", "cxlib-packaged-task-reset",
                        "cxlib-packaged-task-thread-exit", "cxlib-packaged-task-module"])
        special.extend(["cxlib-async-deferred", "cxlib-async-native", "cxlib-async-lifetime",
                        "cxlib-async-launch-boundary", "cxlib-async-module"])
        special.extend(["cxlib-latch-owned", "cxlib-barrier-phases", "cxlib-barrier-completion",
                        "cxlib-latch-barrier-module"])
        special.extend(["cxlib-timed-mutex-owned", "cxlib-recursive-mutex-owned",
                        "cxlib-recursive-timed-mutex-owned", "cxlib-mutex-variants-module"])
        special.extend(["cxlib-stop-token-owned", "cxlib-stop-callback-owned", "cxlib-stop-callback-concurrency",
                        "cxlib-jthread-owned", "cxlib-condition-stop-wait", "cxlib-stop-jthread-module"])
        special.extend(["cxlib-memory-resource-owned", "cxlib-polymorphic-allocator-owned",
                        "cxlib-monotonic-resource-owned", "cxlib-pmr-containers", "cxlib-pmr-module",
                        "cxlib-pmr-error-guards"])
        special.extend(["cxlib-pmr-pool-owned", "cxlib-pmr-sync-pool", "cxlib-pmr-pool-module",
                        "cxlib-pmr-pool-error-guards"])
        special.extend(["cxlib-mdspan-extents", "cxlib-mdspan-layout", "cxlib-mdspan-view",
                        "cxlib-mdspan-module", "cxlib-mdspan-error-guards"])
        special.extend(["cxlib-flat-set-owned", "cxlib-flat-map-owned", "cxlib-flat-container-failure",
                        "cxlib-flat-containers-module", "cxlib-flat-container-guards"])
        special.extend(["cxlib-bitset-fixed", "cxlib-bitset-shifts", "cxlib-bitset-text",
                        "cxlib-bitset-module", "cxlib-bitset-error-guards"])
        special.extend(["cxlib-inplace-vector-owned", "cxlib-inplace-vector-lifetime",
                        "cxlib-inplace-vector-failure", "cxlib-inplace-vector-module",
                        "cxlib-inplace-vector-error-guards"])
        special.extend(["cxlib-stack-queue-owned", "cxlib-priority-queue-owned", "cxlib-container-adaptor-lifetime",
                        "cxlib-container-adaptor-failure", "cxlib-container-adaptors-module",
                        "cxlib-container-adaptor-error-guards"])
        special.extend(["cxlib-list-owned", "cxlib-forward-list-owned", "cxlib-linked-splice-sort",
                        "cxlib-linked-lifetime-failure", "cxlib-linked-containers-module",
                        "cxlib-linked-container-error-guards"])
        special.extend(["cxlib-streambuf-owned", "cxlib-sstream-owned", "cxlib-ostream-format-owned",
                        "cxlib-istream-format-owned", "cxlib-istream-unformatted-owned",
                        "cxlib-iostream-stdio-owned", "cxlib-streams-module", "cxlib-stream-error-guards"])
        special.extend(["cxlib-complex-owned", "cxlib-random-engines-owned", "cxlib-random-distributions-owned",
                        "cxlib-function-ref-owned", "cxlib-copyable-function-owned", "cxlib-generator-owned",
                        "cxlib-indirect-owned", "cxlib-valarray-owned", "cxlib-next-library-module",
                        "cxlib-generator-elements-of-owned", "cxlib-shared-const-object-owned"])
        special.extend(["cxlib-fstream-binary-owned", "cxlib-fstream-modes-owned", "cxlib-fstream-move-owned", "cxlib-fstream-module"])
        special.extend(["cxlib-syncstream-owned", "cxlib-syncstream-lifetime-error", "cxlib-syncstream-threads", "cxlib-syncstream-module"])
        special.extend(["cxlib-any-owned", "cxlib-spanstream-owned", "cxlib-bit-owned", "cxlib-format-owned",
                        "cxlib-linalg-owned", "cxlib-hive-owned", "cxlib-numbers-owned",
                        "cxlib-library24-module", "cxlib-library24-error-guards", "cxlib-format-dynamic-args-owned"])
        special.extend(["cxlib-stdexcept-owned", "cxlib-system-error-owned", "cxlib-filesystem-path-owned",
                        "cxlib-filesystem-operations-owned", "cxlib-filesystem-directory-owned", "cxlib-filesystem-module", "cxlib-filesystem-error-guards"])
        special.extend(["cxlib-regex-compile-owned", "cxlib-regex-match-owned", "cxlib-regex-budget-owned",
                        "cxlib-regex-iteration-owned", "cxlib-regex-replace-owned", "cxlib-regex-token-owned", "cxlib-regex-module", "cxlib-regex-error-guards"])
        special.extend(["cxlib-wctype-owned", "cxlib-strings-owned", "cxlib-stdbit-owned", "cxlib-stdckdint-owned",
                        "cxlib-ratio-owned", "cxlib-source-location-owned", "cxlib-numeric-owned",
                        "cxlib-charconv-float-owned", "cxlib-library26-module"])
        special.extend(["cxlib-locale-classic-owned", "cxlib-locale-facet-owned", "cxlib-locale-stream-owned",
                        "cxlib-locale-format-owned", "cxlib-ios-failure-owned", "cxlib-locale-module", "cxlib-locale-error-guards",
                        "cxlib-quoted-owned", "cxlib-quoted-module", "cxlib-ios-state-owned", "cxlib-ios-state-module",
                        "cxlib-istream-hex-owned", "cxlib-istream-hex-module", "cxlib-stream-transfer-owned", "cxlib-stream-transfer-module"])
        special.extend(["cxlibc-basic-math", "cxlibc-math-minmax", "cxlibc-strings", "cxlibc-wide-string",
                        "cxlibc-calendar-format", "cxlibc-environment", "cxlibc-time-utc",
                        "cxlibc-utf8-stream", "cxlib-std-sync-values", "cxlib-std-numeric-module", "cxlib-chrono-values", "cxlib-chrono-guards",
                        "cxlib-chrono-module", "cxlib-chrono-wait", "cxlib-chrono-wait-module"])
        special.extend(RUNTIME32_CASES)
        if args.cx_support:
            special.append("cxlib-chrono-core-loop")
        special += ["cxlib-charconv-" + std for std in ("23", "26", "29")]
        if sys.platform == "linux":
            special.append("relocated-sysroot")
            special.extend(["cxc-cleanup-elements-arguments", "cxc-cleanup-elements-constructor",
                            "cxc-cleanup-elements-scope", "cxc-cleanup-elements-argument-stack"])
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
