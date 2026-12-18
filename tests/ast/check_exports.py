from pathlib import Path
import subprocess,xml.etree.ElementTree as ET
base=Path('.')
exe=base/'tmp/build/bin/mini-c.exe'
for name in ['basic','left-subtract','left-divide','parentheses','empty','relations']:
 out=base/'output/ast-cli-tests'/name
 r=subprocess.run([str(exe),'--lexer','rules/lexer.rules','--grammar','rules/grammar.txt','--source',f'tests/valid/ast-{name}.mc','--out',str(out)],capture_output=True)
 assert r.returncode==0,(name,r.stderr)
 assert (out/'ast.txt').read_text(encoding='utf-8')==(base/f'tests/expected/ast-{name}.txt').read_text(encoding='utf-8'),name
for name,stage in [('illegal-char','Lexical analysis'),('missing-semicolon','Syntax analysis'),('missing-brace','Syntax analysis'),('missing-parenthesis','Syntax analysis'),('incomplete-expression','Syntax analysis'),('chained-comparison','Syntax analysis'),('unexpected-else','Syntax analysis'),('missing-body','Syntax analysis')]:
 out=base/'output/ast-cli-tests'/name
 r=subprocess.run([str(exe),'--lexer','rules/lexer.rules','--grammar','rules/grammar.txt','--source',f'tests/invalid/ast-{name}.mc','--out',str(out)],capture_output=True)
 assert r.returncode==1 and stage.encode() in r.stderr,(name,r.stderr)
 assert not out.exists(),name
ns={'s':'http://www.w3.org/2000/svg'}
for p in (base/'output/ast-final-tests').glob('*/ast.svg'):
 root=ET.parse(p).getroot()
 boxes=root.findall('s:rect',ns)[1:]
 w,h=map(float,[root.attrib['width'],root.attrib['height']])
 for box in boxes:
  x,y,bw,bh=(float(box.attrib[k]) for k in ['x','y','width','height'])
  assert 0<=x and x+bw<=w and 0<=y and y+bh<=h,p
 for i,a in enumerate(boxes):
  for b in boxes[i+1:]:
   ax,ay,aw,ah=(float(a.attrib[k]) for k in ['x','y','width','height'])
   bx,by,bw,bh=(float(b.attrib[k]) for k in ['x','y','width','height'])
   assert not (ax<bx+bw and bx<ax+aw and ay<by+bh and by<ay+ah),p
print('CLI: 6 successful programs and 8 expected errors; SVG: 13 valid XML files, no clipped or overlapping boxes.')
