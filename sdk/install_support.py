#!/usr/bin/env python3
"""Materialize pinned CXC library components without network or system installation."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil

ROOT = Path(__file__).resolve().parent
VENDOR = ROOT / "vendor"


def verify():
    packages = json.loads((VENDOR / "sources.json").read_text())
    for item in packages:
        path = VENDOR / item["project"]
        digest = hashlib.sha256()
        for child in sorted(path.rglob("*"), key=lambda f: f.as_posix()):
            if child.is_symlink():
                raise RuntimeError(f"symlink in vendored headers: {child}")
            if not child.is_file():
                continue
            digest.update(child.relative_to(path).as_posix().encode() + b"\0")
            digest.update(hashlib.sha256(child.read_bytes()).digest())
        if digest.hexdigest() != item["treeSha256"]:
            raise RuntimeError(f"incorrect vendor source tree: {item['project']}")
    return packages


def put(dest, content):
    data = content.encode() if isinstance(content, str) else content
    if not dest.is_file() or dest.read_bytes() != data:
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)


def once(src, before, after):
    if src.count(before) != 1:
        raise ValueError(f"expected exactly one occurrence of {before[:70]!r}")
    return src.replace(before, after)


def add_hive(include):
    # zlib license. Keep the copyright and mark the adapted source.
    src = (VENDOR / "plf_hive/plf_hive.h").read_text()
    src = once(src, "#define __cpp_lib_hive\n", """
#include <memory_resource>
#include <ranges>
#define __glibcxx_want_hive
#include <bits/version.h>
""")
    src = once(src, "static constexpr hive_limits block_capacity_hard_limits() noexcept", """
    static constexpr bool is_within_hard_limits(hive_limits lim) noexcept
    {
        constexpr auto hard = block_capacity_hard_limits();
        return hard.min <= lim.min && lim.min <= lim.max && lim.max <= hard.max;
    }
    static constexpr hive_limits block_capacity_hard_limits() noexcept""")
    src = once(src, "iterator get_iterator(const pointer element_pointer) noexcept",
               "iterator get_iterator(const_pointer element_pointer) noexcept")
    src = once(src, "return get_it<false>(element_pointer);",
               "return get_it<false>(const_cast<pointer>(element_pointer));")
    # The implicit fill guide must not instantiate allocator_traits<hive_limits>
    # when selecting a CTAD overload for from_range + block limits.
    src = src.replace("const allocator_type &alloc", "const std::type_identity_t<allocator_type> &alloc")
    src = once(src, "// Used by std::erase_if() overload below:", """
template<std::input_iterator It, class A = std::allocator<std::iter_value_t<It>>>
    requires requires { typename A::value_type; }
    hive(It, It, A = A()) -> hive<std::iter_value_t<It>, A>;
template<std::input_iterator It, class A = std::allocator<std::iter_value_t<It>>>
    hive(It, It, hive_limits, A = A()) -> hive<std::iter_value_t<It>, A>;
template<std::ranges::input_range R, class A = std::allocator<std::ranges::range_value_t<R>>>
    requires requires { typename A::value_type; }
    hive(std::from_range_t, R&&, A = A()) -> hive<std::ranges::range_value_t<R>, A>;
template<std::ranges::input_range R, class A = std::allocator<std::ranges::range_value_t<R>>>
    hive(std::from_range_t, R&&, hive_limits, A = A()) -> hive<std::ranges::range_value_t<R>, A>;

