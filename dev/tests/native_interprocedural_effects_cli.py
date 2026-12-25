# SPDX-License-Identifier: Apache-2.0
"""Native compile-only program-local typed call effect closure and coverage gaps."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

SOURCE="""int leaf() { return 7; }
int middle() { return leaf(); }
int top() { return middle(); }
int ordinary_global = 0;
int set_global() { ordinary_global = 7; return ordinary_global; }
int global_wrapper() { return set_global(); }
int recursive(unsigned n) { if (n) return recursive(n-1); return 7; }
int recursive_wrapper(unsigned n) { return recursive(n); }
extern int opaque(int x) noexcept;
int external_wrapper(int x) { return opaque(x); }
int indirect_wrapper(int (*fn)(int), int x) { return fn(x); }
int param_leaf(int x) { return x ^ 3; }
int param_wrapper(int x) { return param_leaf(x); }
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    a=p.parse_args()
    with TemporaryDirectory(prefix="cxc-local-effects-") as tmp:
        root=Path(tmp)
        source=root/"effects.cpp"
        report=root/"facts.json"
        source.write_text(SOURCE)
        proc=subprocess.run([str(a.compiler.resolve(strict=True)),"--backend=native","--compile-device=cpu",
            "--target=linux","-std=c++23","-fsyntax-only","--emit-compile-facts="+str(report),str(source)],
            cwd=root,capture_output=True,text=True,timeout=40)
        print("actual native compile-facts",proc.returncode,repr(proc.stdout),repr(proc.stderr),flush=True)
        assert proc.returncode==0
        assert {x.name for x in root.iterdir()}=={"effects.cpp","facts.json"}
        facts=json.loads(report.read_text())
        assert facts["factsSchema"]=="cxc.lowir-facts.v1"
        assert "interproceduralEffects" in facts,"current actual driver has no program-local interprocedural summary"
        effect=facts["interproceduralEffects"]
        print("actual typed effect summary",json.dumps(effect,ensure_ascii=False,indent=2),flush=True)
        assert effect["scope"]=="program-local-direct-definitions" and effect["identity"]=="lowir-symbol-id"
        assert effect["propagation"]=="scc-definition-closure" and effect["instructionScope"]=="all-laid-out-blocks"
        assert effect["executionDevice"]=="cpu" and not effect["optimizationChanged"]
        symbols={row["name"]:row["symbol"] for row in facts["functions"]}
        rows={row["symbol"]:row for row in effect["functions"]}
        calls=effect["calls"]
        def get(name): return rows[symbols[name]]
        def reaches(name,expected):
            assert set(get(name)["reachableDefinitions"])=={symbols[x] for x in expected}
        def call(caller,line):
            actual=[edge for edge in calls if edge["caller"]==symbols[caller]]
            assert len(actual)==1,(caller,actual)
            edge=actual[0]
            assert edge["location"]["line"]==line and Path(edge["location"]["file"]).resolve()==source.resolve()
            return edge
        assert all(get(name)["bodyCoverageComplete"] for name in ("leaf","middle","top","set_global","global_wrapper","recursive","recursive_wrapper"))
        reaches("leaf",["leaf"])
        reaches("middle",["middle","leaf"])
        reaches("top",["top","middle","leaf"])
        for caller,callee,line in (("middle","leaf",2),("top","middle",3),("global_wrapper","set_global",6),("recursive","recursive",7),("recursive_wrapper","recursive",8)):
            edge=call(caller,line)
            assert edge["targetKind"]=="defined-function" and edge["callee"]==symbols[callee] and edge["usesLocalSummary"]
            assert not edge["unavailableDefinition"]
        top=get("top")
        assert not top["effects"]["mayReadNonlocalMemory"] and not top["effects"]["mayWriteNonlocalMemory"] and not top["effects"]["mayUnwind"]
        assert get("global_wrapper")["effects"]["mayWriteNonlocalMemory"] and get("global_wrapper")["effects"]["mayReadNonlocalMemory"]
        assert not get("global_wrapper")["intrinsic"]["mayWriteNonlocalMemory"]
        reaches("global_wrapper",["global_wrapper","set_global"])
        recursive=get("recursive")
        assert recursive["recursive"] and recursive["reachesRecursion"] and recursive["localCounts"]["calls"]==1
        reaches("recursive",["recursive"])
        reaches("recursive_wrapper",["recursive_wrapper","recursive"])
        assert not get("recursive_wrapper")["recursive"] and get("recursive_wrapper")["reachesRecursion"]
        external=call("external_wrapper",10)
        assert external["targetKind"]=="external-function" and external["boundaryPresent"] and not external["usesLocalSummary"]
        assert not external["mayUnwind"],external
        indirect=call("indirect_wrapper",11)
        assert indirect["targetKind"]=="indirect" and indirect["callee"] is None and not indirect["usesLocalSummary"]
        for name,edge in (("external_wrapper",external),("indirect_wrapper",indirect)):
            row=get(name)
            assert not row["bodyCoverageComplete"] and len(row["uncoveredCalls"])==1
            assert calls[row["uncoveredCalls"][0]]==edge
        assert not effect["bodyCoverageComplete"]
        # Parameterized lowering currently creates conservative unknown memory
        # effects. Keep this observation separate from the constant no-input
        # positive; do not require imprecision as a permanent invariant.
        assert get("param_wrapper")["bodyCoverageComplete"]
        reaches("param_wrapper",["param_wrapper","param_leaf"])
        param=call("param_wrapper",13)
        assert param["usesLocalSummary"] and param["callee"]==symbols["param_leaf"]
        print("actual parameter lowering observation",json.dumps(get("param_wrapper"),ensure_ascii=False))
        print("NATIVE_INTERPROCEDURAL_EFFECTS_CLI_PASS")
if __name__=="__main__":
    main()
