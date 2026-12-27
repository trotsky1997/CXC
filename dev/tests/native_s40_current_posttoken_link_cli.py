#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact retained current32 Native posttoken link and real target gate."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","review","directory"):p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--retained-link",type=Path)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True);review_path=a.review.resolve(strict=True)
def load(path):return json.loads(Path(path).read_text())
def key(row):return row["symbol"],row["representative"],row["other"]
def by_key(rows):
    result={key(x):x for x in rows};assert len(result)==len(rows);return result
def identity(path):
    st=path.stat();return st.st_dev,st.st_ino,st.st_size,st.st_mtime_ns,st.st_ctime_ns
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
rv=load(review_path)
assert rv["scope"]=="current32-retained-physical-role-review-only" and rv["selectedSdk"]==str(sdk)
assert not any(rv[k] for k in ("futureAliasWaiver","compilerProof","linkExecuted","strictClaim"))
assert tuple(rv[k] for k in ("objectCount","representativeComparisons","exactMatches","approvedLocalHelperRows",
    "approvedActualAbiVariantRows","approvedImmutableLiteralRows"))==(32,1929,1903,16,4,6)
inventory_path=Path(rv["sourceInventory"]).resolve(strict=True)
weak_path=Path(rv["weakInventory"]).resolve(strict=True)
role_path=Path(rv["exactRoleObservation"]).resolve(strict=True)
identity_path=Path(rv["objectIdentities"]).resolve(strict=True)
inventory,weak,role,ids=map(load,(inventory_path,weak_path,role_path,identity_path))
assert weak["sourceInventory"]==ids["sourceInventory"]==str(inventory_path)
assert role["sourceWeakInventory"]==str(weak_path)
assert all(x["selectedSdk"]==str(sdk) for x in (inventory,weak,role,ids))
assert inventory["scope"]=="ordinary-native-current-posttoken-physical-inventory"
assert inventory["compilerBytes"]==driver.stat().st_size
assert inventory["objectCount"]==32 and inventory["objectBytes"]==2033888
assert not inventory["duplicateStrongDefinitions"] and not inventory["historicalObjectsUsed"]
assert inventory["uniqueImports"]==143 and len(inventory["remainingAfterStrongProject"])==62
assert inventory["sameSdkCandidateSymbols"]==45 and len(inventory["noArchiveCandidateSymbols"])==17
for r in (inventory,weak,role):
    assert not any(r[k] for k in ("actualCompileActions","actualLinkActions","actualTargetActions","strictClaim"))
assert weak["scope"]=="ordinary-native-current-posttoken-repeated-weak-physical-observation"
assert role["scope"]=="ordinary-native-current-posttoken-exact-local-and-abi-variant-observation"
assert not weak["allWeakEquivalenceProved"] and not role["literalAliasesApproved"]
assert (weak["repeatedWeakNames"],weak["representativeComparisons"],weak["exactMatches"],
        weak["localLiteralCandidateComparisons"],weak["unresolvedComparisons"])==(492,1929,1903,6,20)
assert (role["localProved"],role["abiPairsExact"])==(16,2)
# Exact separately reviewed rows, not a future-name waiver or a new compiler proof.
approved=by_key(rv["approvedExactRepresentativeRows"])
local=by_key(role["localComparisons"]);variants=by_key(role["variantComparisonRoles"]);literals=by_key(role["literalRoleCandidates"])
raw_unresolved=by_key(weak["unresolved"]);raw_literals=by_key(weak["localLiteralCandidates"])
assert len(local)==16 and len(variants)==4 and len(literals)==6
assert not(set(local)&set(variants)) and set(raw_unresolved)==set(local)|set(variants)
assert not(set(raw_unresolved)&set(literals)) and set(approved)==set(raw_unresolved)|set(literals)
assert raw_literals==literals
defs={(x["role"],x["symbol"]):x for x in role["uniqueLocalDefinitions"]}
assert len(defs)==17
helper_sizes={"@target_model__DataLayout__DataLayout__aggregate":43,
    "@cx__rt__inline_slot_detail__placement_address__placement_address__aggregate":9,
    "@SourceChar__SourceChar__aggregate":14}
