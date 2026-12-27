#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual current Native posttoken leaf/source owners and matched consumer sources."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-identifier","prior-remaining","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--prior-leaves",type=Path)
p.add_argument("--current-char",type=Path)
p.add_argument("--prior-consumers",type=Path)
p.add_argument("--prior-source-owners",type=Path)
p.add_argument("--prior-lexer-owners",type=Path)
for k in ("historical-entry","historical-tokenizer","historical-writer"):
    p.add_argument("--"+k,type=Path)
p.add_argument("--owners",nargs="+",choices=("utf8","ud_suffix","unicode_identifier","interchange_float",
    "fundamental_type","token_kind","arena","char_classes","post_tokenizer","post_token_writer","posttoken",
    "source_input","source_buffer","pp_lexer","translation_reader","pp_lexer_literals","pp_lexer_punctuators",
    "native_lexical_hints","gpu_compile_stages","stages_cpu","identifier_runs_cpu","comment_boundaries_cpu",
    "simple_quoted_runs","line_splice_columns","lexical_state_columns","physical_decimal_runs",
    "horizontal_whitespace_runs","native_identifier_run_lookup"),required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
assert len(set(a.owners))==len(a.owners)
char_gate="char_classes" in a.owners
consumer_names={"post_tokenizer","post_token_writer","posttoken"}
consumer_gate=bool(consumer_names&set(a.owners))
source_names={"source_input","source_buffer","pp_lexer"}
source_gate=bool(source_names&set(a.owners))
lexer_names={"translation_reader","pp_lexer_literals","pp_lexer_punctuators","native_lexical_hints","gpu_compile_stages"}
lexer_gate=bool(lexer_names&set(a.owners))
hint_names={"stages_cpu","identifier_runs_cpu","comment_boundaries_cpu","simple_quoted_runs",
    "line_splice_columns","lexical_state_columns","physical_decimal_runs","horizontal_whitespace_runs","native_identifier_run_lookup"}
hint_gate=bool(hint_names&set(a.owners))
history_args=(a.historical_entry,a.historical_tokenizer,a.historical_writer)
assert (
    (char_gate and a.owners==["char_classes"] and a.prior_leaves is not None and not a.current_char and not a.prior_consumers and not a.prior_source_owners and not a.prior_lexer_owners and not any(history_args)) or
    (consumer_gate and set(a.owners)<=consumer_names and a.prior_leaves and a.current_char and not a.prior_consumers and not a.prior_source_owners and not a.prior_lexer_owners and all(history_args)) or
    (source_gate and set(a.owners)<=source_names and a.prior_leaves and a.current_char and a.prior_consumers and not a.prior_source_owners and not a.prior_lexer_owners and not any(history_args)) or
    (lexer_gate and set(a.owners)<=lexer_names and a.prior_leaves and a.current_char and a.prior_consumers and a.prior_source_owners and not a.prior_lexer_owners and not any(history_args)) or
    (hint_gate and set(a.owners)<=hint_names and a.prior_leaves and a.current_char and a.prior_consumers and a.prior_source_owners and a.prior_lexer_owners and not any(history_args)) or
    (not char_gate and not consumer_gate and not source_gate and not lexer_gate and not hint_gate and a.prior_leaves is None and not a.current_char and not a.prior_consumers and not a.prior_source_owners and not a.prior_lexer_owners and not any(history_args))
)
def load(p):return json.loads(p.read_text())
prior=a.prior_remaining.resolve(strict=True)
actual=[a.prior_identifier.resolve(strict=True)]+[prior/x/"receipts"/x for x in
    ("text_literal","string_concatenation","number_literal")]
expected=[("identifier_table",56256),("text_literal",24016),("string_concatenation",33504),("number_literal",35160)]
if char_gate or consumer_gate or source_gate or lexer_gate or hint_gate:
    leaves=a.prior_leaves.resolve(strict=True)
    leaf_sizes=(("token_kind",30496),("arena",4520),("utf8",16112),("ud_suffix",27048),
        ("unicode_identifier",591296),("interchange_float",59584),("fundamental_type",6696))
    actual.extend(leaves/x/"receipts"/x for x,_ in leaf_sizes);expected.extend(leaf_sizes)
if consumer_gate or source_gate or lexer_gate or hint_gate:
    actual.append(a.current_char.resolve(strict=True));expected.append(("char_classes",6896))
if source_gate or lexer_gate or hint_gate:
    consumers=a.prior_consumers.resolve(strict=True)
    consumer_sizes=(("post_tokenizer",38512),("post_token_writer",31368),("posttoken",76152))
    actual.extend(consumers/x/"receipts"/x for x,_ in consumer_sizes);expected.extend(consumer_sizes)
if lexer_gate or hint_gate:
    source_owners=a.prior_source_owners.resolve(strict=True)
    source_sizes=(("source_input",35816),("source_buffer",39080),("pp_lexer",121768))
    actual.extend(source_owners/x/"receipts"/x for x,_ in source_sizes);expected.extend(source_sizes)
if hint_gate:
    lexer_owners=a.prior_lexer_owners.resolve(strict=True)
    lexer_sizes=(("translation_reader",35704),("pp_lexer_literals",44312),("pp_lexer_punctuators",35480),
        ("native_lexical_hints",139024),("gpu_compile_stages",47848))
    actual.extend(lexer_owners/x/"receipts"/x for x,_ in lexer_sizes);expected.extend(lexer_sizes)
imports={};definitions=set();weak_definitions=set()
for q,(owner,size) in zip(actual,expected):
    assert q.name==owner
    ob=load(q/"observation.json");raw=(q/"physical-symbols.txt").read_text()
    assert ob["attempted"]==1 and ob["rc"]==0 and ob["objectBytes"]==(q/"actual.obj").stat().st_size==size
    assert ob["argv"][0]==str(driver) and ob["linkActions"]==ob["targetActions"]==0 and not ob["strictClaim"]
    assert "--sysroot="+str(sdk/"sysroot") in ob["argv"]
    named=set(ob["namedPhysicalImports"])
    for sym in named:assert re.search(r"\bUND[ \t]+"+re.escape(sym)+r"[ \t]*$",raw,re.M)
    imports[q.name]=named
    definitions.update(re.findall(r"^\s*\d+:\s+\w+\s+\d+\s+(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+\w+\s+\d+\s+(\S+)\s*$",raw,re.M))
    weak_definitions.update(re.findall(r"^\s*\d+:\s+\w+\s+\d+\s+(?:FUNC|OBJECT|NOTYPE)\s+WEAK\s+\w+\s+\d+\s+(\S+)\s*$",raw,re.M))
all_und=set.union(*imports.values())
assert (len(all_und),len(all_und&definitions))==((141,68) if hint_gate else (120,46) if lexer_gate else (102,40) if source_gate else (69,22) if consumer_gate else (69,19) if char_gate else (60,3))
# Named current source demands, not maintenance or historical UND; map
# exact original definitions and verify real fresh strong ELF exports.
all_spec={
 "utf8":("support/unicode/utf8",3177,{"_Z10AppendUtf8RSsDi","_Z10DecodeUtf8PKhm"},set()),
 "ud_suffix":("lex/ud_suffix",1956,{"_Z19IsUserDefinedSuffixPKcjbb"},set()),
 "unicode_identifier":("support/unicode/identifier",9272,{"_ZN7unicode14NamedCharacterEPKcjRj"},set()),
 "interchange_float":("lex/interchange_float",18663,{"_Z20ScanInterchangeValuePKcjRK17InterchangeFormatRmS4_"},{"kBFloat16","kBinary128","kBinary16"}),
 "fundamental_type":("types/fundamental_type",5544,{"_Z22FloatingRepresentation15FundamentalTypeN12target_model6TargetE"},set()),
 "token_kind":("lex/token_kind",13685,{"_Z12FindCKeywordPKcj8CEditionbR9TokenKind","_Z15FindSimpleTokenPKcjR9TokenKind"},set()),
 "arena":("support/memory/arena",1590,{"_ZN5Arena13allocate_slowEmm","_ZN5Arena6rewindERKNS_4MarkE"},set()),
}
assert len(set.union(*(x[2]|x[3] for x in all_spec.values())))==13
if char_gate:
    char_demands={"_Z16IsAnnexE1Allowedi","_Z24IsC99IdentifierCharacterib","_Z28IsAnnexE2DisallowedInitiallyi"}
    assert char_demands<=imports["ud_suffix"]-definitions
    all_spec={"char_classes":("preprocess/lexer/char_classes",8123,char_demands,set())}
history={}
if consumer_gate:
    c1="_ZN13PostTokenizerC1ER13PPTokenCursorP15IdentifierTable13NumberDialectN12target_model6TargetEbh"
    c2="_ZN13PostTokenizerC2ER13PPTokenCursorP15IdentifierTable13NumberDialectN12target_model6TargetEbh"
    tokenizer={c1,c2,"_ZN13PostTokenizer4nextEv"}
    writer={"_ZN15PostTokenWriter5flushEv","_ZN15PostTokenWriter5writeERK9PostToken",
        "_ZN15PostTokenWriterC1ERN2cx6native12OutputStreamE","_ZN15PostTokenWriterC2ERN2cx6native12OutputStreamE",
        "_ZN15PostTokenWriterD1Ev","_ZN15PostTokenWriterD2Ev"}
    all_spec={
        "post_tokenizer":("lex/post_tokenizer",12049,tokenizer,set()),
        "post_token_writer":("lex/post_token_writer",4076,writer,set()),
        "posttoken":("posttoken",2427,{"main"},set()),
    }
    old_rows=[
        ("post_tokenizer",a.historical_tokenizer,"ordinary-native-posttoken-matching-tokenizer",38512),
        ("post_token_writer",a.historical_writer,"ordinary-native-original-posttoken-counted-writer",31336),
        ("posttoken",a.historical_entry,"ordinary-native-original-posttoken-counted-io",76136),
    ]
    for name,folder,scope,size in old_rows:
        q=folder.resolve(strict=True);ob=load(q/"observation.json");role,n,funcs,_=all_spec[name]
        assert ob["scope"]==scope and ob["rc"]==0 and ob["sourceBytes"]==n
        assert ob["objectBytes"]==(q/"actual.obj").stat().st_size==size
        assert Path(ob["argv"][0]).parent.parent.name=="installed-g1-cp103-provider-preopt-data-runtime"
        assert ob["argv"][0]!=str(driver) and ob.get("inventoryFlags",ob.get("flags"))==[]
        assert ob["linkActions"]==ob["targetActions"]==0 and not ob["strictClaim"]
        src=root/"dev/posttoken.cpp" if name=="posttoken" else root/"dev/src"/(role+".cpp")
        assert ob["source"]==str(src)
        raw=(q/"physical-symbols.txt").read_text()
        for sym in funcs:assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(sym)+r"$",raw,re.M)
        history[name]={"receipt":str(q),"source":str(src),"priorObjectBytes":size,"priorDriver":ob["argv"][0]}
    old_entry=load(a.historical_entry.resolve(strict=True)/"observation.json")
    assert {c1,"_ZN13PostTokenizer4nextEv","_ZN15PostTokenWriter5flushEv","_ZN15PostTokenWriter5writeERK9PostToken",
        "_ZN15PostTokenWriterC1ERN2cx6native12OutputStreamE","_ZN15PostTokenWriterD1Ev"}<=set(old_entry["namedPhysicalImports"])
