# CXC CPS tool delivery

The two native workspace mappings describe the actual `cxc`, `cxc-interpreter`
and `cxc-repl` package outputs as executable CPS components for Linux x86-64
and Windows x86-64 GNU. Each component has explicit Debug and Release
locations. Its build-internal compiler includes, definitions and static
dependencies remain private to the executable.

Build the three packages through the CXC workspace's dev and release entry
points. Retain their normal owning artifact reports. Use CX to export and
install the executable components, supplying the real reports.

```console
cx cps export-workspace --from . --installation examples/cps-self-use/workspace-windows-x64-gnu.json --artifacts REPORTS.json --destination installed
cx cps install-package --installation OBSERVED_EXPORT.json --artifacts REPORTS.json --destination installed
```

On Linux select `workspace-linux-x64.json`. The explicit installation output
can then be used to resolve the executable components through CPS. The engine
archives and runtime source/header distribution are provided through their own
SDK packages and require separate public interface and artifact mappings.

The native toolkit layout also installs the cxc-cpp2 translator and its public
headers alongside cxc, cxc-interpreter, cxc-repl and cxc-gpu-stage. The
Windows GNU native toolkit consumer uses the installed tools for ELF object
code, C/C++ interpretation, Cpp2 source mapping and Win64 COFF linking.