// Used by std::erase_if() overload below:""")
    src = once(src, "template <class element_type, class allocator_type>\n\ttypename plf::hive<element_type, allocator_type>::size_type erase(plf::hive<element_type, allocator_type> &container, const element_type &value)",
               "template <class element_type, class allocator_type, class U = element_type>\n\ttypename plf::hive<element_type, allocator_type>::size_type erase(plf::hive<element_type, allocator_type> &container, const U &value)")
    src = once(src, "return erase_if(container, plf::hive_eq_to<element_type>(value));",
               "return std::erase_if(container, [&value](const element_type& x) { return x == value; });")
    src = src.replace("PLF_HIVE_H", "_CXC_PLF_HIVE_H").replace("PLF_HIVE_EXCEPTIONS_SUPPORT", "_CXC_HIVE_EXCEPTIONS")
    src = re.sub(r"\bplf(?=::|\s*\n\{)", "__cxc_hive", src)
    put(include / "hive", """// CXC adaptation of Matthew Bentley's PLF Hive. Altered for [hive.syn].
// The original notice follows. See share/cxc/licenses for provenance.
#pragma once
#pragma GCC system_header
#if __cplusplus > 202302L
""" + src + """
namespace std {
  using ::__cxc_hive::hive;
  using ::__cxc_hive::hive_limits;
  namespace pmr {
    template<class T> using hive = std::hive<T, polymorphic_allocator<T>>;
  }
}
#endif
""")


def add_execution(include):
    base = VENDOR / 'stdexec/include'
    private = include / "bits/cxc"
    put(private / "execution_config.h", """// CXC binding to the Apache-2.0 WITH LLVM-exception reference implementation.
#pragma once
#pragma GCC system_header
#define _CXC_STDEXEC_NAMESPACE std::execution
#define _CXC_STDEXEC_PARALLEL_SCHEDULER_HEADER_ONLY 1
""")
    for path in sorted(base.rglob("*.hpp")):
        src = path.read_text(encoding='utf-8-sig')
        # GCC 17 has oneDPL policy names. They are already present when
        # <execution> enters this header, including on the UCRT target.
        if path.name == "__this_thread.hpp":
            # The Windows branch otherwise reenters <stop_token> via <thread>.
            src = once(src, "include <thread>", "include <bits/std_thread.h>")
        if path.name == "__execution_legacy.hpp":
            src = once(src, "defined(__GLIBCXX__) && __has_include(<pstl/execution_defs.h>)", "0")
        # Make lookup independent of ADL across a named module boundary.
        if path.name == "__meta.hpp":
            anchor = "  template <class _Set, class... _Ts>\n  using __mset_insert"
            src = once(src, anchor, "  using __set::operator+;\n  using __set::operator%;\n" + anchor)
        # Keep private includes and configuration independent of user stdexec.
        src = re.sub(r'(#\s*include\s+[<"])(stdexec|exec)/', r'\1bits/cxc/\2/', src)
        src = re.sub(r'\bSTDEXEC', '_CXC_STDEXEC', src)
        src = re.sub(r'\bexec(?=::|\s*=\s*experimental::execution;)', '__cxc_exec', src)
        src = src.replace('experimental::execution', '__cxc_experimental::execution')
        put(private / path.relative_to(base),
            '// Adapted by CXC for the libstdc++ execution and stop token headers.\n'
            '#pragma GCC system_header\n' + src)


def linalg_requirements(text):
    marker = 'MDSPAN_TEMPLATE_REQUIRES('
    pieces = []
    while marker in text:
        prefix, text = text.split(marker, 1)
        depth = 1
        for j, char in enumerate(text):
            depth += (char == '(') - (char == ')')
            if depth == 0:
                break
        args, constraint = text[:j].split("/* requires */", 1)
        pieces.append(prefix + "template<" + args.rstrip().removesuffix(',') +
                      ">\n  requires (" + constraint.strip() + ")")
        text = text[j + 1:]
    return ''.join(pieces) + text


def stable_norm(src, name):
    # The protected sum includes |init|^2. Use the wider component type for
    # accumulation, even for complex inputs, and never square unscaled data.
    pos = src.index("Scalar " + name + "(\n  impl::inline_exec_t")
    start = src.index("\n{", pos)
    end = src.index("\n}", start)
    obj = 'A' if name.startswith("matrix_") else 'x'
    outer = 'for (IndexType j=0; j<A.extent(1); ++j)' if obj == 'A' else ''
    point = 'A[i,j]' if obj == 'A' else 'x[i]'
    body = f"""
{{
  using std::abs;
  using value_type = typename decltype({obj})::value_type;
  using real_type = std::common_type_t<decltype(abs(init)),decltype(abs(value_type{{}}))>;
  real_type scale{{}}, squares{{}};
  auto accumulate = [&](real_type value) {{
    if (value == 0 || std::isinf(scale)) return;
    if (std::isinf(value)) {{ scale = value; squares = 1; return; }}
    if (scale < value) {{
      auto f = scale / value;
      squares = 1 + squares*f*f;
      scale = value;
    }} else {{
      auto f = value / scale;
      squares += f*f;
    }}
  }};
  accumulate(abs(init));
  for (IndexType i=0; i<{obj}.extent(0); ++i)
    {outer}
      accumulate(abs(static_cast<value_type>({point})));
  return static_cast<Scalar>(scale * std::sqrt(squares));"""
    return src[:start] + body + src[end:]