for k,row in local.items():
    assert approved[k]["kind"]=="actual-local-body-no-reloc" and row["proved"]
    original=raw_unresolved[k];assert set(original["differences"])=={"relocations"} and not original["literalCandidates"]
    calls=row["calls"];rels=original["differences"]["relocations"]
    assert len(calls)==len(rels)>0
    for c,rel in zip(calls,rels):
        x,y=rel["representative"],rel["other"]
        assert c["bodyAndRelocationsExact"] and c["noRelocations"] and c["type"]==4 and c["addend"]==-4
        assert (x["offset"],x["type"],x["addend"])==(y["offset"],y["type"],y["addend"])==(c["offset"],4,-4)
        t,u=x["target"],y["target"];n=c["localSymbol"]
        assert t["kind"]==u["kind"]=="local" and t["symbol"]==u["symbol"]==n and n in helper_sizes
        left,right=defs[(k[1],n)],defs[(k[2],n)]
        for d,m,v in ((left,t,c["representativeValue"]),(right,u,c["otherValue"])):
            assert d["binding"]==0 and d["type"]==2 and d["visibility"]==0 and d["section"]==".text"
            assert d["sectionType"]==1 and d["flags"]==6 and d["size"]==helper_sizes[n]==m["size"]
            assert d["value"]==m["value"]==v and not d["relocations"]
            assert len(bytes.fromhex(d["body"]))==d["size"]
        assert left["body"]==right["body"]
pairs={ (x["representative"],x["other"]):x for x in role["abiPairs"]}
expected_abi={("_ZNSt13runtime_errorC1EPKcm","_ZNSt13runtime_errorC2EPKcm"):(300,16),
              ("_ZNSt13runtime_errorD1Ev","_ZNSt13runtime_errorD2Ev"):(313,20)}
assert set(pairs)==set(expected_abi)
selected_archive=sdk/"sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a"
assert role["actualSelectedArchive"]==str(selected_archive) and role["actualMember"]=="stdexcept.obj"
for k,(size,n) in expected_abi.items():
    pair=pairs[k];l,r=pair["left"],pair["right"]
    assert pair["bodyAndRelocationsExact"] and not pair["sameAddress"]
    assert (l["symbol"],r["symbol"])==k and l["value"]!=r["value"]
    for d in (l,r):
        assert (d["binding"],d["type"],d["visibility"],d["sectionType"],d["flags"])==(1,2,0,1,6)
        assert d["section"]==".text" and d["size"]==size and len(bytes.fromhex(d["body"]))==size
        assert len(d["relocations"])==n
    assert l["body"]==r["body"] and l["relocations"]==r["relocations"]
for k,row in variants.items():
    assert approved[k]["kind"]=="actual-selected-abi-variant" and row==raw_unresolved[k]
    assert k[0]=="_ZNSt13runtime_errorC2ERKSs" and k[1]=="identifier_table"
    assert k[2] in ("posttoken","pp_lexer","translation_reader","pp_lexer_literals")
    assert set(row["differences"])=={"relocations"} and not row["literalCandidates"]
    rels=row["differences"]["relocations"];assert len(rels)==2
    for rel,off,pair in zip(rels,(48,148),expected_abi):
        l,r=rel["representative"],rel["other"]
        assert (l["offset"],l["type"],l["addend"])==(r["offset"],r["type"],r["addend"])==(off,4,-4)
        assert l["target"]["kind"]==r["target"]["kind"]=="named"
        assert (l["target"]["symbol"],r["target"]["symbol"])==pair