if source_gate:
    all_spec={
        "source_input":("preprocess/source/source_input",1873,{"_Z15ReadSourceBytesP7cx_FILE15SourceInputMode"},set()),
        "source_buffer":("preprocess/source/source_buffer",3102,{"_Z17FormatSourceErrorRK12SourceBufferRK11SourceError",
            "_ZN12SourceBufferC1ESs17SourceTranslation"},set()),
        "pp_lexer":("preprocess/lexer/pp_lexer",28642,{"_ZN7PPLexerC1ERK12SourceBufferRK14PPLexerOptions"},{"_ZTV7PPLexer"}),
    }
    # All five demanded symbols are actual current entry imports, with
    # no prior current strong or weak definition. Vtable binding must
    # be observed from the actual destination object, not guessed.
    new_demand=set.union(*(x[2]|x[3] for x in all_spec.values()))
    assert len(new_demand)==5 and new_demand<=imports["posttoken"]-definitions-weak_definitions
lexer_headers={}
if lexer_gate:
    all_spec={
        "translation_reader":("preprocess/source/translation_reader",4013,{"_ZNK17TranslationReader12logical_slowEjb","_ZNK17TranslationReader16spliced_new_lineEjjb"},set()),
        "pp_lexer_literals":("preprocess/lexer/pp_lexer_literals",9472,{"_ZN7PPLexer18lex_quoted_literalE11PPTokenKindS0_",
            "_ZN7PPLexer19try_lex_header_nameEv","_ZN7PPLexer22lex_raw_string_literalEv"},set()),
        "pp_lexer_punctuators":("preprocess/lexer/pp_lexer_punctuators",13794,{"_ZN7PPLexer18try_lex_punctuatorEv",
            "_ZNK7PPLexer18is_encoding_prefixEv","_ZNK7PPLexer19is_character_prefixEv",
            "_ZNK7PPLexer20is_raw_string_prefixEv","_ZNK7PPLexer24identifier_like_operatorEv"},set()),
        "native_lexical_hints":("gpu_compile/native_lexical_hints",4832,{"_ZN3cxc11gpu_compile20native_lexical_hintsERKSsRKSt6vectorINS0_9ByteClassESaIS4_EENS0_6DeviceEb"},set()),
        "gpu_compile_stages":("gpu_compile/stages",3143,{"_ZN3cxc11gpu_compile8classifyERKSsNS0_6DeviceE"},set()),
    }
    lexer_headers={"translation_reader":"preprocess/source/translation_reader.h",
        "pp_lexer_literals":"preprocess/lexer/pp_lexer.h","pp_lexer_punctuators":"preprocess/lexer/pp_lexer.h",
        "native_lexical_hints":"gpu_compile/native_lexical_hints.hpp","gpu_compile_stages":"gpu_compile/stages.hpp"}
    demand=set.union(*(x[2] for x in all_spec.values()))
    assert len(demand)==12 and demand<=(imports["pp_lexer"]|imports["source_buffer"])-definitions-weak_definitions
