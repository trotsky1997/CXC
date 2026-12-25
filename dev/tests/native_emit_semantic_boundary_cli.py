# SPDX-License-Identifier: Apache-2.0
"""P1.1/P1.2 actual ordered TU dumps and semantic-stage failures."""
import argparse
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
        (d/'a.cpp').write_text('int alpha_identity(int n) { return n; }\n')
        (d/'b.cpp').write_text('bool beta_flag(bool enabled) { return enabled; }\n')
        (d/'bad.cpp').write_text('int malformed_semantics() { return missing_name; }\n')
        profile=['--backend=native','--compile-device=cpu']
        def run(*flags):
            return subprocess.run([str(a.compiler.resolve()),*flags],cwd=d,capture_output=True,text=True,timeout=30)
        for kind in ('ast','types','semantics'):
            new=run('emit',kind,*profile,'a.cpp','b.cpp','-o',kind+'.new')
            old=run('--emit-'+kind,*profile,'a.cpp','b.cpp','-o',kind+'.old')
            assert new.returncode==old.returncode==0,(kind,new.stderr,old.stderr)
            value=(d/(kind+'.new')).read_text()
            assert value==(d/(kind+'.old')).read_text(),kind
            assert value.startswith('2 translation units\n'),value
            one=value.split('start translation unit ')[1:]
            assert len(one)==2 and all('end translation unit' in unit for unit in one),value
            assert 'alpha_identity' in one[0] and 'beta_flag' not in one[0],one[0]
            assert 'beta_flag' in one[1] and 'alpha_identity' not in one[1],one[1]
        # AST is only syntactic: a well-formed but unresolved name
        # emits an actual AST, not a semantic acceptance.
        syntax=run('emit','ast',*profile,'bad.cpp','-o','syntax.ast')
        assert syntax.returncode==0,syntax.stderr
        assert 'malformed_semantics' in (d/'syntax.ast').read_text()
        # Four semantic/lowering routes must reject the same actual undeclared name.
        for kind in ('types','semantics','editor-facts','lowir'):
            for route in [('emit',kind),('--emit-'+kind,)]:
                result=run(*route,*profile,'bad.cpp','-o','bad-'+kind+'.out')
                assert result.returncode!=0,(kind,route,result.stdout)
                assert 'undeclared name' in result.stderr,(kind,route,result.stderr)
            report=run('emit',kind,*profile,'bad.cpp','-o','bad-'+kind+'.json.out','--json')
            assert report.returncode!=0,(kind,report.stdout)
            envelope=json.loads(report.stdout)
            assert envelope['schema']=='cxc.compile.v1' and envelope['ok'] is False
            assert envelope['exitCode']==report.returncode
        # Editor facts explicit one-TU scope: proper data from actual native
        # producer, and two-TU request is explicitly not covered.
        facts=run('emit','editor-facts',*profile,'a.cpp')
        assert facts.returncode==0,facts.stderr
        value=json.loads(facts.stdout)
        assert value['format']=='cxc.editor-facts.v1' and any(
            e.get('name')=='alpha_identity' for e in value['entities']),value
        multi=run('emit','editor-facts',*profile,'a.cpp','b.cpp')
        assert multi.returncode!=0 and 'exactly one translation unit' in multi.stderr,multi.stderr
        # No route emits incidental native ELF/executable.
        assert all(not f.read_bytes().startswith(b'\x7fELF') for f in d.iterdir())
        print('NATIVE_EMIT_SEMANTIC_BOUNDARY_PASS')
if __name__=='__main__':
    main()