for k,row in literals.items():
    assert approved[k]["kind"]=="actual-immutable-local-literal" and len(row["literalCandidates"])==1
    lit=row["literalCandidates"][0];assert lit["type"]==2 and lit["addend"]==-4
    assert lit["offset"] in (38,62)
    for d in (lit["representative"],lit["other"]):
        assert d["kind"]=="literal" and d["symbol"].startswith("@__strlit__")
        assert (d["type"],d["visibility"],d["sectionType"],d["flags"],d["size"],d["internalRelocations"])==(1,0,1,2,42,0)
        assert d["section"]==".rodata" and bytes.fromhex(d["bytes"])==b"selected vector capacity exceeds max_size\x00"
assert len(approved)+weak["exactMatches"]==weak["representativeComparisons"]
# Bind the precise retained objects and actual selected archive identities.
actual=inventory["actualObjects"];assert len(actual)==32 and len(ids["objects"])==32
assert list(actual)==[x["role"] for x in ids["objects"]]
paths=[];observed_ids=[]
for row in ids["objects"]:
    src=actual[row["role"]];path=Path(row["path"]).resolve(strict=True)
    assert str(path)==src["object"] and src["objectBytes"]==row["bytes"]
    expected=(row["device"],row["inode"],row["bytes"],row["mtimeNs"],row["ctimeNs"])
    assert identity(path)==expected
    with path.open("rb") as inp:h=inp.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
    ob=load(path.parent/"observation.json")
    assert ob["rc"]==0 and ob["attempted"]==1 and ob["argv"][0]==str(driver)
    assert "--sysroot="+str(sdk/"sysroot") in ob["argv"] and ob["source"]==src["source"] and ob["objectBytes"]==row["bytes"]
    assert not ob["strictClaim"] and ob["linkActions"]==ob["targetActions"]==0
    paths.append(path);observed_ids.append((path,expected))
assert len(set(paths))==32 and sum(x.stat().st_size for x in paths)==2033888
archive_ids=[]
for row in inventory["archiveInventory"]:
    path=Path(row["path"]).resolve(strict=True);st=path.stat()
    assert path.is_relative_to(sdk/"sysroot")
    assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    archive_ids.append((path,identity(path)))
    if path==selected_archive:assert role["actualMember"] in row["members"]
assert len(archive_ids)==13 and selected_archive in [x[0] for x in archive_ids]
def unchanged():
    assert all(identity(path)==ident for path,ident in observed_ids+archive_ids)
unchanged()
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
summary={"scope":"ordinary-native-current32-posttoken-real-link-target","selectedSdk":str(sdk),
    "sourceInventory":str(inventory_path),"exactRoleReview":str(review_path),"objectIdentities":str(identity_path),
    "retainedObjects":32,"retainedObjectBytes":2033888,"weakExactMatches":1903,"reviewedCurrentLocalRows":16,
    "reviewedCurrentAbiVariantRows":4,"reviewedCurrentLiteralRows":6,"futureAliasWaiver":False,
    "actualCompileActions":0,"actualLinkActions":0,"actualTargetActions":0,"historicalObjectsUsed":False,
    "strictClaim":False,"wholeToolVerified":False,"actions":{}}
def save():(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
save()
def run(name,argv,data=None):
    argv=list(map(str,argv));trace=out/(name+".trace");start=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","32768","-e","trace=execve,execveat,connect",
        "-o",str(trace),*argv],input=data,cwd=out,env=env,capture_output=True,timeout=120)
    (out/(name+".stdout")).write_bytes(q.stdout);(out/(name+".stderr")).write_bytes(q.stderr)
    summary["actions"][name]={"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start,
        "stdoutBytes":len(q.stdout),"stderrBytes":len(q.stderr)}
    save()
    tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[argv[0]] and "execveat(" not in tr and "connect(" not in tr
    return q
image=out/"posttoken";facts=out/"link.json"
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
    "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
    "-fno-strict-aliasing","-I"+str(root/"dev/src")]
