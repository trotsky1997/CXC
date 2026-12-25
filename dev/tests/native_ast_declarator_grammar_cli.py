"""S02: structural function declarators, AST order and malformed qualifier sequences."""
import argparse, subprocess, tempfile
from pathlib import Path
p=argparse.ArgumentParser(); p.add_argument('--compiler',type=Path,required=True);a=p.parse_args()
fixture=Path(__file__).resolve().parent/'fixtures/ast-declarators/unit.cpp'
profile=[a.compiler.resolve(),'emit','ast','--backend=native','-std=c++23']
with tempfile.TemporaryDirectory() as tmp:
 d=Path(tmp); ast=d/'out.ast'
 def run(*args):return subprocess.run(profile+list(args),cwd=d,capture_output=True,text=True,timeout=45)
 r=run(fixture,'-o',ast);assert r.returncode==0,r.stderr
 first=ast.read_text()
 assert 'translation-unit' in first and first.count('trailing-return-type')==5
 tokens=['cv-qualifier','cv-qualifier','ref-qualifier','function-qualifier','trailing-return-type']
 section=first[first.index('identifier execute'):]
 pos=-1
 for token in tokens: pos=section.index(token,pos+1)
 assert first.count('virt-specifier')==2 and 'TT_IDENTIFIER:override' in first and 'TT_IDENTIFIER:final' in first and 'requires-clause' in first
 other=d/'second.cpp';other.write_text('int second();')
 r=run(fixture,other,'-o',ast);assert r.returncode==0,r.stderr
 assert ast.read_text().startswith('2 translation units\n') and ast.read_text().count('end translation unit')==2
 for i,text in enumerate(('void f() noexcept const;', 'void f() const const;', 'void f() noexcept noexcept;',
                        'auto f()->int noexcept;', 'void f() & const;', 'void f() final final;',
                        'auto f()->int ->long;', 'void f() noexcept throw();','void f() override &;')):
  bad=d/f'bad{i}.cpp';bad.write_text('struct S { '+text+' };\n')
  r=run(bad,'-o',ast);assert r.returncode not in (0,70) and r.stderr,(text,r.stderr)
 previous=ast.read_bytes()
 r=run(fixture,bad,'-o',ast)
 assert r.returncode not in (0,70) and ast.read_bytes()==previous, r.stderr
 fresh=d/'invalid-publication.ast'
 r=run(fixture,bad,'-o',fresh)
 assert r.returncode!=0 and not fresh.exists(),r.stderr
print('S02 declarator grammar: ordered AST, two TUs and nine real negative syntax inputs PASS')
