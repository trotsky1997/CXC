#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual proposed provisional CXC compile and selected link, no compile-only Strict acceptance."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path

def load(p):return json.loads(p.read_text())
def meta_offset(blob):
    assert blob[:6]==b'\x7fELF\x02\x01'
    shoff=struct.unpack_from('<Q',blob,40)[0]
    size,num,names=struct.unpack_from('<HHH',blob,58)
    assert size==64 and 0<names<num and shoff+num*size<=len(blob)
    n=shoff+names*size
    off,extent=struct.unpack_from('<QQ',blob,n+24)
    table=blob[off:off+extent]
    found=[]
    for i in range(1,num):
        s=shoff+i*size
        name,kind,flags=struct.unpack_from('<IIQ',blob,s)
        end=table.index(b'\0',name)
        if table[name:end]==b'.cxc.runtime.obligations':
            o,n=struct.unpack_from('<QQ',blob,s+24)
            assert kind==1 and flags==0 and 0<n<=256 and o+n<=len(blob)
            found.append((s,o,i))
    assert len(found)==1
    return found[0]

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--cxc',type=Path,required=True)
    p.add_argument('--directory',type=Path,required=True)
    a=p.parse_args(); cxc=a.cxc.resolve();sdk=cxc.parent.parent
    root=a.directory.resolve();root.mkdir(parents=True,exist_ok=False)
    fixture=Path(__file__).resolve().parent/'fixtures/native_allocation_lifetime'
    actions={}
    env={**os.environ,'LC_ALL':'C','NO_COLOR':'1'}
    common=[str(cxc),'--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
            '--sysroot='+str(sdk/'sysroot'),'--sdk-component=freestanding-runtime',
            '-ffreestanding','-nostdinc','-nostdinc++','-O0']
    def act(label,argv,expect):
        before=time.monotonic_ns()
        with (root/(label+'.stdout')).open('wb') as out,(root/(label+'.stderr')).open('wb') as err:
            q=subprocess.run(['strace','-f','-s','4096','-e','trace=execve,mmap,munmap','-o',str(root/(label+'.trace')),*map(str,argv)],
                             cwd=root,env=env,stdout=out,stderr=err)
        row={'argv':list(map(str,argv)),'exitCode':q.returncode,'elapsedNs':time.monotonic_ns()-before}
        actions[label]=row;(root/(label+'.json')).write_text(json.dumps(row,indent=2))
        assert (q.returncode==expect if expect is not None else q.returncode!=0),row
        return row
    def compile_args(src,obj,receipt,typed,deps):
        return common+['--ownership-facts='+str(receipt),'--typed-facts='+str(typed),'--dependency-facts='+str(deps),'-c',str(src),'-o',str(obj)]
    source=fixture/'role_main.cpp'
    obj,receipt,typed,deps=(root/x for x in ('witness.obj','provisional.json','typed.json','deps.json'))
    act('provisional-compile',compile_args(source,obj,receipt,typed,deps),0)
    r=load(receipt); o=r['obligations'][0]; blob=obj.read_bytes()
    assert r['schema']=='cxc.native-runtime-obligations.v1' and r['scope']=='native-selected-runtime-obligations-v1'
    assert r['provisional'] is True and r['accepted'] is False and r['compileProofComplete'] is True
    assert r['source']==str(source) and r['object']==str(obj) and r['objectBytes']==len(blob)
    assert o['extent']==33 and o['size']==47 and o['allocationField']==15 and o['releaseField']==35
    assert not Path(str(obj)+'.native-safety.jsonl').exists()
    metadata_header,metadata,metadata_index=meta_offset(blob)
    assert blob[metadata:metadata+7]==b'CXCROB1'
    # Wrong output spelling selects Host EH/STT_NOTYPE in ordinary mode.
    # The explicit provisional route refuses before changing a prior
    # object or the previously accepted nonfinal receipt.
    wrong_suffix=root/'wrong-suffix.o';wrong_suffix.write_bytes(blob)
    before_suffix=(wrong_suffix.read_bytes(),obj.read_bytes(),receipt.read_bytes(),typed.read_bytes(),deps.read_bytes())
    act('wrong-object-suffix',compile_args(source,wrong_suffix,receipt,typed,deps),None)
    assert 'provisional runtime obligation requires explicit .obj Course object output' in (root/'wrong-object-suffix.stderr').read_text()
    assert before_suffix==(wrong_suffix.read_bytes(),obj.read_bytes(),receipt.read_bytes(),typed.read_bytes(),deps.read_bytes())
    strict=root/'strict.obj'
    act('default-strict-refusal',common+['--strict','--safety-report='+str(root/'strict.jsonl'),'-c',str(source),'-o',str(strict)],None)
    assert not strict.exists()
    for name in ('alias','double_free','escape','missing_free','null_free','unknown_extent'):
        paths=[root/(name+x) for x in ('.obj','.provisional.json','.typed.json','.deps.json')]
        act('source-refusal-'+name,compile_args(fixture/('role_negative_'+name+'.cpp'),*paths),None)
        assert all(not x.exists() for x in paths),name
    app,facts=root/'witness.app',root/'link.json'
    def link_args(inputs,app,facts):
        return common+['--linker=cxclinker','--link-facts',str(facts),*map(str,inputs),'-o',str(app)]
    act('selected-link',link_args([obj],app,facts),0)
    link=load(facts); q=link['proof']; c=link['runtimeObligationClosure']
    assert c['closed'] is True and c['providerMember']=='alloc.obj' and c['runtimeMember']=='host.obj'
    assert q['accepted'] is True and q['validatedInputs'] is True and q['validatedImage'] is True
    assert q['runtimeMappedAllocation'] is False and q['sdkCstdlibMembersSelected']==q['sdkStdioMembersSelected']==1
    assert c['providerArchive']==q['sdkCstdlibArchive']==r['selectedArchive'] and c['runtimeArchive']==q['sdkStdioArchive']
    assert c['runtimeRelocationChecks']==7
    assert {k:c[k] for k in ('function','section','offset','size','extent','binding','visibility','lowirCorrelation')}=={k:o[k] for k in ('function','section','offset','size','extent','binding','visibility','lowirCorrelation')}
    image=app.read_bytes();assert len(image)==q['executableBytes']
    assert [x['targetName'] for x in c['sites']]==['malloc','free','cxcrt_allocate','cxcrt_deallocate']
    for row in c['sites']:
        off=row['imageOffset']; field=image[off:off+4]
        assert image[off-1]==0xe8 and list(field)==row['field']
        assert row['place']+4+struct.unpack('<i',field)[0]==row['target']
    act('target',[app],42)
    trace=(root/'target.trace').read_text()
    maps=re.findall(r'mmap\(NULL, 72, [^\n]+ = (0x[0-9a-f]+)',trace)
    assert len(maps)==1 and re.search(r'munmap\('+maps[0]+r', 72\)\s+= 0',trace)
    saved=(app.read_bytes(),facts.read_bytes(),obj.read_bytes(),receipt.read_bytes())
    changed=bytearray(blob);changed[metadata]^=1
    damaged=root/'damaged.obj';damaged.write_bytes(changed)
    act('bad-metadata',link_args([damaged],app,facts),None)
    assert saved==(app.read_bytes(),facts.read_bytes(),obj.read_bytes(),receipt.read_bytes())
    # Mutate only the actual reserved section header fields, retaining
    # the real ELF body and all other sections. No mutated target runs.
    for label,offset,fmt,value in (
        ('type',4,'<I',3),('alloc',8,'<Q',2),('size',32,'<Q',0),('align',48,'<Q',8)):
        bad=bytearray(blob);struct.pack_into(fmt,bad,metadata_header+offset,value)
        path=root/('metadata-'+label+'.obj');path.write_bytes(bad)
        act('bad-metadata-'+label,link_args([path],app,facts),None)
        err=(root/('bad-metadata-'+label+'.stderr')).read_text()
        assert 'invalid reserved runtime obligation ELF section' in err,err
        assert saved==(app.read_bytes(),facts.read_bytes(),obj.read_bytes(),receipt.read_bytes())
    # Real existing RELA table redirected to the reserved section:
    # decoder must refuse before attempting to read or apply the entries.
    shoff=struct.unpack_from('<Q',blob,40)[0]
    shsize,shnum=struct.unpack_from('<HH',blob,58)
    rela=next(shoff+i*shsize for i in range(1,shnum)
              if struct.unpack_from('<I',blob,shoff+i*shsize+4)[0]==4)
    bad=bytearray(blob);struct.pack_into('<I',bad,rela+44,metadata_index)
    path=root/'metadata-relocation.obj';path.write_bytes(bad)
    act('bad-metadata-relocation',link_args([path],app,facts),None)
    assert 'reserved runtime obligation section has relocation table' in (root/'bad-metadata-relocation.stderr').read_text()
    assert saved==(app.read_bytes(),facts.read_bytes(),obj.read_bytes(),receipt.read_bytes())
    act('duplicate-input',link_args([obj,obj],app,facts),None)
    assert saved==(app.read_bytes(),facts.read_bytes(),obj.read_bytes(),receipt.read_bytes())
    # Real alternate source definition: compile only, never execute the
    # object. Exact transaction must reject a foreign caller/provider.
    alternate=root/'foreign.cpp'
    alternate.write_text('extern "C" void* malloc(__SIZE_TYPE__) noexcept { return nullptr; }\nextern "C" void free(void*) noexcept {}\n')
    foreign=root/'foreign.obj'
    act('foreign-provider-object',common+['-c',alternate,'-o',foreign],0)
    act('foreign-provider',link_args([obj,foreign],app,facts),None)
    err=(root/'foreign-provider.stderr').read_text()
    assert 'allocation obligation requires actual one-member selected cstdlib closure' in err or 'allocation obligation foreign or alternate provider definition' in err,err
    assert saved==(app.read_bytes(),facts.read_bytes(),obj.read_bytes(),receipt.read_bytes())
    # Exact selected scope absent: never create output or overwrite prior.
    wrong=[v for v in common if v not in ('--sdk-component=freestanding-runtime','-ffreestanding')]
    act('wrong-selected-closure',wrong+['--linker=cxclinker','--link-facts',facts,obj,'-o',app],None)
    assert saved==(app.read_bytes(),facts.read_bytes(),obj.read_bytes(),receipt.read_bytes())
    (root/'observation.json').write_text(json.dumps({'scope':r['scope'],'provisionalAccepted':False,
        'fullNativeStrictSelfBootstrapAccepted':False,'linkClosure':c,'actualTarget':42,'actualMappings':1,
        'actualReleases':1,'actions':actions},indent=2))
    print('Actual selected provisional compile, four physical linked calls and fail-closed controls PASS')
if __name__=='__main__':main()