hint_headers={}
hint_wrapper_inputs={}
if hint_gate:
    all_spec={
        "stages_cpu":("gpu_compile/stages_cpu",5294,{"_ZN3cxc11gpu_compile12classify_cpuERKSs","_ZN3cxc11gpu_compile8flow_cpuERKNS0_9FlowGraphEj"},set()),
        "identifier_runs_cpu":("gpu_compile/native_identifier_runs_cpu",31,{"_ZN3cxc11gpu_compile15identifier_runsERKSt6vectorINS0_14IdentifierByteESaIS2_EENS0_6DeviceE"},set()),
        "comment_boundaries_cpu":("gpu_compile/native_comment_boundaries_cpu",42,{"_ZN3cxc11gpu_compile18comment_boundariesERKSsRKNS0_19LexicalStateColumnsERKSt6vectorINS0_12CommentQueryESaIS7_EENS0_6DeviceE"},set()),
        "simple_quoted_runs":("gpu_compile/simple_quoted_runs",3417,{"_ZN3cxc11gpu_compile18simple_quoted_runsERKSsRKNS0_19LexicalStateColumnsENS0_6DeviceE"},set()),
        "line_splice_columns":("gpu_compile/line_splice_columns",1138,{"_ZN3cxc11gpu_compile19line_splice_columnsERKSsNS0_6DeviceE"},set()),
        "lexical_state_columns":("gpu_compile/lexical_state_columns",1519,{"_ZN3cxc11gpu_compile21lexical_state_columnsERKSsNS0_6DeviceEm"},set()),
        "physical_decimal_runs":("gpu_compile/physical_decimal_runs",3342,{"_ZN3cxc11gpu_compile21physical_decimal_runsERKSsNS0_6DeviceE"},set()),
        "horizontal_whitespace_runs":("gpu_compile/horizontal_whitespace_runs",1569,{"_ZN3cxc11gpu_compile26horizontal_whitespace_runsERKSsNS0_6DeviceE"},set()),
        "native_identifier_run_lookup":("gpu_compile/native_identifier_run_lookup",3854,{"_ZN3cxc11gpu_compile25NativeIdentifierRunLookupC1ESsNS0_14IdentifierRunsE",
            "_ZNK3cxc11gpu_compile25NativeIdentifierRunLookup4findEmRSt17basic_string_viewIcSt11char_traitsIcEE"},set()),
    }
    hint_headers={name:role+".hpp" for name,(role,*_) in all_spec.items()}
    hint_headers.update(stages_cpu="gpu_compile/stages.hpp",identifier_runs_cpu="gpu_compile/identifier_runs.hpp",
        comment_boundaries_cpu="gpu_compile/lexical_comment_boundaries.hpp")
    hint_wrapper_inputs={"identifier_runs_cpu":("gpu_compile/identifier_runs.cu",5835),
        "comment_boundaries_cpu":("gpu_compile/lexical_comment_boundaries.cu",8862)}
    demand=set.union(*(x[2] for x in all_spec.values()))
    assert len(demand)==11 and demand<=(imports["native_lexical_hints"]|imports["gpu_compile_stages"])-definitions-weak_definitions
