#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native typed module provider, reusable object and bounded BMI read-back."""
import argparse
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import time

EXPORTS=512
PRIVATE=64
MODULE="trace.provider"
TYPES=(("int","i32"),("unsigned int","u32"),("bool","bool"))

def actual_source():
    lines=["export module "+MODULE+";"]
    expected={}
    for i in range(EXPORTS):
        typ,kind=TYPES[i%len(TYPES)]
        if i<PRIVATE:
            lines.append(f"static {typ} private_{i:04d}({typ} value) noexcept {{ return value; }}")
            body=f"private_{i:04d}(value)"
        else:body="value"
        name=f"public_{i:04d}"
        line=f'export extern "C" {typ} {name}({typ} value) noexcept {{ return {body}; }}'
        lines.append(line)
        expected[name]={"type":kind,"line":len(lines),"column":line.index(name)+1}
    return "\n".join(lines)+"\n",expected

def native_client():
    # An ordinary C ABI object reuses actual provider object definitions,
    # not an import or generated substitute for the named module.
    lines=[]
    for i in range(EXPORTS):
        typ,_=TYPES[i%len(TYPES)]
        lines.append(f'extern "C" {typ} public_{i:04d}({typ}) noexcept;')
    lines.append("int main(){")
    for i in range(EXPORTS):
        arg= str(i+7) if i%3==0 else str(i+7)+"u" if i%3==1 else ("true" if i%2 else "false")
        lines.append(f"if(public_{i:04d}({arg})!={arg})return 1;")
    lines.append("return 42;}")
    return "\n".join(lines)+"\n"

