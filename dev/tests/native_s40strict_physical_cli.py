#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the real Strict compiler + internal linker admission path on Linux x64.

This is a physical evidence regression. It never claims a compiler generation.
"""
import argparse
from contextlib import contextmanager
import json
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"sdk"))
import native_self_bootstrap as b


def require(ok, reason):
    if not ok:
        raise RuntimeError(reason)


@contextmanager
def changed(path,data):
    prior=path.read_bytes()
    try:
        path.write_bytes(data)
        yield
    finally:
        path.write_bytes(prior)


def empty_controls(compiler,work,base):
    # The excluded declaration must not reach the frontend. No fake function
    # or machine instruction is needed to satisfy a count.
    root=work/"src"
    out=work/"generation1"
    out.mkdir()
    (root/"dev/src").mkdir(parents=True)
    source=root/"dev/src/empty.cpp"
    source.write_text("#if 0\nint inactive = 1;\n#endif\n")
    identity=b.strict_identity(compiler,compiler.parent.parent/"sysroot","freestanding-runtime",out)
    item=dict(id="empty",source=str(source),sha256=b.sha256(source),flags=[])
    row=b.compile_native_unit(root,base,out,item,identity=identity)
    report=work/"observation.json"
    result={"schema":"cxc.s40strict-empty-physical-regression.v1","completeGeneration":False,
            "action":row,"refusals":[],"status":"blocked"}
    report.write_text(json.dumps(result,indent=2)+"\n")
    require(row["accepted"],"real empty Strict TU not admitted")
    safety=Path(row["safetyReport"])
    obj=Path(row["object"])
    policy,summary=b.strict_safety(safety)
    flags=("emptyTranslationUnit","emptyLowIR","emptyObject")
    require(all(summary[k] is True for k in flags),"missing empty proof")

    def reject(name):
        updated=dict(row,safetySha256=b.sha256(safety),objectSha256=b.sha256(obj))
        updated["actionSha256"]=b.action_digest(updated)
        require(not b.verify_strict_object(updated,obj,identity,None),name)
        result["refusals"].append(name)

    for key in (*flags,"functions","machineFunctions","machineMirInstructions","abiFunctions","cfgNodes"):
        updated=dict(summary)
        if key in flags:
            del updated[key]
        else:
            updated[key]=1
        raw=json.dumps(policy)+"\n"+json.dumps(updated)+"\n"
        with changed(safety,raw.encode()):
            reject("inconsistent-"+key)
    raw=bytearray(obj.read_bytes())
    raw[64]=1  # Non-null symbol in an otherwise correct ELF64 empty image.
    with changed(obj,raw):
        reject("nonempty-symbol")
    require(b.verify_strict_object(row,obj,identity,None),"empty restoration")
    result.update(status="passed")
    report.write_text(json.dumps(result,indent=2)+"\n")
    print("Empty Strict physical admission and",len(result["refusals"]),"negative controls passed")


def main():
    args=argparse.ArgumentParser(description=__doc__)
    args.add_argument("--compiler",type=Path,required=True)
    args.add_argument("--directory",type=Path,required=True)
    args.add_argument("--empty-only",action="store_true",help="isolated zero-declaration acceptance path")
    options=args.parse_args()
    compiler=options.compiler.resolve(strict=True)
    sdk=compiler.parent.parent
    work=options.directory.resolve()
    require(not work.is_relative_to(sdk),"use a dedicated folder outside the installed SDK")
    work.mkdir(parents=True)
    base=b.base_command(compiler,sdk/"sysroot","freestanding-runtime")
    if options.empty_only:
        return empty_controls(compiler,work,base)
    results={"schema":"cxc.s40strict-physical-regression.v1","stage":"S40strict","status":"blocked",
             "completeGeneration":False,"cases":{},"refusals":[]}

    def save():
        (work/"observation.json").write_text(json.dumps(results,indent=2)+"\n")

    def build(key,value):
        case=work/key
        root=case/"src"
        out=case/"generation1"
        out.mkdir(parents=True)
        (root/"dev/src").mkdir(parents=True)
        identity=b.strict_identity(compiler,sdk/"sysroot","freestanding-runtime",out)
        actions=[]
        items=[]
        state=results["cases"][key]=dict(identity,actions=actions)
        for name,code in (("main",f"int main(){{return {value};}}"),("extra","int extra(){return 17;}")):
            path=root/"dev/src"/(name+".cpp")
            path.write_text(code+"\n")
            item=dict(id=name,source=str(path),sha256=b.sha256(path),flags=[])
            items.append(item)
            row=b.compile_native_unit(root,base,out,item,identity=identity)
            actions.append(row)
            save()
            require(row["accepted"],"Strict compile or proof rejected: "+str(path))
        state.update(attempted=len(items),accepted=len(items),notAttempted=0)
        state["verifiedInputs"]=b.checked_strict_actions(root,out,items,state,identity)
        link=state["link"]=b.link_native_units(root,base,out,actions,identity=identity)
        save()
        require(link["accepted"],"internal link or proof rejected: "+str(out))
        test,_=b.invoke([out/"cxc"],root/"dev",out/"execute",expected=value)
        state["execution"]=test
        save()
        require(test["accepted"],"linked image returned wrong value")
        return root,out,items,state,identity

    root,out,items,state,ident=build("pairA",42)
    _,other,_,control,_=build("pairB",43)
    actions=state["actions"]
    first=actions[0]
    link=state["link"]
    obj=Path(first["object"])
    safety=Path(first["safetyReport"])
    dep=Path(first["dependencyFacts"])
    diag=Path(first["diagnosticFacts"])
    facts=Path(link["facts"])
    binary=Path(link["output"])
    require(obj.stat().st_size==Path(control["actions"][0]["object"]).stat().st_size and
            first["objectSha256"]!=control["actions"][0]["objectSha256"],"need distinct equal-size objects")
    require(binary.stat().st_size==(other/"cxc").stat().st_size and
            link["outputSha256"]!=control["link"]["outputSha256"],"need distinct equal-size images")

    def accepted(row=first):
        try:
            return b.strict_object_accepted(row,*b.strict_safety(safety),b.strict_json(diag),
                                            b.strict_json(dep),obj,identity=ident)
        except b.INVALID:
            return False

    def refused(name,allowed):
        require(not allowed,"unexpected admission: "+name)
        results["refusals"].append(name)
        save()

    def amended(row,**fields):
        altered=dict(row,**fields)
        # Also exercise semantic checks when a local receipt digest was recomputed.
        altered["actionSha256"]=b.action_digest(altered)
        return altered

    def linked(row=link,objects=actions):
        return b.strict_link_accepted(row,ident,objects,root,out)

    require(accepted() and linked(),"baseline replay failed")
    refused("stage",accepted(amended(first,stage="S40")))
    refused("generation",accepted(amended(first,generation=2)))
    refused("producer",accepted(amended(first,producerSha256="0"*64)))
    refused("sdk",accepted(amended(first,sdkSha256="0"*64)))
    refused("missing-strict",accepted(amended(first,argv=[v for v in first["argv"] if v!="--strict"])))
    refused("duplicate-strict",accepted(amended(first,argv=[*first["argv"],"--strict"])))
    refused("sidecar-owner",accepted(amended(first,safetyReport=actions[1]["safetyReport"])))
    refused("source-sha",accepted(amended(first,sourceSha256="f"*64)))
    refused("stale-compile",accepted(dict(first,elapsedNs=first["elapsedNs"]+1)))
    with changed(obj,Path(control["actions"][0]["object"]).read_bytes()):
        refused("same-size-object",accepted())
        refused("same-size-link-input",linked())
    with changed(Path(first["source"]),Path(control["actions"][0]["source"]).read_bytes()):
        refused("changed-source",accepted())
    policy,summary=safety.read_bytes().splitlines(keepends=True)
    for name,raw in (("duplicate-policy",policy+policy+summary),
                     ("duplicate-summary",policy+summary+summary),
                     ("inverted-report",summary+policy),
                     ("duplicate-key",policy+summary.replace(b'"kind":',b'"kind":"summary","kind":',1)),
                     ("false-machine",policy+summary.replace(b'"validatedMachine":true',b'"validatedMachine":false')),
                     ("wrong-policy",policy.replace(b'"mode":1',b'"mode":0')+summary)):
        require(raw!=safety.read_bytes(),"missing mutation: "+name)
        with changed(safety,raw):
            refused(name,accepted(amended(first,safetySha256=b.sha256(safety))))
    for path,key in ((safety,"safetySha256"),(dep,"dependencySha256"),(diag,"diagnosticSha256")):
        with changed(path,path.read_bytes()+b" "):
            refused(key,accepted())
    for path,key,name,changes in ((dep,"dependencySha256","ordinary-dependency",dict(safety="ordinary-native")),
                                  (dep,"dependencySha256","foreign-object",dict(object=actions[1]["object"])),
                                  (dep,"dependencySha256","missing-input",dict(inputs=[])),
                                  (diag,"diagnosticSha256","foreign-source",dict(source=actions[1]["source"])),
                                  (diag,"diagnosticSha256","omitted-diagnostics",dict(omittedDiagnostics=1))):
        with changed(path,json.dumps(dict(b.strict_json(path),**changes)).encode()):
            refused(name,accepted(amended(first,**{key:b.sha256(path)})))
    refused("link-order",linked(objects=actions[::-1]))
    refused("link-owner",linked(control["link"]))
    refused("link-generation",linked(amended(link,generation=2)))
    refused("missing-link-input",linked(amended(link,argv=[v for v in link["argv"] if v!=actions[1]["object"]])))
    with changed(binary,(other/"cxc").read_bytes()):
        refused("same-size-image",linked())
    with changed(facts,facts.read_bytes()+b" "):
        refused("link-proof-hash",linked())
    raw=b.strict_json(facts)
    raw["proof"]["objects"]+=1
    with changed(facts,json.dumps(raw).encode()):
        refused("link-input-count",linked(amended(link,proof=raw["proof"],factsSha256=b.sha256(facts))))

    ordinary=b.compile_native_unit(root,base,work/"ordinary",items[0])
    results["ordinary"]=ordinary
    require(ordinary["accepted"],"ordinary positive control rejected")
    refused("ordinary-relabel",accepted(amended(ordinary,**ident)))
    path=root/"dev/src/reject.cpp"
    path.write_text("int main(){int x;return x;}\n")
    bad=b.compile_native_unit(root,base,out,dict(id="reject",source=str(path),sha256=b.sha256(path),flags=[]),identity=ident)
    results["negative"]=bad
    save()
    bad_report=b.strict_json(Path(bad["safetyReport"]),lines=True)
    require(bad["rc"]==1 and not bad["accepted"] and not Path(bad["object"]).exists() and
            bad_report[-1]["accepted"] is False and any(r.get("code")=="CXN1003" for r in bad_report),
            "unsafe scalar read must be rejected with no object")
    require(accepted() and linked() and b.checked_strict_actions(root,out,items,state,ident)==state["verifiedInputs"],
            "original evidence did not survive restoration")
    results["status"]="passed"
    save()
    print(f"Strict physical regression passed: 2 linked images (42/43), "
          f"{len(results['refusals'])} rejected mutations, ordinary control, CXN1003, restoration")


if __name__=="__main__":
    main()