spec=[];rows={}
for name in a.owners:
    role,n,funcs,objects=all_spec[name]
    demand=funcs|objects
    if not consumer_gate:assert demand<=all_und-definitions
    src=root/"dev/posttoken.cpp" if consumer_gate and name=="posttoken" else root/"dev/src"/(role+".cpp")
    assert src.is_file() and src.stat().st_size==n
    rows[role]={"source":str(src),"relative":str(src.relative_to(root)),"flags":[],
                "sourceBytes":n,"actualDemand":sorted(demand),
                "actualDemandOwners":{x:sorted(k for k,v in imports.items() if x in v) for x in sorted(demand)}}
    if consumer_gate:
        rows[role]["historicalRole"]=history[name]
        del rows[role]["actualDemand"];del rows[role]["actualDemandOwners"]
    if lexer_gate:rows[role]["header"]=str(root/"dev/src"/lexer_headers[name])
    if hint_gate:
        rows[role]["header"]=str(root/"dev/src"/hint_headers[name])
        if name in hint_wrapper_inputs:
            wrapper,extent=hint_wrapper_inputs[name];w=root/"dev/src"/wrapper
            assert w.stat().st_size==extent
            rows[role]["wrapperInput"]={"path":str(w),"bytes":extent}
    spec.append((name,role,n,funcs,objects))
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start_all=time.monotonic_ns()
summary={"scope":"ordinary-native-current-posttoken-cpu-hint-owners" if hint_gate else
         "ordinary-native-current-posttoken-lexer-support-owners" if lexer_gate else
         "ordinary-native-current-posttoken-source-owners" if source_gate else
         "ordinary-native-current-posttoken-consumers" if consumer_gate else "ordinary-native-current-posttoken-leaf-owners",
         "currentDemandReceipts":[str(x) for x in actual],"historicalObjectsUsed":False,"historicalConsumerRoles":history,
         "selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,"actions":{},
         "requestedOwners":a.owners,"stopOnFirstRefusal":True,
         "linkActions":0,"targetActions":0,"strictClaim":False,"wholeToolVerified":False}
