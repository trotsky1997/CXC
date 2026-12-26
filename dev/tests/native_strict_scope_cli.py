# SPDX-License-Identifier: Apache-2.0
"""Actual Native Strict lexical borrow and scalar-scope contract; no hosted fallback or unsafe execution."""
import argparse,json,subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path);p.add_argument("--directory",type=Path)
    a=p.parse_args()
    samples=Path(__file__).resolve().parent/"fixtures/native_strict_scope"
    with TemporaryDirectory() as temp:
        d=a.directory.resolve() if a.directory else Path(temp);d.mkdir(parents=True,exist_ok=True)
        profile=[a.compiler.resolve(),"--backend=native","--compile-device=cpu","-std=c++23"]
        observations={}
        def run(name,expected=None,line=None,column=None,presumed_file=None,runtime_exit=0,edition=23):
            src=d/(name+".cpp");src.write_bytes((samples/("edition-auto-copy.cpp" if name in ("edition-auto-copy-26","edition-auto-copy-29") else src.name)).read_bytes())
            report=d/(name+".jsonl");report.unlink(missing_ok=True)
            exe=d/name;exe.unlink(missing_ok=True)
            obj=d/(name+".o");obj.unlink(missing_ok=True)
            mode=[*profile[:-1],f"-std=c++{edition}"]
            cmd=[*map(str,mode),"--strict","--safety-report="+str(report),str(src)]
            # Native Strict admits one actual source object. Linking the
            # admitted object uses the ordinary Native linker, not a hosted
            # source compiler or a different safety frontend.
            cmd.extend(["-c","-o",str(obj)])
            r=subprocess.run(cmd,cwd=d,capture_output=True,timeout=60)
            (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr)
            assert report.is_file(),(name,r.returncode,r.stderr)
            events=[json.loads(row) for row in report.read_bytes().splitlines()]
            policy=next(e for e in events if e["kind"]=="policy")
            summary=next(e for e in reversed(events) if e["kind"]=="summary")
            assert policy["schema"]=="cxc.native.safety.v1" and policy["frontend"]=="CXCfronted" and policy["mode"]==1 and policy["backend"]=="native" and policy["scope"]=="native-runtime-scope-v1" and policy["fullStrict"] is False and policy["cxxEdition"]==edition,policy
            assert isinstance(summary["conversionChecks"],int) and summary["conversionChecks"]>=0
            assert isinstance(summary["selectedCallChecks"],int) and summary["selectedCallChecks"]>=0
            for counter in ("templateInstanceChecks","templateCallChecks","templateInstanceReuses","constraintSelectionChecks","specializationChecks","normalizedConstraintSelectionChecks","constantValueChecks","constantCallChecks","editionFeatureChecks","loopProofChecks","controlTransferChecks","objectLayoutChecks","objectLifetimeChecks","memberAccessChecks","objectCallChecks"):
                assert isinstance(summary[counter],int) and summary[counter]>=0,summary
            for counter in ("machineFunctions","machineInstructions","machineCodeBytes","machineBranchChecks",
                            "machineRelocationChecks","machineSectionChecks","machineSymbolChecks",
                            "machineMirInstructions","machinePrunedFunctions","objectBytes",
                            "abiFunctions","abiCalls","abiParameterChecks","abiReturnChecks","abiRegisterArguments",
                            "abiStackArguments","abiStackArgumentBytes","abiSymbolChecks","abiMangledSymbols","abiCLinkageSymbols",
                            "runtimeFunctionChecks","runtimeCallChecks","noexceptFunctionChecks","noexceptExpressionChecks"):
                assert isinstance(summary[counter],int) and summary[counter]>=0,summary
            assert isinstance(summary["validatedMachine"],bool) and isinstance(summary["validatedObject"],bool) and isinstance(summary["validatedABI"],bool),summary
            diagnostics=[e for e in events if e["kind"]=="diagnostic"]
            if expected is None:
                assert r.returncode==0 and summary["errors"]==0 and summary["unsafe"]==0 and summary["accepted"],(r.stderr,summary)
                assert summary["functions"]>0 and summary["initializedFunctions"]>0 and summary["typeIdentityChecks"]>0,summary
                assert summary["validatedMachine"] and summary["validatedObject"] and summary["validatedABI"],summary
                assert summary["abiFunctions"]==summary["machineFunctions"]+summary["machinePrunedFunctions"],summary
                assert summary["abiParameterChecks"]==summary["abiRegisterArguments"]+summary["abiStackArguments"],summary
                assert summary["abiStackArgumentBytes"]==summary["abiStackArguments"]*8,summary
                assert summary["abiReturnChecks"]>=summary["abiFunctions"] and summary["abiSymbolChecks"]==summary["machineFunctions"],summary
                assert 0<summary["machineFunctions"]<=summary["functions"],summary
                assert summary["machineInstructions"]>=summary["machineFunctions"] and summary["machineCodeBytes"]>=summary["machineInstructions"],summary
                assert summary["machineMirInstructions"]>0 and summary["machineSectionChecks"]>0 and summary["machineSymbolChecks"]>=summary["machineFunctions"],summary
                assert summary["objectBytes"]==obj.stat().st_size and summary["objectBytes"]>=summary["machineCodeBytes"],summary
                assert obj.read_bytes()[:4]==b"\x7fELF"
                linked=subprocess.run([*map(str,mode),str(obj),"-o",str(exe)],cwd=d,capture_output=True,timeout=60)
                (d/(name+".link.stdout")).write_bytes(linked.stdout);(d/(name+".link.stderr")).write_bytes(linked.stderr)
                assert linked.returncode==0 and exe.read_bytes()[:4]==b"\x7fELF",(name,linked.stderr)
                actual=subprocess.run([str(exe)],cwd=d,capture_output=True,timeout=20)
                (d/(name+".run.stdout")).write_bytes(actual.stdout);(d/(name+".run.stderr")).write_bytes(actual.stderr)
                assert actual.returncode==runtime_exit,(name,actual.returncode)
            else:
                assert r.returncode!=0 and not summary["accepted"] and not exe.exists() and not obj.exists(),(name,r.returncode,summary)
                assert not summary["validatedMachine"] and not summary["validatedObject"] and not summary["validatedABI"],summary
                found=[e for e in diagnostics if e.get("code")==expected and
                       Path(e.get("file","")).name==(presumed_file or src.name) and e.get("line")==line and e.get("column")==column and
                       e.get("unsupported")==(expected in ("CXN0001","CX3005","CX3007","CX3008"))]
                assert found,(name,diagnostics,r.stderr)
            observations[name]={"policy":policy,"summary":summary,"diagnostics":diagnostics}
        # Only verified admissible inputs execute. Rejected examples are
        # directly attempted as object compilation and must publish no object.
        for name in ("positive","first-byte-safe","branch-initialized","direct-call","safe-unary","safe-addition","readonly-local","scoped-readonly","lexical-shadow","branch-readonly","named-alias","typedef-using","qualified-readonly","repeated-same-alias","conversion-literals","conversion-bool","overload-exact","overload-converted-literal","conversion-unwrapped","conversion-wrapped","template-identity","template-reuse","template-two-types","template-transitive","template-readonly","constrained-type","constrained-head","constrained-trailing","constraint-subsumption","explicit-specialization","constrained-specialization","constexpr-value","constexpr-call","constexpr-reuse","consteval-call","consteval-nested","constexpr-negative-value","constexpr-runtime"):
            src=samples/(name+".cpp");ordinary=d/("ordinary-"+name)
            normal=subprocess.run([*map(str,profile),str(src),"-o",str(ordinary)],capture_output=True,timeout=60)
            (d/(name+".ordinary.stderr")).write_bytes(normal.stderr)
            assert normal.returncode==0 and ordinary.read_bytes()[:4]==b"\x7fELF",normal.stderr
            runtime_exit=42 if name=="safe-addition" else 0
            assert subprocess.run([str(ordinary)],capture_output=True,timeout=20).returncode==runtime_exit
            run(name,runtime_exit=runtime_exit)
        for name,exitcode,objects,members in (
                ("object-field-value",42,2,6),("object-partial-init",42,1,2),
                ("object-const-read",42,1,2),("object-loop-init",42,1,1),
                ("first-byte-class",7,1,1)):
            run(name,runtime_exit=exitcode)
            summary=observations[name]["summary"]
            assert (summary["objectLayoutChecks"],summary["objectLifetimeChecks"],summary["memberAccessChecks"],summary["objectCallChecks"])==(1,objects,members,0),summary
        for name,code,line,column in (
                ("object-uninitialized-field","CXN1003",5,12),("object-branch-field","CXN1003",5,12),
                ("object-copy","CXN0001",4,5),("object-member-escape","CX2004",4,12),
                ("object-member-borrow","CXN0001",4,5),("object-first-byte-union","CXN0001",2,13),
                ("object-bitfield","CXN0001",1,1),("object-unknown-ctor","CXN0001",1,1),
                ("object-unknown-dtor","CXN0001",1,1),("object-virtual-dispatch","CXN0001",1,1),
                ("object-slicing","CXN0001",2,1),("object-loop-uninit","CXN0001",4,9),
                ("object-incomplete-brace","CXN0001",3,5)):
            run(name,code,line,column)
        for name,edition,exitcode,loops,transfers in (
                ("cfg-loop-local-init",23,42,1,0),("cfg-counted",23,42,1,1),("cfg-do-init",23,42,1,1),
                ("cfg-named-jumps",29,42,2,2),("loop-unsupported",23,0,1,0)):
            run(name,runtime_exit=exitcode,edition=edition)
            summary=observations[name]["summary"]
            assert (summary["loopProofChecks"],summary["controlTransferChecks"])==(loops,transfers),summary
        for name,edition,code,line,column in (
                ("cfg-zero-uninit",23,"CXN1003",4,12),
                ("cfg-break-uninit",23,"CXN1003",7,12),
                ("cfg-named-uninit",29,"CXN1003",9,12),
                ("cfg-loop-local-uninit",23,"CXN0001",4,9),
                ("cfg-loop-mutated",23,"CXN0001",3,9),
                ("cfg-loop-unknown-bound",23,"CXN0001",2,5),
                ("cfg-loop-budget",23,"CXN0001",3,9),
                ("cfg-loop-unsafe-arithmetic",23,"CXN0001",4,15),
                ("cfg-loop-guard-alias",23,"CXN0001",3,9),
                ("cfg-unproved-while",23,"CXN0001",3,5),
                ("cfg-goto",23,"CXN0001",2,5)):
            run(name,code,line,column,edition=edition)
        for name,checks in (("edition-auto-copy",2),("edition-alias-init",1),("edition-if-consteval",1),("edition-if-not-consteval",1)):
            run(name,runtime_exit=42)
            assert observations[name]["summary"]["editionFeatureChecks"]==checks,observations[name]
            if name.startswith("edition-if-"):
                assert observations[name]["summary"]["constantCallChecks"]==1,observations[name]
        # S21 physical integer range proof genuinely admits this exact prior
        # locally initialized value: its unchanged source must execute 3.
        run("edition-auto-unsafe",runtime_exit=3)
        assert observations["edition-auto-unsafe"]["summary"]["integerRuleChecks"]==observations["edition-auto-unsafe"]["summary"]["integerRuleProved"]==1
        for name,code,line,column in (("edition-auto-uninit","CXN1003",3,17),
                                     ("edition-alias-unsupported","CXN0001",2,9),
                                     ("edition-if-runtime-uninit","CXN1003",3,26),
                                     ("edition-if-runtime-unsafe","CXN0001",3,19),
                                     ("edition-if-fallthrough","CXN0001",1,1)):
            run(name,code,line,column)
        run("edition-delete-reason",runtime_exit=42,edition=26)
        assert observations["edition-delete-reason"]["summary"]["editionFeatureChecks"]==1
        # Each newer edition independently compiles, safely links and runs the
        # admitted C++23 operation; no claim of full newer standard support.
        for edition in (26,29):
            name=f"edition-auto-copy-{edition}"
            (d/(name+".cpp")).write_bytes((samples/"edition-auto-copy.cpp").read_bytes())
            run(name,runtime_exit=42,edition=edition)
            assert observations[name]["summary"]["editionFeatureChecks"]==2
        assert observations["branch-initialized"]["summary"]["initializedFunctions"]==2
        assert observations["direct-call"]["summary"]["functions"]==2
        for name in ("readonly-local","scoped-readonly","lexical-shadow","branch-readonly"):
            assert observations[name]["summary"]["closedAliasReads"]>=1,observations[name]
        assert observations["lexical-shadow"]["summary"]["referenceBindings"]==2
        assert observations["branch-readonly"]["summary"]["referenceBindings"]==2
        for name in ("named-alias","typedef-using","qualified-readonly","repeated-same-alias"):
            summary=observations[name]["summary"]
            assert summary["typeIdentityChecks"]>summary["lookupIdentityChecks"]>0,summary
        assert observations["qualified-readonly"]["summary"]["closedAliasReads"]>=1
        for name in ("conversion-literals","conversion-bool","overload-exact","overload-converted-literal","conversion-unwrapped","conversion-wrapped"):
            assert observations[name]["summary"]["conversionChecks"]>0,observations[name]
        assert observations["overload-exact"]["summary"]["selectedCallChecks"]==3
        assert observations["overload-converted-literal"]["summary"]["selectedCallChecks"]==1
        assert observations["conversion-unwrapped"]["summary"]["conversionChecks"]==observations["conversion-wrapped"]["summary"]["conversionChecks"]
        for name,instances,calls,reuses in (("template-identity",1,1,0),("template-reuse",1,3,2),
                                           ("template-two-types",2,2,0),("template-transitive",2,2,0),
                                           ("template-readonly",1,1,0)):
            summary=observations[name]["summary"]
            assert (summary["templateInstanceChecks"],summary["templateCallChecks"],summary["templateInstanceReuses"])==(instances,calls,reuses),summary
        assert observations["template-readonly"]["summary"]["closedAliasReads"]>=1
        for name,checks,instances,specializations in (("constrained-type",2,1,0),("constrained-head",1,1,0),
                                                      ("constrained-trailing",1,1,0),("constraint-subsumption",1,1,0),
                                                      ("explicit-specialization",0,1,1),("constrained-specialization",1,0,1)):
            summary=observations[name]["summary"]
            assert (summary["constraintSelectionChecks"],summary["templateInstanceChecks"],summary["specializationChecks"])==(checks,instances,specializations),summary
        assert observations["constrained-type"]["summary"]["templateInstanceReuses"]==1
        assert observations["constraint-subsumption"]["summary"]["normalizedConstraintSelectionChecks"]==1
        for name,values,calls in (("constexpr-value",1,0),("constexpr-call",1,1),("constexpr-reuse",2,2),
                                  ("consteval-call",1,1),("consteval-nested",2,1),("constexpr-negative-value",1,0),
                                  ("constexpr-runtime",0,0)):
            summary=observations[name]["summary"]
            assert (summary["constantValueChecks"],summary["constantCallChecks"])==(values,calls),summary
        # The consteval definition is not fabricated as a runtime CFG body.
        assert observations["consteval-call"]["summary"]["functions"]==1
        assert observations["consteval-call"]["summary"]["initializedFunctions"]==1
        for name in ("constexpr-call","constexpr-reuse"):
            scope=observations[name]["summary"]
            assert (scope["sourceFunctionsChecked"],scope["functions"],scope["initializedFunctions"],scope["constantOnlyFunctions"])==(2,1,1,1),scope
        runtime=observations["constexpr-runtime"]["summary"]
        assert (runtime["sourceFunctionsChecked"],runtime["functions"],runtime["initializedFunctions"],runtime["constantOnlyFunctions"])==(2,2,2,0),runtime
        for name,code,line,column in [
            ("constexpr-body-unsafe","CXN0001",3,12),("consteval-signature","CXN0001",2,1),
            ("constraint-unsafe-body","CXN1003",5,12),("specialization-unsafe","CXN1003",5,12),
            ("constraint-escape","CX2004",5,12),("constraint-unsupported-arg","CXN0001",6,12),
            ("template-uninit","CXN1003",4,12),("template-unsafe-arithmetic","CX3008",3,12),
            ("template-escape","CX2004",4,12),("template-recursion","CXN0001",3,12),
            ("template-pointer-argument","CXN0001",5,12),("template-generic-only","CXN0001",0,0),
            ("narrow-constant","CXN0001",3,11),("unknown-sign","CXN0001",4,28),
            ("negative-to-unsigned","CXN0001",3,25),("runtime-call-conversion","CXN0001",3,44),
            ("runtime-return-conversion","CXN0001",2,42),("pointer-conversion","CXN0001",4,16),
            ("assignment-conversion","CXN0001",5,15),
            ("no-definition","CXN0001",0,0),
            ("shadow-uninitialized","CXN1003",5,28),("volatile-alias","CXN0001",3,1),
            ("pointer-alias","CXN0001",2,1),("wrong-name-global","CXN0001",6,12),
            ("local-escape","CX2004",4,12),("alias-escape","CX2004",5,12),
            ("temp-escape","CX2004",3,12),("param-escape","CX2004",3,12),
            ("nested-escape","CX2004",6,16),("unknown-reference","CXN0001",3,12),
            ("mutable-owner","CX2008",5,5),("mutable-reference","CX2001",6,12),
            ("alias-chain","CXN0001",5,5),("temporary-binding","CXN0001",3,5),
            ("arithmetic","CX3008",3,12),
            ("external","CXN0001",4,12),("recurse","CXN0001",3,12),
            ("fallthrough","CXN0001",2,1),
            ("global-read","CXN0001",2,1),("unsequenced","CXN0001",4,13),
            ("uninitialized","CXN1003",4,12),
            ("branch-uninitialized","CXN1003",5,12),("borrow-uninitialized","CXN1003",3,21),
        ]:run(name,code,line,column)
        assert observations["runtime-call-conversion"]["summary"]["selectedCallChecks"]==1
        assert observations["constraint-unsafe-body"]["summary"]["constraintSelectionChecks"]==1
        assert observations["constraint-unsafe-body"]["summary"]["templateInstanceChecks"]==1
        assert observations["specialization-unsafe"]["summary"]["specializationChecks"]==1
        assert observations["constraint-escape"]["summary"]["templateInstanceChecks"]==1
        assert observations["constraint-unsupported-arg"]["summary"]["templateInstanceChecks"]==0
        for name in ("template-uninit","template-unsafe-arithmetic","template-escape","template-recursion"):
            assert observations[name]["summary"]["templateInstanceChecks"]==1,observations[name]
        for name in ("template-pointer-argument","template-generic-only"):
            assert observations[name]["summary"]["templateInstanceChecks"]==0,observations[name]
        run("spoof-builtin","CXN0001",17,1,"<built-in>")
        # Combined source hazards reject before physical proof. The ++/--
        # and definite overflow remain actual source diagnostics. Other
        # dynamic hazards have separate physical-only fixture requests in
        # native_language_rules_cli, so none is masked by this rejection.
        hazard_points={}
        for i,line in enumerate((samples/"arithmetic-hazards.cpp").read_text().splitlines(),1):
            if i>1:hazard_points[i]=line.index("return ")+len("return ")+1
        run("arithmetic-hazards","CXN0001",2,hazard_points[2])
        hazards=observations["arithmetic-hazards"]["diagnostics"]
        for line in (2,3,10):
            column=hazard_points[line]
            assert any(e["code"]==("CX3009" if line==10 else "CXN0001") and e["unsupported"]==(line!=10) and
                       e["line"]==line and e["column"]==column for e in hazards),(line,column,hazards)
        # A genuine frontend rejection must neither publish an ELF object
        # nor publish an accepted safety report. Preserve the actual Native
        # semantic diagnostic, rather than invent a Strict rule code.
        actual_constant_diagnostics={
            "consteval-runtime-invalid":(12,"an immediate invocation is not a constant expression"),
            "constexpr-overflow":(25,"an arithmetic operation with an undefined result"),
            "constexpr-div-zero":(25,"an arithmetic operation with an undefined result"),
            "constexpr-uninitialized":(12,"a read of an object that is not initialized"),
            "consteval-recursion":(21,"an immediate invocation is not a constant expression"),
            "constexpr-runtime-initializer":(23,"a variable is not usable in a constant expression"),
            "edition-if-immediate-unsafe":(27,"an arithmetic operation with an undefined result"),
        }
        for name,line in (("duplicate-type",3),("unknown-name",4),("list-narrowing",3),("ambiguous-overload",4),("template-wrong-arg",3),("template-deduced-mismatch",3),("constraint-unsatisfied",4),("constraint-ambiguous",6),("consteval-runtime-invalid",5),("constexpr-overflow",3),
                          ("constexpr-div-zero",3),("constexpr-uninitialized",4),("consteval-recursion",3),("constexpr-runtime-initializer",4),("edition-if-immediate-unsafe",2)):
            src=d/(name+".cpp");src.write_bytes((samples/src.name).read_bytes())
            obj=d/(name+".o");obj.unlink(missing_ok=True)
            report=d/(name+".jsonl");report.unlink(missing_ok=True)
            result=subprocess.run([*map(str,profile),"--strict","--safety-report="+str(report),str(src),"-c","-o",str(obj)],cwd=d,capture_output=True,timeout=60)
            (d/(name+".stdout")).write_bytes(result.stdout);(d/(name+".stderr")).write_bytes(result.stderr)
            assert result.returncode!=0 and not obj.exists(),(name,result.stderr)
            diagnostic=result.stderr.decode(errors="replace")
            assert f"{src}:{line}:" in diagnostic,(name,diagnostic)
            if name in actual_constant_diagnostics:
                column,message=actual_constant_diagnostics[name]
                assert f"{src}:{line}:{column}: {message}" in diagnostic,(name,diagnostic)
            events=[json.loads(row) for row in report.read_bytes().splitlines()] if report.exists() else []
            assert not any(e.get("accepted") is True for e in events),(name,events)
            observations[name]={"frontendRejected":True,"returncode":result.returncode,"diagnostic":diagnostic,"events":events}
        for name,line,message in (("edition-auto-copy",3,None),
                                  ("edition-alias-init",3,"a selection alias initializer requires C++23"),
                                  ("edition-if-consteval",2,"if consteval requires C++23")):
            src=d/(name+"-older.cpp");src.write_bytes((samples/(name+".cpp")).read_bytes())
            obj=d/(name+"-older.o");obj.unlink(missing_ok=True)
            report=d/(name+"-older.jsonl");report.unlink(missing_ok=True)
            r=subprocess.run([*map(str,profile[:-1]),"-std=c++20","--strict","--safety-report="+str(report),str(src),"-c","-o",str(obj)],cwd=d,capture_output=True,timeout=60)
            diagnostic=r.stderr.decode(errors="replace")
            assert r.returncode!=0 and not obj.exists() and f"{src}:{line}:" in diagnostic,(name,diagnostic)
            if message: assert message in diagnostic,(name,diagnostic)
            events=[json.loads(row) for row in report.read_bytes().splitlines()] if report.exists() else []
            assert not any(e.get("accepted") is True for e in events)
            observations[name+"-older"]={"frontendRejected":True,"diagnostic":diagnostic,"events":events}
        for name,edition,line in (("edition-delete-reason",23,1),("edition-delete-reason-use",26,2)):
            src=d/(name+"-negative.cpp");src.write_bytes((samples/(name+".cpp")).read_bytes())
            obj=d/(name+"-negative.o");obj.unlink(missing_ok=True)
            report=d/(name+"-negative.jsonl");report.unlink(missing_ok=True)
            r=subprocess.run([*map(str,profile[:-1]),f"-std=c++{edition}","--strict","--safety-report="+str(report),str(src),"-c","-o",str(obj)],cwd=d,capture_output=True,timeout=60)
            diagnostic=r.stderr.decode(errors="replace")
            assert r.returncode!=0 and not obj.exists() and f"{src}:{line}:" in diagnostic,(name,diagnostic)
            if edition==26: assert "not available" in diagnostic,(name,diagnostic)
            events=[json.loads(row) for row in report.read_bytes().splitlines()] if report.exists() else []
            assert not any(e.get("accepted") is True for e in events)
            observations[name+"-negative"]={"frontendRejected":True,"diagnostic":diagnostic,"events":events}
        for name in ("abi-stack-args","abi-return-width","abi-sysv-explicit"):
            run(name,runtime_exit=42)
            summary=observations[name]["summary"]
            assert summary["validatedABI"] and summary["abiCalls"]>0,summary
        stack=observations["abi-stack-args"]["summary"]
        # Six register arguments and two stack arguments on both the actual
        # callee entry and outgoing call. No duplicated classifier invocation.
        assert (stack["abiParameterChecks"],stack["abiRegisterArguments"],stack["abiStackArguments"],
                stack["abiStackArgumentBytes"])==(16,12,4,32),stack
        returns=observations["abi-return-width"]["summary"]
        assert returns["abiCLinkageSymbols"]>=1 and returns["abiMangledSymbols"]>=2,returns
        for name,line,column in (("abi-unknown-extern",2,19),("abi-variadic",1,1),
                                  ("abi-pointer",1,1),("abi-weak",1,23),
                                  ("abi-asm-label",1,1),("abi-noreturn",1,14)):
            run(name,"CXN0001",line,column)
        for name,line,column in (("abi-ms-abi",1,16),("abi-gnu-convention",1,3),("abi-clang-convention",1,3)):
            src=d/(name+".cpp");src.write_bytes((samples/src.name).read_bytes())
            obj=d/(name+".o");obj.unlink(missing_ok=True)
            report=d/(name+".jsonl");report.unlink(missing_ok=True)
            r=subprocess.run([*map(str,profile),"--strict","--safety-report="+str(report),str(src),"-c","-o",str(obj)],cwd=d,capture_output=True,timeout=60)
            diagnostic=r.stderr.decode(errors="replace")
            assert r.returncode!=0 and not obj.exists() and f"{src}:{line}:{column}: unsupported Native calling convention" in diagnostic,(name,diagnostic)
            events=[json.loads(row) for row in report.read_bytes().splitlines()] if report.exists() else []
            assert not any(e.get("accepted") is True for e in events)
            observations[name]={"frontendRejected":True,"diagnostic":diagnostic,"events":events}
        for name in ("runtime-noexcept-call","runtime-noexcept-query"):
            run(name,runtime_exit=42)
        call=observations["runtime-noexcept-call"]["summary"]
        query=observations["runtime-noexcept-query"]["summary"]
        assert (call["runtimeFunctionChecks"],call["runtimeCallChecks"],call["noexceptFunctionChecks"],call["noexceptExpressionChecks"])==(2,1,1,1),call
        assert (query["runtimeFunctionChecks"],query["runtimeCallChecks"],query["noexceptFunctionChecks"],query["noexceptExpressionChecks"])==(1,0,0,2),query
        for name,line,column in (("runtime-noexcept-throw",2,5),("runtime-unproved-catch",2,5),
                                  ("runtime-thread-local",2,5),("runtime-thread-global",1,1),
                                  ("runtime-noexcept-extern",3,12),("runtime-rtti",3,5)):
            run(name,"CXN0001",line,column)
        # Same already-real source/CFG controls now prove actual emitted
        # instruction and direct-control coverage; no duplicate program run.
        assert observations["direct-call"]["summary"]["machineBranchChecks"]>0
        assert observations["direct-call"]["summary"]["machineRelocationChecks"]>0
        assert observations["cfg-named-jumps"]["summary"]["machineBranchChecks"]>0
        # No machine proof fallback for an unsupported architecture. The
        # source itself is known legal in the actual Linux x86-64 scope.
        src=d/"machine-unsupported-target.cpp"
        src.write_bytes((samples/"first-byte-safe.cpp").read_bytes())
        obj=d/"machine-unsupported-target.o";obj.unlink(missing_ok=True)
        report=d/"machine-unsupported-target.jsonl";report.unlink(missing_ok=True)
        rejected=subprocess.run([*map(str,profile),"--target=aarch64-linux-gnu","--strict",
                                 "--safety-report="+str(report),str(src),"-c","-o",str(obj)],
                                cwd=d,capture_output=True,timeout=60)
        diagnostic=rejected.stderr.decode(errors="replace")
        assert rejected.returncode!=0 and not obj.exists() and "Linux x86-64 CPU C++ source" in diagnostic,diagnostic
        events=[json.loads(row) for row in report.read_bytes().splitlines()] if report.exists() else []
        assert not any(e.get("accepted") is True or e.get("validatedMachine") is True for e in events)
        observations["machine-unsupported-target"]={"frontendRejected":True,"diagnostic":diagnostic,"events":events}
        (d/"observations.json").write_text(json.dumps(observations,indent=2))
        print("actual Native Strict S14 closed runtime contract and unevaluated noexcept proof, inherited ABI/machine/object PASS")
if __name__=="__main__":main()
