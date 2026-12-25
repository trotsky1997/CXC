# SPDX-License-Identifier: Apache-2.0
"""P1.8 native JSON capture and distinct typed compile-facts sidecar."""
import argparse
import base64
import json
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    a=p.parse_args()
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        (d/'good.cpp').write_text('const char* message = "π snow";\nint answer() { return 42; }\n',encoding='utf8')
        (d/'bad.cpp').write_text('int error() { return missing_name; }\n')
        initial={x.name for x in d.iterdir()}
        profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu']
        def run(*flags):
            return subprocess.run(profile+list(flags),cwd=d,capture_output=True,timeout=30)
        def envelope(result,ok):
            v=json.loads(result.stdout)
            assert not result.stderr and v['schema']=='cxc.compile.v1',result
            assert v['ok'] is ok and v['exitCode']==result.returncode,v
            assert (result.returncode==0)==ok,result.returncode
            for field in ('stdout','stderr'):
                encoding=v[field+'Encoding']
                assert encoding in ('utf-8','base64'),v
                data=v[field].encode('utf8') if encoding=='utf-8' else base64.b64decode(v[field],validate=True)
                assert len(data)==v[field+'Bytes'],(field,v)
                v[field+'_decoded']=data
            return v
        # Independent ordinary preprocessing stream is the exact byte oracle.
        ordinary=run('-E','-P','good.cpp')
        assert ordinary.returncode==0 and ordinary.stdout,ordinary
        pre=run('--json','-E','-P','good.cpp')
        v=envelope(pre,True)
        assert v['stdout_decoded']==ordinary.stdout and v['stderr_decoded']==ordinary.stderr,v
        assert v['stdoutEncoding']=='utf-8' and 'answer' in v['stdout'],v
        assert v['factsStatus']=='native' and v['diagnosticFacts'] is None and v['diagnostics']==[],v
        assert {x.name for x in d.iterdir()}==initial
        # Actual failed native compilation preserves diagnostic bytes and
        # process status, and never leaves a successful object artifact.
        failure=run('-c','bad.cpp','-o','never.o')
        assert failure.returncode!=0 and b'undeclared name' in failure.stderr,failure
        wrapped=run('--json','-c','bad.cpp','-o','never.o')
        bad=envelope(wrapped,False)
        assert bad['stdout_decoded']==failure.stdout and bad['stderr_decoded']==failure.stderr,bad
        assert bad['factsStatus']=='native' and bad['diagnostics']==[],bad
        assert {x.name for x in d.iterdir()}==initial
        # Explicit compile-facts is a separate actual typed producer, not
        # the unavailable implicit hosted diagnostic records.
        compiled=run('--json','-c','good.cpp','--compile-facts','typed.json','-o','good.o')
        facts_env=envelope(compiled,True)
        assert facts_env['factsStatus']=='native' and facts_env['diagnosticFacts'] is None,facts_env
        fact=json.loads((d/'typed.json').read_text())
        assert fact['factsSchema']=='cxc.lowir-facts.v1' and fact['requested']=='cpu',fact
        assert any(row['name']=='answer' for row in fact['functions']),fact
        assert (d/'good.o').read_bytes()[:4]==b'\x7fELF'
        assert {x.name for x in d.iterdir()}==initial|{'typed.json','good.o'}
        print('NATIVE_COMPILE_JSON_FACTS_BOUNDARY_PASS')
if __name__=='__main__':
    main()