if a.retained_link:
    retained=a.retained_link.resolve(strict=True)
    assert retained.name=="receipts" and retained.parent.name=="cp153-current-posttoken-link-schema-correction-native"
    old=load(retained/"observation.json")
    assert old["scope"]==summary["scope"] and old["selectedSdk"]==str(sdk)
    assert old["sourceInventory"]==str(inventory_path) and old["exactRoleReview"]==str(review_path)
    assert old["objectIdentities"]==str(identity_path)
    assert old["actualLinkActions"]==1 and old["actualCompileActions"]==old["actualTargetActions"]==0
    actual=old["actions"]["internal-link"];image=retained/"posttoken";facts=retained/"link.json"
    assert actual["rc"]==0 and actual["stdoutBytes"]==actual["stderrBytes"]==0
    assert actual["argv"]==list(map(str,[*base,*paths,"--linker=cxclinker","--link-facts",facts,"-o",image]))
    assert identity(image)==(35,7098167,827784,1798398876447075308,1798398876447075308)
    assert old["linkProof"]==load(facts)
    summary["retainedLinkReceipt"]=str(retained)
    summary["retainedActualLinkActions"]=1;summary["retainedLinkAction"]=actual;save()
else:
    summary["actualLinkActions"]=1;save()
    q=run("internal-link",[*base,*paths,"--linker=cxclinker","--link-facts",facts,"-o",image])
    unchanged()
    if q.returncode!=0:
        if facts.exists():summary["linkFacts"]=load(facts);save()
        print("actual internal link refusal",q.returncode,q.stderr.decode(errors="replace"))
        raise SystemExit(1)
    print("actual internal link rc0",flush=True)
link_facts=load(facts)
assert link_facts["schema"]=="cxc.native-link-facts.v1" and link_facts["requested"]=="cpu"
proof=link_facts["proof"];summary["linkFacts"]=link_facts;summary["linkProof"]=proof;save()
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
assert proof["target"]=="linux-x86_64" and proof["linker"]=="cxclinker" and proof["sdkRoot"]==str(sdk)
assert proof["sdkSysroot"]==str(sdk/"sysroot") and proof["archiveInputs"]==13
assert proof["objects"]>=32 and proof["executableBytes"]==image.stat().st_size
with image.open("rb") as inp:h=inp.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(2,62)
image_identity=identity(image);summary["imageBytes"]=image.stat().st_size;save()
# Real original course goldens, only stored reference line endings differ.
for name in ("100-integer-zero","100-simple"):
    path=root/"pa2/tests"/(name+".t");ref=path.with_suffix(".ref")
    expected=ref.read_bytes().replace(b"\r\n",b"\n")
    assert (ref.parent/(ref.name+".exit_status")).read_text().strip()=="EXIT_SUCCESS"
    data=path.read_bytes();summary["actualTargetActions"]+=1;save()
    q=run(name,[image],data)
    summary["actions"][name].update({"fixture":str(path),"reference":str(ref),"inputBytes":len(data),
        "expectedOutputBytes":len(expected),"actualExactOutput":q.stdout==expected});save()
    assert q.returncode==0 and not q.stderr and q.stdout==expected,(name,q.returncode,q.stdout[:300],q.stderr)
# Existing native_translation_phase_cli.py original posttoken C++23 fixture.
data=b"join\\ \t\r\ned\n";summary["actualTargetActions"]+=1;save()
q=run("modern-splice",[image,"-std=c++23"],data)
assert q.returncode==0 and not q.stderr and q.stdout==b"identifier joined\neof\n",(q.returncode,q.stdout,q.stderr)
summary["actualTargetActions"]+=1;save()
q=run("invalid-option",[image,"--not-a-mode"],b"")
assert q.returncode==1 and not q.stdout and q.stderr==b"ERROR: invalid usage\n",(q.returncode,q.stdout,q.stderr)
unchanged();assert identity(image)==image_identity
summary["wholeToolVerified"]=True;save()
print("Actual retained32 Native internal link and four original posttoken scoped target controls PASS.")
