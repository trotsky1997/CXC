# S27 Native SDK component selection and physical closure

The actual Linux x86-64 Native SDK has two exact declared installation
profiles, native-minimal (core driver, eight authored headers and genuine
runtime archive) and native-modular (the same core plus the independently
built cx.sdk BMI and relocatable object). No Hosted or external compiler,
system header fallback, arbitrary standard library, unsupported target,
or implicit module import is asserted. The declared optional component
set and actual validated selection are separate. In a modular profile,
a core-only query or normal consume does not even traverse optional
module directories or read their files; selected modules require the
whole declared core and both physical optional files.

The exact manifest parser accepts each profile's required file shape,
not unknown or partial coordinates, duplicate keys or changing a file's
component kind. Its order-independent check requires the actual
manifest target/version/driver/sysroot. Linux anchored no-follow handles
and same running ELF driver identity retain the earlier core boundary.
Explicit module selection opens only the two fixed paths from pinned
directories, reads their bounded complete regular file images (at most
1 MiB each), and invokes the existing Native BMI decoder and actual
ELF object/link-input validation.

The selected BMI must be cx.sdk, C++23, Linux x86-64, the exact two
genuine global C definition records cx_sdk_min and cx_sdk_max, each
i32(i32,i32) noexcept, real decoded coordinates, and no extra private
definitions. The object must provide exactly these two actual strong
default-visible callable nonempty text bodies, with nonoverlapping
ranges and checked physical section/symbol extents. Unsupported TLS,
process lifecycle material, unresolved nonlocal, unexpected mutable
global state, COMDAT or undeclared local functions are rejected. The
actual decoded export records and observed bytes/records are returned
only on accepted selection. This is a structural and typed interface
join, neither authentication nor a proof that arbitrary replacement
machine code has the original semantics. Actual SDK installation builds
the source and checks provider proof; actual explicit consumers still
use the existing validated Native importer/linker and no cross-body
Strict guarantee.

Direct unit dev/tests/native_sdk_module_discovery_unit.cpp reads genuine
installed modular BMI/object and exercises precise controlled path,
descriptor, typed record and non-executed object rejection.
Independent actual CLI dev/tests/native_s27_sdk_component_validation_cli.py
uses genuine installed variants and an owned small component fixture:
default/explicit selection, missing/symlink/nonregular component,
manifest profile/kind/target inconsistency, malformed optional file
rejected only when selected, and actual alternate provider edition/body
definition mismatch. No malformed material is executed. Full installed
component usage is separately exercised by the stage's real consumer
gates. Actual results await the one shared S27 production compiler build.

Reference: named module unit and attachment rules [module.unit]
https://eel.is/c++draft/module.unit ; explicit target components as a
toolchain distribution design reference
https://rust-lang.github.io/rustup/concepts/components.html .