def save():(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src")]
for name,role,n,funcs,objects in spec:
    row=rows[role];src=root/row["relative"];folder=out/name;folder.mkdir()
    obj=folder/"actual.obj";typed=folder/"typed.json";deps=folder/"dependencies.json";diag=folder/"diagnostics.json"
    argv=[*base,*row["flags"],"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
          "--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
    trace=folder/"compile.trace";start=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
        "-o",str(trace),*argv],cwd=folder,env=env,capture_output=True,timeout=120)
    elapsed=time.monotonic_ns()-start
    (folder/"stdout").write_bytes(q.stdout);(folder/"stderr").write_bytes(q.stderr)
    ob={"row":row,"source":str(src),"sourceBytes":n,"argv":argv,"attempted":1,"rc":q.returncode,"elapsedNs":elapsed,
        "linkActions":0,"targetActions":0,"strictClaim":False}
    summary["actions"][name]=ob
    def record():
        (folder/"observation.json").write_text(json.dumps(ob,indent=2)+"\n");save()
    record()
    tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[argv[0]] and "execveat(" not in tr and "connect(" not in tr
    if q.returncode:
        assert not obj.exists()
        if diag.exists():ob["actualDiagnostics"]=load(diag)
        record();print(json.dumps(summary));print(q.stderr.decode(errors="replace"));raise SystemExit(1)
    t=load(typed);d=load(deps);g=load(diag)
    assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
    assert d["objectBytes"]==obj.stat().st_size
    physical=set()
    for x in d["inputs"]:
        path=Path(x["path"]);st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"])
        physical.add(path.resolve(strict=True))
    header=Path(row["header"]) if "header" in row else src.with_suffix(".h")
    assert src in physical and (name=="posttoken" or header in physical)
    if "wrapperInput" in row:
        wrapper=Path(row["wrapperInput"]["path"])
        assert wrapper in physical and wrapper.stat().st_size==row["wrapperInput"]["bytes"]
    assert all(x==src or x.is_relative_to(root/"dev/src") or x.is_relative_to(sdk/"sysroot") for x in physical)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (folder/"physical-symbols.txt").write_text(raw)
    for sym in funcs:assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(sym)+r"$",raw,re.M)
    object_roles={}
    for sym in objects:
        found=re.findall(r"^\s*\d+:\s+\w+\s+(\d+)\s+OBJECT\s+(GLOBAL|WEAK)\s+DEFAULT\s+(\d+)\s+"+re.escape(sym)+r"$",raw,re.M)
        assert len(found)==1 and int(found[0][0])>0 and int(found[0][2])>0
        size,binding,section=found[0]
        assert binding=="GLOBAL" or (source_gate and name=="pp_lexer" and sym=="_ZTV7PPLexer")
        object_roles[sym]={"bytes":int(size),"binding":binding,"section":int(section)}

    tls=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
    assert not tls or (set(tls)=={"R_X86_64_TPOFF32"} and re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M))
    ob.update({"objectBytes":obj.stat().st_size,"actualStrongFunctions":sorted(funcs),"actualStrongObjects":sorted(sym for sym,row in object_roles.items() if row["binding"]=="GLOBAL"),"actualObjectRoles":object_roles,
               "actualEhTpoff32":len(tls),"namedPhysicalImports":sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
               "typedWork":t["work"],"lowering":t["lowering"],
               "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")}})
    record()
summary["elapsedNs"]=time.monotonic_ns()-start_all;save();print(json.dumps(summary))