def add_linalg(include):
    # Adapt stdBLAS to libstdc++'s standard (multi-subscripting) mdspan, keeping
    # the upstream scalar fallbacks and using native constrained templates.
    base = VENDOR / 'stdBLAS/include/experimental'
    out = include / "bits/cxc/blas"
    notice = ('// CXC adaptation of Kokkos stdBLAS to standard mdspan and C++26.\n'
              '#pragma GCC system_header\n')
    for path in sorted((base / "__p1673_bits").glob("*.hpp")):
        src = path.read_text(encoding='utf-8-sig')
        src = src.replace('#include <mdspan/mdspan.hpp>', '#include <mdspan>')
        src = src.replace('#include "__p1673_bits/linalg_config.h"', '#include "linalg_config.h"')
        src = src.replace('MDSPAN_IMPL_STANDARD_NAMESPACE', 'std')
        src = src.replace('namespace MDSPAN_IMPL_PROPOSED_NAMESPACE {',
                          'inline namespace __cxc_blas {')
        src = src.replace('MDSPAN_IMPL_PROPOSED_NAMESPACE', '__cxc_blas')
        for token, replacement in (('MDSPAN_IMPL_INLINE_VARIABLE', 'inline'),
                                   ('MDSPAN_IMPL_CONSTEXPR_14_DEFAULTED', 'constexpr'),
                                   ('MDSPAN_IMPL_CONSTEXPR_14', 'constexpr'),
                                   ('MDSPAN_FORCE_INLINE_FUNCTION', 'inline'),
                                   ('MDSPAN_INLINE_FUNCTION_DEFAULTED', ''),
                                   ('MDSPAN_INLINE_FUNCTION', 'inline')):
            src = src.replace(token, replacement)
        src = linalg_requirements(src)
        # An anonymous namespace makes these traits translation-unit local,
        # and thus unavailable through an imported module.
        src = re.sub(r'(?m)^namespace\s*\{', 'inline namespace __cxc_blas_traits {', src)
        src = re.sub(r'MDSPAN_IMPL_TRAIT\((\w+::\w+),\s*(\w+)\)', r'\1_v<\2>', src)
        # The reference uses call operators where the standard now uses [].
        src = re.sub(r'\b(x|y|z|X|Y|A|B|C|E|v1|v2|v)\( *([ijk0-9, +\-]+)\)', r'\1[\2]', src)
        if path.name == "blas1_matrix_frob_norm.hpp":
            src = stable_norm(src, "matrix_frob_norm")
        if path.name == "blas1_vector_norm2.hpp":
            src = stable_norm(src, "vector_two_norm")
        src = re.sub(r'\bLINALG_', '_CXC_LINALG_', src)
        src = re.sub(r'\bP1673_', '_CXC_P1673_', src)
        put(out / path.name, notice + src)
    put(out / "linalg_config.h", """#pragma once
#define _CXC_LINALG_HAS_EXECUTION 1
#define _CXC_LINALG_ENABLE_CONCEPTS 1
""")
    src = (base / "linalg").read_text()
    src = src.replace('"__p1673_bits/', '"bits/cxc/blas/').replace("LINALG_ENABLE_KOKKOS", "_CXC_LINALG_ENABLE_KOKKOS")
    put(include / "linalg", notice + """#pragma once
#if __cplusplus > 202302L
#include <mdspan>
#include <algorithm>
#include <numeric>
#include <complex>
#include <cmath>
#include <limits>
#include <utility>
#include <execution>
#define __glibcxx_want_linalg
#include <bits/version.h>
""" + src + '\n#include <bits/cxc/linalg_compat.h>\n#endif\n')


