#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""The actual selected finite stdexcept archive: exact structural controls."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path

def members(data):
    assert data[:8]==b'!<arch>\n'
    cursor=8;rows={}
    while cursor<len(data):
        name=data[cursor:cursor+16].rstrip()
        size=int(data[cursor+48:cursor+58].strip())
        assert data[cursor+58:cursor+60]==b'`\n' and cursor+60+size<=len(data)
        assert name not in rows
        rows[name]=(cursor+60,size);cursor+=60+size+size%2
    assert cursor==len(data) and set(rows)=={b'/',b'stdexcept.obj/'}
    return rows

def elf(data):
    base,size=members(data)[b'stdexcept.obj/'];image=data[base:base+size]
    assert image[:6]==b'\x7fELF\x02\x01' and struct.unpack_from('<HH',image,16)==(1,62)
    shoff=struct.unpack_from('<Q',image,40)[0];ents,num=struct.unpack_from('<HH',image,58)
    assert ents==64 and shoff+ents*num<=size
    secs=[struct.unpack_from('<II4QII2Q',image,shoff+i*64) for i in range(num)]
    table,=[s for s in secs if s[1]==2];strings=secs[table[6]]
    names={}
    for i in range(table[5]//table[9]):
        row=base+table[4]+i*table[9];offset=struct.unpack_from('<I',data,row)[0]
        start=base+strings[4]+offset;end=data.index(b'\0',start,base+strings[4]+strings[5])
        name=data[start:end]
        if name:
            assert name not in names;names[name]=(i,start)
    return base,secs,names

def wrong_name(data,name,replace):
    base,secs,names=elf(data)
    assert len(name)==len(replace) and name in names and replace not in names
    _,start=names[name];changed=bytearray(data);changed[start:start+len(name)]=replace
    return changed

def wrong_group(data):
    name=b'__cppgm_comdat_exports.19:_ZNSt9bad_allocC1Ev19:_ZNSt9bad_allocC2Ev'
    return wrong_name(data,name,name.replace(b'bad_alloc',b'bad_alloq',1))

def wrong_import(data):
    return wrong_name(data,b'strlen',b'strlex')

def wrong_type_name(data):
    base,sections,names=elf(data)
    idx,_=names[b'_ZTSSt11logic_error']
    symtab,=[s for s in sections if s[1]==2]
    sym=base+symtab[4]+idx*symtab[9]
    ndx=struct.unpack_from('<H',data,sym+6)[0]
    value,size=struct.unpack_from('<QQ',data,sym+8)
    section=sections[ndx];offset=base+section[4]+value
    assert data[offset:offset+size]==b'St11logic_error\x00' and size==16
    changed=bytearray(data);changed[offset+4]=ord('X')
    return changed

def wrong_vtable(data):
    base,sections,names=elf(data)
    old=names[b'_ZTISt11logic_error'][0];wrong=names[b'_ZTISt13runtime_error'][0]
    table=names[b'_ZTVSt11logic_error'][0]
    symtab,=[s for s in sections if s[1]==2];sym=base+symtab[4]+table*symtab[9]
    ndx=struct.unpack_from('<H',data,sym+6)[0]
    value=struct.unpack_from('<Q',data,sym+8)[0]
    matches=[]
    for section in sections:
        if section[1]==4 and section[7]==ndx:
            for i in range(section[5]//section[9]):
                at=base+section[4]+i*section[9];off,info,add=struct.unpack_from('<QQq',data,at)
                if off==value+8:
                    assert info>>32==old and info&0xffffffff==1 and add==0
                    matches.append(at)
    assert len(matches)==1
    changed=bytearray(data);struct.pack_into('<Q',changed,matches[0]+8,(wrong<<32)|1)
    return changed

def wrong_index(data):
    base,size=members(data)[b'/'];count=struct.unpack_from('>I',data,base)[0]
    assert count==72
    start=base+4+count*4
    name=b'_ZNSt11logic_errorC1EPKc\0'
    assert data[start:base+size].count(name)==1
    off=data.index(name,start,base+size)
    changed=bytearray(data);changed[off+len(name)-2]=ord('X')
    return changed

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
    a=p.parse_args();sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=True)
    archive=sdk/'sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a'
    assert archive.is_file() and not archive.is_symlink();original=archive.read_bytes()
    assert sum(s[1]==17 for s in elf(original)[1])==17
    seen=[]
    def inspect(label,root,selected,expected,expected_message=None):
        exe=root/'bin/cxc';argv=[exe,'sdk','inspect','--root',root,'--target','linux-x64','--json']
        if selected:argv+=['--component','freestanding-runtime']
        trace=out/(label+'.trace');start=time.monotonic_ns()
        r=subprocess.run(['strace','-f','-e','trace=execve,openat','-s','8192','-o',str(trace),*map(str,argv)],capture_output=True,timeout=60,env={**os.environ,'LC_ALL':'C','NO_COLOR':'1'})
        seen.append({'label':label,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start})
        (out/(label+'.stdout')).write_bytes(r.stdout);(out/(label+'.stderr')).write_bytes(r.stderr);(out/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
        tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[str(exe)]
        assert r.returncode==expected,(label,r.returncode,r.stderr)
        if expected==0:
            j=json.loads(r.stdout);assert j['accepted']
            if selected:
                c=j['components']['freestanding-stdexcept']
                assert 'freestanding-stdexcept' in j['selectedComponents'] and c['archiveMembers']==1 and c['archiveBytes']==len(original)
            else:
                assert j['selectedComponents']==['core']
                assert all(j['work']['stdexcept'+k]==0 for k in ('HeaderFiles','HeaderBytes','ArchiveBytes','ArchiveMembers'))
                assert 'libcxrt-stdexcept.a' not in tr
        else:
            message=r.stderr.decode(errors='replace')
            assert not r.stdout.strip() and 'native freestanding stdexcept archive:' in message and expected_message in message,(label,message)
            assert 'libcxrt-stdexcept.a' in tr
    # Same filesystem hardlinks only to the unchanged input materials,
    # break target archive link before mutation. No real installed SDK edit.
    with tempfile.TemporaryDirectory(prefix='.stdexcept-archive-control-',dir=sdk.parent) as tmp:
        clone=Path(tmp)/'sdk';shutil.copytree(sdk,clone,copy_function=os.link)
        copied=clone/archive.relative_to(sdk);copied.unlink();copied.write_bytes(original)
        for label,change,msg in (
            ('wrong-group',wrong_group,'unexpected stdexcept COMDAT identity'),
            ('wrong-import',wrong_import,'unproved stdexcept external import'),
            ('wrong-type-name',wrong_type_name,'unexpected stdexcept RTTI type-name bytes'),
            ('wrong-vtable',wrong_vtable,'stdexcept vtable/RTTI pointer slot identity mismatch'),
            ('wrong-index',wrong_index,'stdexcept index/member definition mismatch')):
            copied.write_bytes(change(original))
            if label=='wrong-group':inspect('corrupt-unselected',clone,False,0)
            inspect(label,clone,True,2,msg)
        copied.write_bytes(original);inspect('restored',clone,True,0)
    assert archive.read_bytes()==original
    print('Actual selected stdexcept exact group/import/RTTI/vtable/index, default isolation and restore PASS')
if __name__=='__main__':main()