def object_records(image,expected):
    assert image[:6]==b"\x7fELF\x02\x01"
    etype,machine,ver,_,_,shoff,_,_,_,_,stride,count,names=struct.unpack_from("<HHIQQQIHHHHHH",image,16)
    assert (etype,machine,ver,stride)==(1,62,1,64) and shoff+count*stride<=len(image)
    sh=[struct.unpack_from("<IIQQQQIIQQ",image,shoff+i*stride) for i in range(count)]
    def bytesof(s):
        assert s[1]!=8 and s[4]+s[5]<=len(image)
        return image[s[4]:s[4]+s[5]]
    def string(table,where):
        assert 0<=where<len(table)
        stop=table.find(b"\0",where)
        assert stop>=where
        return table[where:stop].decode("ascii")
    symtabs=[(i,s) for i,s in enumerate(sh) if s[1]==2]
    assert len(symtabs)==1
    si,s=symtabs[0]
    table=bytesof(sh[s[6]])
    symbols={}
    names_by_id=[]
    for n,info,other,sec,value,size in struct.iter_unpack("<IBBHQQ",bytesof(s)):
        name=string(table,n);names_by_id.append(name)
        if name:symbols[name]=(info>>4,info&15,other&3,sec,value,size)
    for name in expected:
        binding,kind,visibility,section,value,size=symbols[name]
        assert (binding,kind,visibility)==(1,2,0) and 0<section<count,(name,symbols[name])
        assert sh[section][2]&4 and size>0 and value+size<=sh[section][5],(name,symbols[name])
    private=[(name,record) for name,record in symbols.items() if "private_" in name and record[3]!=0]
    assert private and all(v[0]==0 and v[1]==2 for _,v in private),private
    relocs=0;private_refs=0
    for sec in sh:
        if sec[1]!=4:continue
        assert sec[6]==si and 0<sec[7]<count and sec[9]==24 and sec[5]%24==0
        for offset,info,_ in struct.iter_unpack("<QQq",bytesof(sec)):
            i=info>>32
            assert i<len(names_by_id) and offset<=sh[sec[7]][5]
            relocs+=1
            if "private_" in names_by_id[i]:private_refs+=1
    report={"objectBytes":len(image),"sections":count,"symbols":len(names_by_id),
            "publicFunctions":len(expected),"privateLocalFunctions":len(private),
            "relocations":relocs,"privateNamedRelocations":private_refs}
    print("actual provider ELF object "+json.dumps(report,sort_keys=True),flush=True)
    return report

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--bmi-unit",type=Path,required=True)
    audit=p.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace",type=Path);audit.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path);a=p.parse_args()
    cxc=a.compiler.resolve(strict=True);unit=a.bmi_unit.resolve(strict=True)
    tracer=a.strace.resolve(strict=True) if a.strace else None
    log=a.audit_log.resolve() if a.audit_log else None
    if log and not tracer:p.error("--audit-log requires --strace")
    if log:log.write_text("")
    observed={"native":0,"unit":0,"execute":0}
    with tempfile.TemporaryDirectory(prefix="cxc-s17-module-") as tmp:
        work=Path(tmp)
        def run(label,argv,*,expect=0,error=None,role="native"):
            trace=work/(label+".trace")
            cmd=[str(tracer),"-f","-qq","-s","512","-e","trace=execve,execveat","-o",str(trace),"--",*argv] if tracer else argv
            start=time.monotonic_ns()
            r=subprocess.run(cmd,cwd=work,capture_output=True,text=True,timeout=120)
            elapsed=time.monotonic_ns()-start
            if tracer:
                raw=trace.read_text()
                if log:
                    with log.open("a") as f:f.write(f"=== {label} role={role} ===\n{raw}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:[^"\\]|\\.)*"),',raw)]
                assert paths and "execveat(" not in raw and all(Path(q).resolve()==Path(argv[0]).resolve() for q in paths),(label,raw)
                observed[role]+=len(paths)
            if error:
                assert 0<r.returncode<126 and re.search(error,r.stderr,re.I),(label,r.returncode,r.stderr,r.stdout)
                print(label+" precise reject: "+next(s for s in r.stderr.splitlines() if re.search(error,s,re.I)),flush=True)
            else:assert r.returncode==expect,(label,r.returncode,r.stderr,r.stdout)
            print(f"{label}: rc={r.returncode} elapsed_ns={elapsed} role={role} exec_audit={'actual' if tracer else 'not-observed'}",flush=True)
            return r

        source,expected=actual_source()
        (work/"provider.cppm").write_text(source)
        (work/"native-client.cpp").write_text(native_client())
        profile=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-O0","-nostdinc"]
        provider=profile+["--strict","--stats","--module-provider="+MODULE,"--module-bmi=provider.bmi",
                          "--module-facts=provider.json","-c","provider.cppm","-o","provider.o"]
        result=run("native-provider",provider)
        bmi=(work/"provider.bmi").read_bytes();image=(work/"provider.o").read_bytes()
        facts=json.loads((work/"provider.json").read_text())
        assert facts["schema"]=="cxc.native-module-provider.v1" and facts["scope"]=="native-module-provider-v1"
        assert facts["accepted"] is True and facts["validatedBmi"] is True and facts["validatedObject"] is True
        assert facts["module"]==MODULE and facts["target"]=="linux-x64" and facts["cxxEdition"]==23
        assert Path(facts["source"]).name=="provider.cppm" and Path(facts["object"]).name=="provider.o" and Path(facts["bmi"]).name=="provider.bmi"
        assert (facts["objectBytes"],facts["bmiBytes"])==(len(image),len(bmi))
        assert (facts["exportedFunctions"],facts["privateFunctions"],facts["typedDeclarations"])==(EXPORTS,PRIVATE,EXPORTS+PRIVATE),facts
        assert facts["bmiWriteRecords"]==facts["bmiReadRecords"]==EXPORTS
        exports=facts["exportRecords"]
        assert len(exports)==EXPORTS and {r["name"] for r in exports}==set(expected)
        for r in exports:
            e=expected[r["name"]]
            assert r["symbol"]==r["name"] and r["returnType"]==e["type"] and r["parameterTypes"]==[e["type"]],r
            assert r["linkage"]=="C" and r["attachment"]=="global-module" and r["noexcept"] is True,r
            assert Path(r["file"]).name=="provider.cppm" and r["line"]==e["line"] and r["column"]==e["column"],(r,e)
        print("actual provider facts "+json.dumps({k:v for k,v in facts.items() if k!="exportRecords"},sort_keys=True),flush=True)
        # Representative true records, while all 512 exact records were checked.
        print("actual typed records "+json.dumps([exports[0],exports[len(exports)//2],exports[-1]],sort_keys=True),flush=True)
        for line in result.stderr.splitlines():
            if "stats" in line:print("actual producer "+line,flush=True)
        physical=object_records(image,expected)

        inspected=json.loads(run("native-bmi-inspect",[str(cxc),"module","inspect","--bmi","provider.bmi","--json"]).stdout)
        assert inspected["schema"]=="cxc.native-module-bmi.v1" and inspected["validatedBmi"] and inspected["bmiReadRecords"]==EXPORTS
        for k in ("module","target","cxxEdition","exportedFunctions","privateFunctions","typedDeclarations","bmiBytes","exportRecords"):
            assert inspected[k]==facts[k],(k,inspected[k],facts[k])
        print("actual BMI readback "+json.dumps({k:v for k,v in inspected.items() if k!="exportRecords"},sort_keys=True),flush=True)
        direct=run("bmi-direct-unit",[str(unit),str(work/"provider.bmi")],role="unit")
        assert f"S17_NATIVE_MODULE_BMI_TRACE_UNIT_PASS records={EXPORTS} bytes={len(bmi)} rejected=13" in direct.stdout,direct.stdout
        print(direct.stdout,end="",flush=True)
        run("native-client-compile",profile+["-c","native-client.cpp","-o","native-client.o"])
        run("native-object-link",[str(cxc),"--backend=native","--compile-device=cpu","--linker=cxclinker",
            "native-client.o","provider.o","-o","module-object-client"])
        run("native-object-execute",[str(work/"module-object-client")],expect=42,role="execute")
        # Reject a small corrupt copy through the actual reader; neither the
        # reader nor source transaction ever runs malformed data.
        (work/"truncated.bmi").write_bytes(bmi[:8])
        rejected=run("reject-truncated-bmi",[str(cxc),"module","inspect","--bmi","truncated.bmi","--json"],
            error=r"BMI|module|truncat")
        assert not rejected.stdout.strip() or not json.loads(rejected.stdout).get("accepted",False)
        # Keep actual already verified provider outputs, rather than
        # substitute marker paths. Change only the source's declared
        # logical identity, retaining every known-valid provider option.
        old={n:(work/n).read_bytes() for n in ("provider.o","provider.bmi","provider.json")}
        (work/"provider.cppm").write_text(source.replace("export module "+MODULE+";","export module other.trace;"))
        run("reject-provider-name",provider,error=r"native module provider name or primary interface does not match")
        assert all((work/n).read_bytes()==data for n,data in old.items())
        (work/"provider.cppm").write_text(source)
        alias=[f"--module-bmi=provider.o" if v=="--module-bmi=provider.bmi" else v for v in provider]
        run("reject-output-alias",alias,error=r"native module provider outputs must be distinct")
        assert all((work/n).read_bytes()==data for n,data in old.items())
        print(f"S17_NATIVE_MODULE_PROVIDER_TRACE_PASS exports={EXPORTS} private={PRIVATE} typed={EXPORTS+PRIVATE} "
              f"bmi_bytes={len(bmi)} object_bytes={len(image)} runtime42=42 rejected=3 "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed={json.dumps(observed,sort_keys=True)}",flush=True)

if __name__=="__main__":main()
