#!/usr/bin/env python3
"""Exercise the guest graph projection with numeric memory and real cap checks."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1] / 'components'
functions = []
for path, names in [
    ('core/object.in', ['cap-has-rights', 'cap-check', 'cap-revoke', 'obj-id', 'obj-link']),
    ('core/libc.in', ['strncpy']),
    ('runtime/supervisor.in', ['component-publish', 'component-graph-read']),
    ('runtime/window.in', ['window-graph-snapshot']),
]:
    text = (root / path).read_text()
    for name in names:
        start = text.index('fn ' + name + '(')
        functions.append(text[start:text.index('\n}', start) + 2])

layout = (root.parent / 'protocol/window.in').read_text().splitlines()
source = '\n'.join(line for line in layout if line.startswith('const WINDOW-GRAPH-')) + '\n'
source += 'var memory:[Int]=[' + ','.join(['0'] * 2048) + '];\n' + '''
const DOMAIN-ACTIVE=1; const MAX-DOMAINS=64;
var domain-table:Int=100; var domain-count:Int=4; var caller:Int=3;
var cap-table-base:Int=300; var cap-count:Int=3; var current-cap:Int=2;
var obj-arena:Int=500; var obj-arena-next:Int=800; var root-realm:Int=500;
var graph-reader:Int=700; var heap:Int=1200;
fn domain-get-current()->Int{return caller;}
fn cap-graph()->Int{return 8;}
fn irq-save()->Int{return 0;}
fn irq-restore(flags:Int)->Void{return;}
fn sys-chan-retire(owner:Int,grant:Int)->Void{return;}
fn load64(p:Int)->Int{return memory[p];}
fn store64(p:Int,v:Int)->Void{memory[p]=v;}
fn store32(p:Int,v:Int)->Void{memory[p]=v;}
fn load8(p:Int)->Int{return memory[p];}
fn store8(p:Int,v:Int)->Void{memory[p]=v;}
fn alloc(n:Int)->Int{let p=heap;heap+=n;return p;}
''' + '\n'.join(functions) + '''
fn denied()->Int{
  window-graph-snapshot(1500);
  if load64(1612)!=-1{return 0;}
  let d=0;
  while d<5 {
    let f=-1;
    while f<=34 {
      if component-graph-read(d,f)!=-1{return 0;}
      f+=1;
    }
    d+=1;
  }
  return 1;
}
fn main()->Int{
  store64(500,9);store64(300,500);store64(308,8);
  store64(132,1);store64(140,1);store64(316,600);store64(324,3);
  store64(180,1);store64(188,2);store64(332,700);store64(340,3);
  store64(600,41);store64(608,5);store64(632,900);
  store64(700,52);store64(708,5);store64(724,3);store64(732,900);
  store8(900,65);store8(901,10);component-publish(600,1);
  store8(900,66);component-publish(700,3);store64(756,2);obj-link(500,700);
  if component-graph-read(0,0)!=3 || component-graph-read(1,0)!=41 || component-graph-read(3,0)!=52{return 1;}
  if component-graph-read(1,1)!=1 || component-graph-read(3,1)!=2{return 2;}
  if component-graph-read(1,3)!=65 || component-graph-read(1,4)!=63 || component-graph-read(3,3)!=66{return 3;}
  if component-graph-read(3,2)!=9 || component-graph-read(1,2)!=0{return 4;}
  window-graph-snapshot(1500);
  if load64(1612)!=2 || load64(1620)!=3 || load64(1624)!=2 || load64(1628)!=52 || load64(1636)!=9{return 15;}
  if load64(1676)!=1 || load64(1684)!=41 || load8(1700)!=65 || load8(1701)!=63 || load8(1702)!=0{return 16;}
  store8(1700,90);
  if component-graph-read(1,3)!=65{return 17;}
  obj-link(500,600);store64(656,3);
  if component-graph-read(3,2)!=0 || component-graph-read(1,2)!=9 || component-graph-read(1,1)!=3{return 5;}
  if component-graph-read(-1,0)!=0 || component-graph-read(2,0)!=0 || component-graph-read(4,0)!=0 || component-graph-read(1,34)!=0{return 6;}
  store64(308,7);if denied()==0{return 7;}store64(308,8);
  store64(300,600);if denied()==0{return 8;}store64(300,500);
  caller=1;current-cap=1;if denied()==0{return 9;}caller=3;current-cap=2;
  store64(756,3);if denied()==0{return 10;}store64(756,2);
  graph-reader=0;if denied()==0{return 11;}graph-reader=700;
  store64(640,2);if component-graph-read(1,0)!=0{return 12;}store64(640,1);
  cap-revoke(1);if component-graph-read(1,3)!=0{return 13;}
  cap-revoke(2);if denied()==0{return 14;}
  return 42;
}
'''
with tempfile.TemporaryDirectory() as folder:
    path = Path(folder) / 'graph.in'
    path.write_text(source)
    for profile in ('default', 'lean', 'harden'):
        run = subprocess.run([args.compiler, 'compile', '--path', str(path), '--target', 'jit',
                              '--profile', profile, '--out', str(path.with_suffix('.out')), '--json'],
                             capture_output=True, text=True, timeout=60)
        result = json.loads(run.stdout)
        if not (result.get('success') and result.get('eval_result') == {'Int': 42}):
            raise AssertionError('expected successful model result 42', (result.get('error'), result.get('eval_result'), run.stderr))
        print(f'PASS {profile}: graph identity, lifetime, links, bounds and denied selectors')