def mingw_exception_members(include):
    """Retain the constexpr bodies without defining the PE ABI symbols twice.

    GCC 17's constructors and what() already have gnu_inline. The eight
    defaulted copy/move members need the same rule on PE, where an imported
    module can instantiate a COMDAT before cow-stdexcept.o supplies the
    out-of-line ABI entry. An out-of-line call must use the matching library.
    """
    if not (include / "x86_64-w64-mingw32").is_dir():
        return
    header = include / "bits/stdexcept_except.h"
    if header.is_symlink() or not header.resolve().is_relative_to(include.resolve()):
        raise ValueError("invalid MinGW <stdexcept> implementation")
    text = header.read_text(encoding="utf-8")
    names = r"((?:logic_error|runtime_error)[^(\n]*\([^\n]*\) noexcept = default;)"
    prefix = r"    ((?:constexpr )?)"
    attribute = "    [[__gnu__::__gnu_inline__]]\n"
    if len(re.findall(r"(?m)^" + re.escape(attribute) + prefix + "inline " + names, text)) == 8:
        return
    text, count = re.subn(r"(?m)^" + prefix + names, attribute + r"    \1inline \2", text)
    if count != 8:
        raise ValueError("unexpected GCC 17 exception special members")
    put(header, text)


def manifest(prefix):
    """Tie every generated adapter and local standard header to its pinned sources."""
    include = prefix / "include/c++/17.0.0"
    overlays = [p for p in (ROOT / "libstdcxx").rglob("*") if p.is_file()]
    sources = [ROOT / "install_support.py", VENDOR / "sources.json", *overlays]
    outputs = [prefix / "share/cxc/licenses/sources.json",
               include / "bits/std.cc", include / "hive", include / "linalg",
               include / "ranges",
               *(include / p.relative_to(ROOT / "libstdcxx") for p in overlays),
               *(p for p in (include / "bits/cxc").rglob("*") if p.is_file())]

    if (include / "x86_64-w64-mingw32").is_dir():
        outputs.append(include / "bits/stdexcept_except.h")

    def inventory(base, paths):
        result = {}
        for path in paths:
            if (not path.is_file() or path.is_symlink() or
                    not path.resolve().is_relative_to(base.resolve())):
                raise ValueError("invalid library input " + str(path))
            result[path.relative_to(base).as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
        return result

    return {"schema": "cxc.library.v1", "sources": inventory(ROOT, sources),
            "files": inventory(prefix, outputs)}


def verify_installed(prefix):
    verify()
    marker = prefix / "share/cxc/library.json"
    if (marker.is_symlink() or not marker.resolve().is_relative_to(prefix.resolve()) or
            json.loads(marker.read_bytes()) != manifest(prefix)):
        raise ValueError("CXC library headers or generators changed. Rebuild the hosted SDK.")


def install(prefix, packages):
    include = prefix / "include/c++/17.0.0"
    if not (include / "bits/version.h").is_file():
        raise ValueError(f"expected a CXC GCC 17 prefix: {prefix}")
    for path in (ROOT / "libstdcxx").rglob("*"):
        if path.is_file():
            put(include / path.relative_to(ROOT / "libstdcxx"), path.read_bytes())
    licenses = prefix / "share/cxc/licenses"
    put(licenses / "sources.json", (VENDOR / "sources.json").read_bytes())
    for item in packages:
        put(licenses / (item["project"] + ".txt"),
            (VENDOR / item["project"] / item["license"]).read_bytes())
    mingw_exception_members(include)
    add_hive(include)
    add_execution(include)
    add_linalg(include)
    put(prefix / "share/cxc/library.json", json.dumps(manifest(prefix), sort_keys=True, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path, nargs="*")
    args = parser.parse_args()
    packages = verify()
    for prefix in args.prefix:
        install(prefix, packages)
